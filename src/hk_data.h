#pragma once

#include <Arduino.h>
#include <time.h>

struct ForecastDay {
    char dateStr[12];   // e.g. "20261206"
    char dateShort[16]; // e.g. "12月06日"
    char weekStr[16];   // e.g. "星期日"
    char weather[160];
    char wind[96];
    char psr[16];       // 降雨機率: 低/中低/中/中高/高
    int  minTemp;
    int  maxTemp;
    int  minRh;
    int  maxRh;
    int  iconCode;
};

struct HourlyPoint {
    char timeHm[8] = "";     // e.g. "01:00"
    int  tempC = 0;
    int  rainProb = 0;       // %
    int  wmoCode = 0;
    bool valid = false;
};

struct WeatherData {
    bool valid = false;
    bool forecastValid = false;
    bool hourlyValid = false;
    bool sunValid = false;
    int  tkoTemp = 0;        // 將軍澳室外氣溫
    int  hkoTemp = 0;        // 天文台總部氣溫
    int  humidity = 0;       // 相對濕度 %
    int  iconCode = 50;
    int  uvIndex = -1;
    char uvDesc[24] = "";
    char sunrise[8] = "";    // e.g. "06:49"
    char sunset[8] = "";     // e.g. "17:39"
    char stationName[32] = "將軍澳";
    char weatherDesc[48] = "";
    char warningText[200] = "";
    char updateTime[24] = "";
    ForecastDay days[5]{};
    uint8_t dayCount = 0;
    HourlyPoint hourly[6]{};
};

struct TunnelItem {
    char destId[12];
    char routeNo[8];
    char titleTc[36];
    char viaTc[48];
    int  minutes = -1;
    int  colourId = -1;     // 1=紅(擠塞), 2=黃(繁忙), 3=綠(暢順), -1=不適用
    int  journeyType = 1;   // 1=行車時間, 2=圖像(1擠塞/3封閉/4無)
    int  journeyData = -1;
    bool valid = false;
};

struct TrafficData {
    bool valid = false;
    char locationId[8] = "N11";
    char locationLabel[48] = "寶邑路西行（調景嶺）";
    char captureTime[24] = "";
    // [0]=將藍隧道(TKOLTT), [1]=將軍澳隧道(TKOT), [2]=東區海底隧道(EH)
    TunnelItem tunnels[3]{};
};

struct MtrTrain {
    char destTc[20] = "";
    char timeHm[8] = "";
    int  ttnt = -1;
    bool valid = false;
};

struct MtrPlatform {
    uint8_t platNo = 1;
    MtrTrain trains[3]{};
    uint8_t count = 0;
};

struct BusEta {
    char timeHm[8] = "";
    int  minutes = -1;
    bool isScheduled = false;
    bool valid = false;
};

struct BusRouteInfo {
    char route[8] = "";
    char operatorName[8] = "";
    char destTc[24] = "";
    char stopTc[40] = "";
    BusEta etas[2]{};
    uint8_t count = 0;
    bool fetchOk = false;
};

struct TransitData {
    bool mtrValid = false;
    bool mtrApiOk = false;
    bool mtrDelay = false;
    int  mtrStatus = 1;
    char mtrAlertMsg[160] = "";
    bool busValid = false;
    char mtrCurrTime[12] = "";
    MtrPlatform plat1{};
    MtrPlatform plat2{};
    // [0]=296D (九龍站 @ 唐明街公園), [1]=793 (蘇屋 @ 將軍澳天主教小學), [2]=796P (尖沙咀東 @ 唐明街公園)
    BusRouteInfo buses[3]{};
};

// Fetch HKO rhrread + fnd in Traditional Chinese
bool fetchHkoWeather(WeatherData& out, const char* district = "將軍澳", bool fetchForecast = true);

// Fetch today's sunrise/sunset (HKO SRS) and next 6h hourly forecast (Open-Meteo TKO)
bool fetchHourlyAndSun(WeatherData& out, const struct tm& nowTm);

// Fetch HK TD Journeytimev2.xml for TKO tunnels (primaryLoc = N11 or N13 or N08)
bool fetchTdTraffic(TrafficData& out, const char* primaryLoc = "N11");

// Fetch MTR TKO Station (Plat 1 & 2) + KMB 296D + CTB 793 & 796P
bool fetchTransitData(TransitData& out, const struct tm& nowTm);

// Helper: map HKO icon code to Traditional Chinese text
const char* hkoIconToTc(int code);
