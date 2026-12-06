#include "hk_holidays.h"
#include "app_log.h"
#include <LittleFS.h>
#include <Preferences.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <vector>

static const char* HOLIDAYS_URL = "https://www.1823.gov.hk/common/ical/tc.json";
static const char* HOLIDAYS_PATH = "/holidays.txt";

static std::vector<uint32_t> s_holidays;
static bool s_holidaysLoaded = false;

static uint32_t packYmd(int y, int m, int d) {
    return (uint32_t)(y * 10000 + m * 100 + d);
}

static void loadHolidaysFromFs() {
    if (s_holidaysLoaded) return;
    s_holidays.clear();
    if (!LittleFS.exists(HOLIDAYS_PATH)) {
        s_holidaysLoaded = true;
        return;
    }
    File f = LittleFS.open(HOLIDAYS_PATH, "r");
    if (!f) {
        s_holidaysLoaded = true;
        return;
    }
    while (f.available()) {
        String line = f.readStringUntil('\n');
        line.trim();
        if (line.length() == 8) {
            uint32_t val = (uint32_t)line.toInt();
            if (val > 20200000) s_holidays.push_back(val);
        }
    }
    f.close();
    s_holidaysLoaded = true;
    Serial.printf("[holidays] Loaded %u dates from cache\n", (unsigned)s_holidays.size());
}

void ensureHkHolidaysCached() {
    loadHolidaysFromFs();

    Preferences prefs;
    prefs.begin("hk_hol", false);
    uint32_t lastFetch = prefs.getUInt("last_ts", 0);
    time_t now = time(nullptr);

    bool needFetch = !LittleFS.exists(HOLIDAYS_PATH) || s_holidays.empty();
    if (!needFetch && now > 1700000000 && (now - (time_t)lastFetch) > 7 * 86400L) {
        needFetch = true;
    }
    if (!needFetch) {
        prefs.end();
        return;
    }

    LOG_PRINTLN(F("[holidays] Fetching 1823 HK public holidays..."));
    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    http.useHTTP10(true);
    http.setTimeout(15000);
    if (!http.begin(client, HOLIDAYS_URL)) {
        LOG_PRINTLN(F("[holidays] http.begin failed"));
        prefs.end();
        return;
    }
    http.addHeader("Accept-Encoding", "identity");

    int code = http.GET();
    if (code != HTTP_CODE_OK) {
        LOG_PRINTF("[holidays] HTTP error %d\n", code);
        http.end();
        prefs.end();
        return;
    }

    String payload = http.getString();
    http.end();

    const char* jsonPtr = payload.c_str();
    size_t jsonLen = payload.length();
    if (jsonLen >= 3 && (uint8_t)jsonPtr[0] == 0xEF && (uint8_t)jsonPtr[1] == 0xBB && (uint8_t)jsonPtr[2] == 0xBF) {
        jsonPtr += 3;
        jsonLen -= 3;
    }

    JsonDocument filter;
    filter["vcalendar"][0]["vevent"][0]["dtstart"][0] = true;

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, jsonPtr, jsonLen, DeserializationOption::Filter(filter));

    if (err) {
        LOG_PRINTF("[holidays] JSON error: %s\n", err.c_str());
        prefs.end();
        return;
    }

    JsonArray events = doc["vcalendar"][0]["vevent"].as<JsonArray>();
    if (!events.isNull() && events.size() > 0) {
        File f = LittleFS.open(HOLIDAYS_PATH, "w");
        if (f) {
            s_holidays.clear();
            for (JsonObject ev : events) {
                const char* dt = ev["dtstart"][0] | "";
                if (strlen(dt) >= 8) {
                    char buf[9];
                    memcpy(buf, dt, 8);
                    buf[8] = '\0';
                    f.println(buf);
                    uint32_t ymd = (uint32_t)atoi(buf);
                    if (ymd > 20200000) s_holidays.push_back(ymd);
                }
            }
            f.close();
            if (now > 1700000000) {
                prefs.putUInt("last_ts", (uint32_t)now);
            }
            LOG_PRINTF("[holidays] Cached %u HK public holidays\n", (unsigned)s_holidays.size());
        } else {
            LOG_PRINTLN(F("[holidays] Failed to open /holidays.txt for write"));
        }
    } else {
        LOG_PRINTLN(F("[holidays] No vevent items parsed"));
    }
    prefs.end();
}

bool isHkPublicHoliday(int year, int month, int day) {
    loadHolidaysFromFs();
    uint32_t target = packYmd(year, month, day);
    for (uint32_t d : s_holidays) {
        if (d == target) return true;
    }
    return false;
}

bool isHkWorkingDay(const struct tm& nowTm) {
    // tm_wday: 0 = Sun, 1..5 = Mon..Fri, 6 = Sat
    if (nowTm.tm_wday == 0 || nowTm.tm_wday == 6) return false;
    int year = nowTm.tm_year + 1900;
    int month = nowTm.tm_mon + 1;
    int day = nowTm.tm_mday;
    return !isHkPublicHoliday(year, month, day);
}

SchedulePlan computeSchedulePlan(const struct tm& nowTm, bool forceFiveMin) {
    SchedulePlan plan{};
    int year = nowTm.tm_year + 1900;
    int month = nowTm.tm_mon + 1;
    int day = nowTm.tm_mday;

    plan.isPublicHoliday = isHkPublicHoliday(year, month, day);
    plan.isWorkingDay = isHkWorkingDay(nowTm);

    int minsOfDay = nowTm.tm_hour * 60 + nowTm.tm_min;
    int secOfDay = minsOfDay * 60 + nowTm.tm_sec;

    bool fiveMinMode = false;
    int capMin = 24 * 60;

    if (plan.isWorkingDay && minsOfDay >= (7 * 60 + 45) && minsOfDay < (8 * 60 + 45)) {
        plan.autoSlot = SLOT_RUSH_TRAFFIC;
        plan.isTrafficMode = true;
        fiveMinMode = true;
        capMin = 8 * 60 + 45;
    } else if (plan.isWorkingDay && minsOfDay >= (8 * 60 + 45) && minsOfDay < (9 * 60 + 30)) {
        plan.autoSlot = SLOT_RUSH_TRANSIT;
        plan.isTransitRushMode = true;
        fiveMinMode = true;
        capMin = 9 * 60 + 30;
    } else {
        plan.autoSlot = SLOT_NORMAL;
        fiveMinMode = forceFiveMin;
    }

    if (fiveMinMode) {
        int nextSlotMin = ((minsOfDay / 5) + 1) * 5;
        if (nextSlotMin > capMin) nextSlotMin = capMin;
        int targetSec = nextSlotMin * 60 + 5;
        int delta = targetSec - secOfDay;
        if (delta < 30) delta += 300;
        plan.sleepSeconds = (uint64_t)delta;
        plan.nextWakeHour = (nextSlotMin / 60) % 24;
        plan.nextWakeMin = nextSlotMin % 60;
    } else {
        // Normal hours: wake every 30 min (:00 / :30), UNLESS it's 07:30..07:44 on a working day -> wake at 07:45!
        int targetMin;
        if (plan.isWorkingDay && minsOfDay >= (7 * 60 + 30) && minsOfDay < (7 * 60 + 45)) {
            targetMin = 7 * 60 + 45;
            int targetSec = targetMin * 60 + 15;
            int delta = targetSec - secOfDay;
            if (delta < 20) delta = 20;
            plan.sleepSeconds = (uint64_t)delta;
        } else {
            targetMin = ((minsOfDay / 30) + 1) * 30;
            int targetSec = targetMin * 60 + 15;
            int delta = targetSec - secOfDay;
            if (delta < 120) delta += 1800;
            plan.sleepSeconds = (uint64_t)delta;
        }
        plan.nextWakeHour = (targetMin / 60) % 24;
        plan.nextWakeMin = targetMin % 60;
    }
    return plan;
}
