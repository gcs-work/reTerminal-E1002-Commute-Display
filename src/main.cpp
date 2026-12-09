#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <WiFi.h>
#include <LittleFS.h>
#include <Adafruit_SHT4x.h>
#include <time.h>
#include <sys/time.h>
#include <esp_sleep.h>
#include <esp_sntp.h>

#include "app_log.h"
#include "board_pins.h"
#include "display_driver.h"
#include "font_renderer.h"
#include "hk_holidays.h"
#include "hk_data.h"
#include "wifi_portal.h"
#include "ui_common.h"
#include "ui_weather.h"
#include "ui_traffic.h"
#include "ui_transit.h"

SET_LOOP_TASK_STACK_SIZE(16 * 1024);

enum PageId : uint8_t {
    PAGE_TRANSIT  = 0,
    PAGE_TRAFFIC  = 1,
    PAGE_WEATHER  = 2,
    PAGE_FORECAST = 3
};
static constexpr uint8_t NUM_PAGES = 4;

RTC_DATA_ATTR uint8_t s_wifiFailCount = 0;
RTC_DATA_ATTR uint8_t s_currentPage   = PAGE_WEATHER;
RTC_DATA_ATTR uint8_t s_lastAutoSlot  = SLOT_NORMAL;

static SPIClass hspi(HSPI);
static DisplayType display(E1002Panel(EPD_CS_PIN, EPD_DC_PIN, EPD_RES_PIN, EPD_BUSY_PIN));
static Adafruit_SHT4x sht4;
static WeatherData s_weather;
static TrafficData s_traffic;
static TransitData s_transit;

static inline void ledOn()  { digitalWrite(LED_PIN, LOW);  }
static inline void ledOff() { digitalWrite(LED_PIN, HIGH); }

static void chirpButton() {
    pinMode(BUZZER_PIN, OUTPUT);
    tone(BUZZER_PIN, 2400, 25);
    delay(30);
    noTone(BUZZER_PIN);
}

// ===== Battery ADC (1:2 divider) =====
static void readBattery(SystemStatus& st) {
    analogReadResolution(12);
    analogSetPinAttenuation(BATT_ADC_PIN, ADC_11db);
    pinMode(BATT_EN_PIN, OUTPUT);
    digitalWrite(BATT_EN_PIN, HIGH);
    delay(5);
    int mv = analogReadMilliVolts(BATT_ADC_PIN);
    digitalWrite(BATT_EN_PIN, LOW);

    st.battVolt = (mv / 1000.0f) * 2.0f;
    int pct = (int)((st.battVolt - 3.30f) / (4.18f - 3.30f) * 100.0f + 0.5f);
    st.battPct = constrain(pct, 0, 100);
}

// ===== Minimal PCF8563 I2C RTC helpers (0x51) =====
static uint8_t bcd2dec(uint8_t v) { return (v >> 4) * 10 + (v & 0x0F); }
static uint8_t dec2bcd(uint8_t v) { return ((v / 10) << 4) | (v % 10); }

static bool readPcf8563(struct tm& outTm) {
    Wire.beginTransmission(0x51);
    Wire.write(0x02);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((uint8_t)0x51, (uint8_t)7) != 7) return false;

    uint8_t sec  = Wire.read();
    uint8_t min  = Wire.read() & 0x7F;
    uint8_t hr   = Wire.read() & 0x3F;
    uint8_t day  = Wire.read() & 0x3F;
    uint8_t wday = Wire.read() & 0x07;
    uint8_t mon  = Wire.read() & 0x1F;
    uint8_t yr   = Wire.read();
    if (sec & 0x80) return false;

    memset(&outTm, 0, sizeof(outTm));
    outTm.tm_sec  = bcd2dec(sec & 0x7F);
    outTm.tm_min  = bcd2dec(min);
    outTm.tm_hour = bcd2dec(hr);
    outTm.tm_mday = bcd2dec(day);
    outTm.tm_wday = wday;
    outTm.tm_mon  = bcd2dec(mon) - 1;
    outTm.tm_year = bcd2dec(yr) + 100;
    return (outTm.tm_year >= 125);
}

static void writePcf8563(const struct tm& t) {
    if (t.tm_year < 100) return;
    Wire.beginTransmission(0x51);
    Wire.write(0x02);
    Wire.write(dec2bcd((uint8_t)t.tm_sec));
    Wire.write(dec2bcd((uint8_t)t.tm_min));
    Wire.write(dec2bcd((uint8_t)t.tm_hour));
    Wire.write(dec2bcd((uint8_t)t.tm_mday));
    Wire.write((uint8_t)(t.tm_wday & 0x07));
    Wire.write(dec2bcd((uint8_t)(t.tm_mon + 1)));
    Wire.write(dec2bcd((uint8_t)(t.tm_year - 100)));
    Wire.endTransmission();
}

static void seedSystemTimeFromRtc() {
    setenv("TZ", "HKT-8", 1);
    tzset();
    struct tm rtcTm{};
    if (readPcf8563(rtcTm)) {
        time_t t = mktime(&rtcTm);
        if (t > 1700000000) {
            struct timeval tv = { .tv_sec = t, .tv_usec = 0 };
            settimeofday(&tv, nullptr);
            LOG_PRINTF("[rtc] Seeded time: %04d-%02d-%02d %02d:%02d:%02d\n",
                       rtcTm.tm_year + 1900, rtcTm.tm_mon + 1, rtcTm.tm_mday,
                       rtcTm.tm_hour, rtcTm.tm_min, rtcTm.tm_sec);
        }
    }
}

static bool connectWiFi(const AppConfig& cfg, uint32_t timeoutMs = 16000) {
    if (!cfg.configured) return false;
    LOG_PRINTF("[wifi] Connecting to '%s'...\n", cfg.ssid);
    WiFi.mode(WIFI_STA);
    WiFi.begin(cfg.ssid, cfg.password);
    uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - start < timeoutMs)) {
        delay(200);
    }
    if (WiFi.status() == WL_CONNECTED) {
        LOG_PRINTF("[wifi] Connected! IP=%s RSSI=%d dBm\n",
                   WiFi.localIP().toString().c_str(), WiFi.RSSI());
        return true;
    }
    LOG_PRINTF("[wifi] Failed, status=%d\n", (int)WiFi.status());
    return false;
}

static volatile bool s_ntpSynced = false;

static void onNtpSync(struct timeval* tv) {
    (void)tv;
    s_ntpSynced = true;
}

static bool syncNtpAndRtc(struct tm& nowTm) {
    s_ntpSynced = false;
    sntp_set_sync_status(SNTP_SYNC_STATUS_RESET);
    sntp_set_time_sync_notification_cb(onNtpSync);
    configTzTime("HKT-8", "stdtime.gov.hk", "pool.ntp.org", "time.google.com");

    uint32_t start = millis();
    while (!s_ntpSynced && sntp_get_sync_status() != SNTP_SYNC_STATUS_COMPLETED &&
           (millis() - start < 6000)) {
        delay(50);
    }

    if (s_ntpSynced || sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED) {
        if (getLocalTime(&nowTm, 50) && nowTm.tm_year + 1900 >= 2025) {
            writePcf8563(nowTm);
            LOG_PRINTF("[ntp] Synced HKT: %04d-%02d-%02d %02d:%02d:%02d (%lu ms)\n",
                       nowTm.tm_year + 1900, nowTm.tm_mon + 1, nowTm.tm_mday,
                       nowTm.tm_hour, nowTm.tm_min, nowTm.tm_sec,
                       (unsigned long)(millis() - start));
            return true;
        }
    }
    LOG_PRINTLN(F("[ntp] Sync timed out, using RTC fallback"));
    return getLocalTime(&nowTm, 100);
}

static void enterDeepSleep(uint64_t sleepSeconds) {
    LOG_PRINTF("[sleep] Entering deep sleep for %llu s...\n", (unsigned long long)sleepSeconds);
    Serial1.flush();
    Serial.flush();

    display.hibernate();
    digitalWrite(BATT_EN_PIN, LOW);
    ledOff();

    const uint64_t btnMask = (1ULL << BTN_KEY0) | (1ULL << BTN_KEY1) | (1ULL << BTN_KEY2);
    esp_sleep_enable_ext1_wakeup(btnMask, ESP_EXT1_WAKEUP_ANY_LOW);
    esp_sleep_enable_timer_wakeup(sleepSeconds * 1000000ULL);
    esp_deep_sleep_start();
}

void setup() {
    pinMode(LED_PIN, OUTPUT);
    ledOn();

    pinMode(BTN_KEY0, INPUT);
    pinMode(BTN_KEY1, INPUT);
    pinMode(BTN_KEY2, INPUT);

    uint32_t wakeCauses = esp_sleep_get_wakeup_causes();
    bool wokeFromExt1  = (wakeCauses & (1U << ESP_SLEEP_WAKEUP_EXT1)) != 0;
    bool wokeFromTimer = (wakeCauses & (1U << ESP_SLEEP_WAKEUP_TIMER)) != 0;
    bool isColdBoot = (!wokeFromExt1 && !wokeFromTimer);
    bool forcePortal = false;

    Serial1.begin(115200, SERIAL_8N1, LOG_RX_PIN, LOG_TX_PIN);
    Serial.begin(115200);
    if (!wokeFromExt1) {
        delay(80);
    }

    LOG_PRINTF("\n[E1002] Boot! wakeCauses=0x%lX PSRAM=%u bytes\n",
               (unsigned long)wakeCauses, (unsigned)ESP.getPsramSize());

    if (wokeFromExt1) {
        uint64_t mask = esp_sleep_get_ext1_wakeup_status();
        chirpButton();
        if (mask & (1ULL << BTN_KEY0)) {
            // Button 1: Refresh current page (or hold >= 2.2s for Wi-Fi Setup)
            uint32_t t0 = millis();
            while (digitalRead(BTN_KEY0) == LOW && (millis() - t0 < 2300)) {
                delay(25);
            }
            if (millis() - t0 >= 2200) forcePortal = true;
            LOG_PRINTF("[btn] KEY0 Refresh (page=%u, portal=%d)\n", s_currentPage, (int)forcePortal);
        } else if ((mask & (1ULL << BTN_KEY1)) || (mask & (1ULL << BTN_KEY2))) {
            // Left/Right arrow wakeup: apply 1st step, then wait up to 1s per press to jump multiple pages
            auto waitRelease = [](uint8_t pin) -> bool {
                uint32_t r0 = millis();
                while (digitalRead(pin) == LOW) {
                    if (millis() - r0 >= 1500) return false;
                    delay(15);
                }
                delay(25);
                return true;
            };

            auto handleJump = [&](uint8_t pin, uint8_t step, const char* label, uint32_t& lastPressMs) -> bool {
                if (digitalRead(pin) != LOW) return false;
                delay(15);
                if (digitalRead(pin) != LOW) return false;
                s_currentPage = (s_currentPage + step) % NUM_PAGES;
                chirpButton();
                LOG_PRINTF("[btn] %s -> page=%u (reset 1s)\n", label, s_currentPage);
                if (!waitRelease(pin)) return true; // held too long: stop waiting
                lastPressMs = millis();
                return false;
            };

            uint8_t initialPin = (mask & (1ULL << BTN_KEY1)) ? BTN_KEY1 : BTN_KEY2;
            uint8_t initialStep = (initialPin == BTN_KEY1) ? 1 : (NUM_PAGES - 1);
            s_currentPage = (s_currentPage + initialStep) % NUM_PAGES;
            LOG_PRINTF("[btn] %s -> page=%u (listening 1s for more)\n",
                       (initialPin == BTN_KEY1) ? "KEY1 Right" : "KEY2 Left", s_currentPage);

            if (waitRelease(initialPin)) {
                uint32_t lastPressMs = millis();
                while ((millis() - lastPressMs) < 1000) {
                    if (handleJump(BTN_KEY1, 1, "KEY1 Right", lastPressMs)) break;
                    if (handleJump(BTN_KEY2, NUM_PAGES - 1, "KEY2 Left", lastPressMs)) break;
                    if (digitalRead(BTN_KEY0) == LOW) {
                        delay(15);
                        if (digitalRead(BTN_KEY0) == LOW) {
                            chirpButton();
                            waitRelease(BTN_KEY0);
                            break;
                        }
                    }
                    delay(15);
                }
            }
            LOG_PRINTF("[btn] Final target page=%u\n", s_currentPage);
        }
    } else {
        // Cold boot / Reset / Timer wakeup
        if (digitalRead(BTN_KEY0) == LOW) {
            uint32_t t0 = millis();
            while (digitalRead(BTN_KEY0) == LOW && (millis() - t0 < 2300)) {
                delay(25);
            }
            if (millis() - t0 >= 2200) forcePortal = true;
        }
    }

    // Init Display & Font pack
    pinMode(EPD_RES_PIN, OUTPUT);
    pinMode(EPD_DC_PIN, OUTPUT);
    pinMode(EPD_CS_PIN, OUTPUT);
    hspi.begin(EPD_SCK_PIN, -1, EPD_MOSI_PIN, -1);
    display.epd2.selectSPI(hspi, SPISettings(2000000, MSBFIRST, SPI_MODE0));
    display.init(0);

    if (!gFonts.begin("/fonts.bin")) {
        LOG_PRINTLN(F("[init] Warning: /fonts.bin failed to load!"));
    } else {
        LOG_PRINTLN(F("[init] /fonts.bin loaded OK"));
    }

    // Init I2C sensors & Battery
    Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
    seedSystemTimeFromRtc();

    SystemStatus st{};
    readBattery(st);
    LOG_PRINTF("[batt] %.2fV (%d%%)\n", st.battVolt, st.battPct);
    if (sht4.begin(&Wire)) {
        sht4.setPrecision(SHT4X_HIGH_PRECISION);
        sht4.setHeater(SHT4X_NO_HEATER);
        sensors_event_t hum, temp;
        if (sht4.getEvent(&hum, &temp)) {
            st.indoorTemp = temp.temperature;
            st.indoorRh   = hum.relative_humidity;
            st.shtValid   = true;
            LOG_PRINTF("[sht40] %.2f C, %.1f%% RH\n", st.indoorTemp, st.indoorRh);
        }
    }

    AppConfig cfg;
    loadAppConfig(cfg);

    if (forcePortal || !cfg.configured) {
        LOG_PRINTLN(F("[portal] Launching Wi-Fi setup portal (E1002-Setup)"));
        renderSetupScreen(display);
        if (runWifiSetupPortal(cfg, 300000)) {
            s_wifiFailCount = 0;
            ESP.restart();
        }
        enterDeepSleep(3600);
    }

    struct tm nowTm{};
    getLocalTime(&nowTm, 50);

    st.wifiOk = connectWiFi(cfg, 16000);
    SchedulePlan plan{};

    memset(&s_weather, 0, sizeof(s_weather));
    memset(&s_traffic, 0, sizeof(s_traffic));
    memset(&s_transit, 0, sizeof(s_transit));

    if (st.wifiOk) {
        s_wifiFailCount = 0;
        st.rssi = WiFi.RSSI();

        syncNtpAndRtc(nowTm);
        ensureHkHolidaysCached();
        plan = computeSchedulePlan(nowTm, s_currentPage == PAGE_TRANSIT);

        // Apply automatic schedule on cold boot, schedule boundary transitions (07:45 / 08:45 / 09:30),
        // or 30-min timer wakeups when not actively viewing the 5-min Transit tab.
        // Outside morning rush, alternate between Weather Main (:00) and 5-Day Forecast (:30).
        bool slotChanged = ((uint8_t)plan.autoSlot != s_lastAutoSlot);
        if (!wokeFromExt1 && (isColdBoot || slotChanged || s_currentPage != PAGE_TRANSIT)) {
            if (plan.autoSlot == SLOT_RUSH_TRAFFIC)      s_currentPage = PAGE_TRAFFIC;
            else if (plan.autoSlot == SLOT_RUSH_TRANSIT) s_currentPage = PAGE_TRANSIT;
            else                                         s_currentPage = (nowTm.tm_min < 30) ? PAGE_WEATHER : PAGE_FORECAST;
        }
        s_lastAutoSlot = (uint8_t)plan.autoSlot;
        plan = computeSchedulePlan(nowTm, s_currentPage == PAGE_TRANSIT);

        if (s_currentPage == PAGE_TRAFFIC) {
            bool tdOk = fetchTdTraffic(s_traffic, cfg.jtisLoc);
            fetchHkoWeather(s_weather, cfg.district, true);
            fetchMtrStatus(s_transit);
            st.dataOk = tdOk;
            LOG_PRINTF("[data] traffic=%d weather=%d mtr=%d\n",
                       (int)tdOk, (int)s_weather.valid, (int)s_transit.mtrApiOk);
        } else if (s_currentPage == PAGE_TRANSIT) {
            bool trOk = fetchTransitData(s_transit, nowTm);
            fetchTdTraffic(s_traffic, cfg.jtisLoc);
            fetchHkoWeather(s_weather, cfg.district, true);
            st.dataOk = trOk;
            LOG_PRINTF("[data] transit=%d mtr=%d bus=%d tkot=%d weather=%d\n",
                       (int)trOk, (int)s_transit.mtrApiOk, (int)s_transit.busValid,
                       s_traffic.tunnels[1].colourId, (int)s_weather.valid);
        } else {
            bool wOk = fetchHkoWeather(s_weather, cfg.district, true);
            if (s_currentPage == PAGE_WEATHER) {
                fetchHourlyAndSun(s_weather, nowTm);
            }
            fetchTdTraffic(s_traffic, cfg.jtisLoc);
            fetchMtrStatus(s_transit);
            st.dataOk = wOk;
            LOG_PRINTF("[data] weather=%d forecast=%d hourly=%d sun=%d tkot=%d tkoltt=%d mtrAlert=%d\n",
                       (int)wOk, (int)s_weather.forecastValid, (int)s_weather.hourlyValid, (int)s_weather.sunValid,
                       s_traffic.tunnels[1].colourId, s_traffic.tunnels[0].colourId, (int)s_transit.mtrAnyAlert);
        }

        auto tunnelAlertCode = [](const TunnelItem& t) -> uint8_t {
            if (!t.valid) return 0;
            if (t.journeyType == 2) {
                return (t.journeyData == 1 || t.journeyData == 3) ? 1 : 0;
            }
            if (t.colourId == 1) return 1; // congested -> Red
            if (t.colourId == 2) return 2; // busy -> Yellow
            return 0;
        };
        st.tkolttStatus = tunnelAlertCode(s_traffic.tunnels[0]);
        st.tkotStatus   = tunnelAlertCode(s_traffic.tunnels[1]);
        if (s_transit.mtrAnyAlert) {
            bool anySuspended = false;
            for (int i = 0; i < 3; i++) {
                if (s_transit.mtrLines[i].apiOk && s_transit.mtrLines[i].status != 1 && !s_transit.mtrLines[i].ended) {
                    anySuspended = true;
                }
            }
            st.mtrAlert = anySuspended ? 1 : 2;
        }

        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);
    } else {
        s_wifiFailCount++;
        LOG_PRINTF("[wifi] Connect failed (count=%u)\n", s_wifiFailCount);
        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);

        plan = computeSchedulePlan(nowTm, s_currentPage == PAGE_TRANSIT);
        plan.sleepSeconds = 600; // retry in 10 mins
        if (!wokeFromExt1 && isColdBoot) {
            if (plan.autoSlot == SLOT_RUSH_TRAFFIC)      s_currentPage = PAGE_TRAFFIC;
            else if (plan.autoSlot == SLOT_RUSH_TRANSIT) s_currentPage = PAGE_TRANSIT;
            else                                         s_currentPage = (nowTm.tm_min < 30) ? PAGE_WEATHER : PAGE_FORECAST;
        }
        st.dataOk = false;

        if (!wokeFromTimer && !wokeFromExt1 && s_wifiFailCount >= 3) {
            renderSetupScreen(display);
            if (runWifiSetupPortal(cfg, 300000)) {
                s_wifiFailCount = 0;
                ESP.restart();
            }
        }
    }

    st.isWorkingDay = plan.isWorkingDay;
    st.isHoliday    = plan.isPublicHoliday;
    st.nextWakeHour = plan.nextWakeHour;
    st.nextWakeMin  = plan.nextWakeMin;

    // Refresh nowTm after HTTP fetches so the top status bar clock is current at render time
    getLocalTime(&nowTm, 10);

    if (s_currentPage == PAGE_TRAFFIC) {
        renderTrafficPage(display, nowTm, s_traffic, s_weather, st, plan.isTrafficMode);
    } else if (s_currentPage == PAGE_TRANSIT) {
        renderTransitPage(display, nowTm, s_transit, s_traffic, s_weather, st, plan.isTransitRushMode);
    } else if (s_currentPage == PAGE_FORECAST) {
        renderForecastPage(display, nowTm, s_weather, st, cfg.ssid, cfg.jtisLoc);
    } else {
        renderWeatherPage(display, nowTm, s_weather, st);
    }

    // Recompute sleep duration AFTER the ~28s e-Paper refresh so schedule never drifts
    uint64_t finalSleepSec = plan.sleepSeconds;
    if (st.wifiOk) {
        struct tm postTm{};
        if (getLocalTime(&postTm, 20)) {
            SchedulePlan postPlan = computeSchedulePlan(postTm, s_currentPage == PAGE_TRANSIT);
            finalSleepSec = postPlan.sleepSeconds;
        }
    }
    enterDeepSleep(finalSleepSec);
}

void loop() {}
