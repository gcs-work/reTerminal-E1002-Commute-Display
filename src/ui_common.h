#pragma once

#include <Arduino.h>
#include <time.h>
#include "display_driver.h"
#include "hk_data.h"

struct SystemStatus {
    float indoorTemp = 0.0f;
    float indoorRh = 0.0f;
    bool shtValid = false;
    float battVolt = 0.0f;
    int battPct = 100;
    int nextWakeHour = 0;
    int nextWakeMin = 0;
    bool isWorkingDay = true;
    bool isHoliday = false;
    bool wifiOk = false;
    bool dataOk = false;
    int rssi = 0;
};

// Draw top bar (48px tall) with HK date/time, mode badge, Wi-Fi/connectivity status, and battery
void drawTopHeader(DisplayType& d, const struct tm& nowTm, const char* badgeText,
                   uint16_t badgeColor, const SystemStatus& st);

// Draw bottom 4-tab page bar: [港鐵巴士] [隧道交通] [天氣主頁] [五天預報]
void drawTabBar(DisplayType& d, uint8_t currentPageIdx);

// Draw single-row outdoor/indoor/tomorrow weather strip at y=400..428
void drawMiniWeatherStrip(DisplayType& d, const WeatherData& w,
                          const SystemStatus& st, const char* fallbackText);

// Draw crisp vector HKO weather icon centered at (cx, cy) with given scale (1.0 = ~80x80)
void drawHkoIcon(DisplayType& d, int iconCode, int16_t cx, int16_t cy, float scale = 1.0f);

// Setup portal instructions screen
void renderSetupScreen(DisplayType& d);
