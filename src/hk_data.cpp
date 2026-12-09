#include "hk_data.h"
#include "app_log.h"
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

static const char* HKO_RHRREAD_URL = "https://data.weather.gov.hk/weatherAPI/opendata/weather.php?dataType=rhrread&lang=tc";
static const char* HKO_FND_URL     = "https://data.weather.gov.hk/weatherAPI/opendata/weather.php?dataType=fnd&lang=tc";
static const char* TD_JTIS_URL     = "https://resource.data.one.gov.hk/td/jss/Journeytimev2.xml";

const char* hkoIconToTc(int code) {
    switch (code) {
        case 50: return "陽光充沛";
        case 51: return "間有陽光";
        case 52: return "短暫陽光";
        case 53: return "陽光驟雨";
        case 54: return "短暫陽光有驟雨";
        case 60: return "多雲";
        case 61: return "密雲";
        case 62: return "微雨";
        case 63: return "有雨";
        case 64: return "大雨";
        case 65: return "雷暴";
        case 70:
        case 71:
        case 72:
        case 73:
        case 74:
        case 75: return "天色良好";
        case 76: return "大致多雲";
        case 77: return "天色大致良好";
        case 80: return "大風";
        case 81: return "乾燥";
        case 82: return "潮濕";
        case 83: return "有霧";
        case 84: return "薄霧";
        case 85: return "煙霞";
        case 90: return "炎熱";
        case 91: return "溫暖";
        case 92: return "清涼";
        case 93: return "寒冷";
        default: return "多雲";
    }
}

static void extractHhMm(const char* iso, char* out, size_t outSz) {
    // e.g. "2026-12-05T13:45:00+08:00"
    if (!iso || strlen(iso) < 16) {
        strlcpy(out, "--:--", outSz);
        return;
    }
    const char* t = strchr(iso, 'T');
    if (t && strlen(t) >= 6) {
        snprintf(out, outSz, "%.5s", t + 1);
    } else {
        strlcpy(out, "--:--", outSz);
    }
}

static bool httpsGetString(const char* url, String& outBody) {
    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    http.useHTTP10(true);
    http.setTimeout(15000);
    if (!http.begin(client, url)) {
        LOG_PRINTF("[http] begin failed: %s\n", url);
        return false;
    }
    http.addHeader("Accept-Encoding", "identity");
    int code = http.GET();
    if (code != HTTP_CODE_OK) {
        LOG_PRINTF("[http] GET %s -> HTTP %d\n", url, code);
        http.end();
        return false;
    }
    outBody = http.getString();
    http.end();
    LOG_PRINTF("[http] GET %s -> %u bytes\n", url, (unsigned)outBody.length());
    return outBody.length() > 0;
}

bool fetchHkoWeather(WeatherData& out, const char* district, bool fetchForecast) {
    out.valid = false;
    strlcpy(out.stationName, district ? district : "將軍澳", sizeof(out.stationName));

    String rhrBody;
    if (!httpsGetString(HKO_RHRREAD_URL, rhrBody)) {
        return false;
    }

    JsonDocument filter;
    filter["icon"][0] = true;
    filter["updateTime"] = true;
    filter["temperature"]["data"][0]["place"] = true;
    filter["temperature"]["data"][0]["value"] = true;
    filter["humidity"]["data"][0]["value"] = true;
    filter["uvindex"]["data"][0]["value"] = true;
    filter["uvindex"]["data"][0]["desc"] = true;
    filter["warningMessage"][0] = true;

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, rhrBody, DeserializationOption::Filter(filter));
    if (err) {
        LOG_PRINTF("[hko] rhrread JSON error: %s\n", err.c_str());
        return false;
    }

    out.iconCode = doc["icon"][0] | 50;
    strlcpy(out.weatherDesc, hkoIconToTc(out.iconCode), sizeof(out.weatherDesc));
    out.humidity = doc["humidity"]["data"][0]["value"] | 0;
    extractHhMm(doc["updateTime"] | "", out.updateTime, sizeof(out.updateTime));

    if (!doc["uvindex"]["data"].isNull() && doc["uvindex"]["data"].size() > 0) {
        out.uvIndex = doc["uvindex"]["data"][0]["value"] | -1;
        strlcpy(out.uvDesc, doc["uvindex"]["data"][0]["desc"] | "", sizeof(out.uvDesc));
    } else {
        out.uvIndex = -1;
        out.uvDesc[0] = '\0';
    }

    // Extract target district temp (將軍澳) + HKO HQ fallback
    bool foundDistrict = false;
    bool foundHko = false;
    JsonArray temps = doc["temperature"]["data"].as<JsonArray>();
    for (JsonObject t : temps) {
        const char* place = t["place"] | "";
        int val = t["value"] | 0;
        if (strcmp(place, out.stationName) == 0) {
            out.tkoTemp = val;
            foundDistrict = true;
        }
        if (strcmp(place, "香港天文台") == 0) {
            out.hkoTemp = val;
            foundHko = true;
        }
    }
    if (!foundDistrict && foundHko) {
        out.tkoTemp = out.hkoTemp;
        strlcpy(out.stationName, "香港天文台", sizeof(out.stationName));
    }

    // Join warning messages if any
    out.warningText[0] = '\0';
    JsonVariant warnVar = doc["warningMessage"];
    if (warnVar.is<JsonArray>()) {
        for (JsonVariant w : warnVar.as<JsonArray>()) {
            const char* ws = w.as<const char*>();
            if (ws && strlen(ws) > 0) {
                if (out.warningText[0] != '\0') strlcat(out.warningText, "・", sizeof(out.warningText));
                strlcat(out.warningText, ws, sizeof(out.warningText));
            }
        }
    }
    out.valid = (foundDistrict || foundHko);

    if (!fetchForecast) return out.valid;

    // Fetch 9-day forecast (fnd) using a clean HTTPClient/TLS session
    String fndBody;
    if (!httpsGetString(HKO_FND_URL, fndBody)) return out.valid;

    JsonDocument filter2;
    filter2["weatherForecast"][0]["forecastDate"] = true;
    filter2["weatherForecast"][0]["week"] = true;
    filter2["weatherForecast"][0]["forecastWeather"] = true;
    filter2["weatherForecast"][0]["forecastWind"] = true;
    filter2["weatherForecast"][0]["forecastMaxtemp"]["value"] = true;
    filter2["weatherForecast"][0]["forecastMintemp"]["value"] = true;
    filter2["weatherForecast"][0]["forecastMaxrh"]["value"] = true;
    filter2["weatherForecast"][0]["forecastMinrh"]["value"] = true;
    filter2["weatherForecast"][0]["ForecastIcon"] = true;
    filter2["weatherForecast"][0]["PSR"] = true;

    JsonDocument doc2;
    DeserializationError err2 = deserializeJson(doc2, fndBody, DeserializationOption::Filter(filter2));
    if (err2) {
        LOG_PRINTF("[hko] fnd JSON error: %s\n", err2.c_str());
        return out.valid;
    }

    JsonArray arr = doc2["weatherForecast"].as<JsonArray>();
    uint8_t idx = 0;
    for (JsonObject d : arr) {
        if (idx >= 5) break;
        ForecastDay& fd = out.days[idx];
        const char* ds = d["forecastDate"] | "";
        strlcpy(fd.dateStr, ds, sizeof(fd.dateStr));
        if (strlen(ds) == 8) {
            int mm = (ds[4] - '0') * 10 + (ds[5] - '0');
            int dd = (ds[6] - '0') * 10 + (ds[7] - '0');
            snprintf(fd.dateShort, sizeof(fd.dateShort), "%d月%d日", mm, dd);
        } else {
            strlcpy(fd.dateShort, "--", sizeof(fd.dateShort));
        }
        strlcpy(fd.weekStr, d["week"] | "", sizeof(fd.weekStr));
        strlcpy(fd.weather, d["forecastWeather"] | "", sizeof(fd.weather));
        strlcpy(fd.wind, d["forecastWind"] | "", sizeof(fd.wind));
        strlcpy(fd.psr, d["PSR"] | "", sizeof(fd.psr));
        fd.maxTemp = d["forecastMaxtemp"]["value"] | 0;
        fd.minTemp = d["forecastMintemp"]["value"] | 0;
        fd.maxRh   = d["forecastMaxrh"]["value"] | 0;
        fd.minRh   = d["forecastMinrh"]["value"] | 0;
        fd.iconCode = d["ForecastIcon"] | 50;
        idx++;
    }
    out.dayCount = idx;
    out.forecastValid = (idx > 0);
    return out.valid;
}

static bool extractTag(const String& block, const char* tag, String& outVal) {
    String openTag = String("<") + tag + ">";
    String closeTag = String("</") + tag + ">";
    int s = block.indexOf(openTag);
    if (s < 0) return false;
    s += openTag.length();
    int e = block.indexOf(closeTag, s);
    if (e < 0) return false;
    outVal = block.substring(s, e);
    outVal.trim();
    return true;
}

static void initTunnelDefaults(TrafficData& out, const char* primaryLoc) {
    strlcpy(out.locationId, primaryLoc, sizeof(out.locationId));
    if (strcmp(primaryLoc, "N13") == 0) {
        strlcpy(out.locationLabel, "翠嶺路東行（調景嶺）", sizeof(out.locationLabel));
    } else if (strcmp(primaryLoc, "N08") == 0) {
        strlcpy(out.locationLabel, "寶順路南行（頌明苑）", sizeof(out.locationLabel));
    } else {
        strlcpy(out.locationLabel, "寶邑路西行（調景嶺）", sizeof(out.locationLabel));
    }

    // [0]: TKO-Lam Tin Tunnel (Route 6)
    strlcpy(out.tunnels[0].destId, "TKOLTT", sizeof(out.tunnels[0].destId));
    strlcpy(out.tunnels[0].routeNo, "6", sizeof(out.tunnels[0].routeNo));
    strlcpy(out.tunnels[0].titleTc, "將軍澳—藍田隧道", sizeof(out.tunnels[0].titleTc));
    strlcpy(out.tunnels[0].viaTc, "往茶果嶺・九龍東・東隧方向", sizeof(out.tunnels[0].viaTc));

    // [1]: TKO Tunnel (Route 7)
    strlcpy(out.tunnels[1].destId, "TKOT", sizeof(out.tunnels[1].destId));
    strlcpy(out.tunnels[1].routeNo, "7", sizeof(out.tunnels[1].routeNo));
    strlcpy(out.tunnels[1].titleTc, "將軍澳隧道", sizeof(out.tunnels[1].titleTc));
    strlcpy(out.tunnels[1].viaTc, "往觀塘道・九龍東方向", sizeof(out.tunnels[1].viaTc));

    // [2]: Eastern Harbour Crossing (Route 2)
    strlcpy(out.tunnels[2].destId, "EH", sizeof(out.tunnels[2].destId));
    strlcpy(out.tunnels[2].routeNo, "2", sizeof(out.tunnels[2].routeNo));
    strlcpy(out.tunnels[2].titleTc, "東區海底隧道", sizeof(out.tunnels[2].titleTc));
    strlcpy(out.tunnels[2].viaTc, "往鰂魚涌・香港島東區方向", sizeof(out.tunnels[2].viaTc));
}

bool fetchTdTraffic(TrafficData& out, const char* primaryLoc) {
    initTunnelDefaults(out, primaryLoc ? primaryLoc : "N11");
    out.valid = false;

    String xml;
    if (!httpsGetString(TD_JTIS_URL, xml)) return false;

    // Parse <jtis_journey_time> blocks; use primaryLoc, and fallback to N11/N13 if missing EH
    auto applyLocation = [&](const char* targetLoc, bool onlyIfEmpty) {
        int pos = 0;
        while (true) {
            int s = xml.indexOf("<jtis_journey_time>", pos);
            if (s < 0) break;
            int e = xml.indexOf("</jtis_journey_time>", s);
            if (e < 0) break;
            String blk = xml.substring(s, e);
            pos = e + 20;

            String loc, dst, cap, jtype, jdata, col;
            if (!extractTag(blk, "LOCATION_ID", loc)) continue;
            if (loc != targetLoc) continue;
            if (!extractTag(blk, "DESTINATION_ID", dst)) continue;

            for (int i = 0; i < 3; i++) {
                if (dst == out.tunnels[i].destId) {
                    if (onlyIfEmpty && out.tunnels[i].valid) continue;
                    extractTag(blk, "CAPTURE_DATE", cap);
                    extractTag(blk, "JOURNEY_TYPE", jtype);
                    extractTag(blk, "JOURNEY_DATA", jdata);
                    extractTag(blk, "COLOUR_ID", col);

                    out.tunnels[i].journeyType = jtype.toInt();
                    out.tunnels[i].journeyData = jdata.toInt();
                    out.tunnels[i].colourId    = col.toInt();
                    out.tunnels[i].minutes     = (out.tunnels[i].journeyType == 1) ? out.tunnels[i].journeyData : -1;
                    out.tunnels[i].valid       = true;
                    extractHhMm(cap.c_str(), out.captureTime, sizeof(out.captureTime));
                    out.valid = true;
                }
            }
        }
    };

    applyLocation(out.locationId, false);
    // If user chose N08/N09/N10 (which lack EH), supplement EH from N11
    if (!out.tunnels[2].valid) {
        applyLocation("N11", true);
    }

    return out.valid;
}

static bool parseIsoEpoch(const char* iso, time_t& outEpoch, char* outHm, size_t hmSz) {
    if (!iso || strlen(iso) < 19) return false;
    struct tm t{};
    if (sscanf(iso, "%d-%d-%d%*c%d:%d:%d",
               &t.tm_year, &t.tm_mon, &t.tm_mday,
               &t.tm_hour, &t.tm_min, &t.tm_sec) != 6) {
        return false;
    }
    snprintf(outHm, hmSz, "%02d:%02d", t.tm_hour, t.tm_min);
    t.tm_year -= 1900;
    t.tm_mon  -= 1;
    t.tm_isdst = 0;
    outEpoch = mktime(&t);
    return (outEpoch > 0);
}

static void fetchOneMtrLine(MtrLineStatus& out, const char* nameTc, const char* line, const char* sta) {
    strlcpy(out.nameTc, nameTc, sizeof(out.nameTc));
    out.apiOk = false;
    out.normal = true;
    out.delayed = false;
    out.ended = false;
    out.status = 1;
    out.alertMsg[0] = '\0';

    char url[128];
    snprintf(url, sizeof(url),
             "https://rt.data.gov.hk/v1/transport/mtr/getSchedule.php?line=%s&sta=%s&lang=TC",
             line, sta);
    String body;
    if (!httpsGetString(url, body)) return;

    JsonDocument filter;
    filter["status"] = true;
    filter["isdelay"] = true;
    filter["message"] = true;
    filter["error"]["errorCode"] = true;

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, body, DeserializationOption::Filter(filter));
    if (err) {
        LOG_PRINTF("[mtr] %s JSON error: %s\n", line, err.c_str());
        return;
    }

    out.apiOk = true;
    out.status = doc["status"] | 0;
    if (out.status == 1) {
        out.delayed = (strcmp(doc["isdelay"] | "N", "Y") == 0);
        out.normal = !out.delayed;
        if (out.delayed) {
            strlcpy(out.alertMsg, "列車服務延誤", sizeof(out.alertMsg));
        }
    } else {
        const char* errCode = doc["error"]["errorCode"] | "";
        const char* msg = doc["message"] | "";
        if (strcmp(errCode, "NT-204") == 0 || strstr(msg, "contents are empty") != nullptr) {
            // Nightly non-service hours ("The contents are empty!"): not an incident
            out.ended = true;
            out.normal = true;
        } else {
            out.normal = false;
            strlcpy(out.alertMsg, msg[0] ? msg : "服務受阻或特別安排", sizeof(out.alertMsg));
        }
    }
}

void fetchMtrStatus(TransitData& out) {
    fetchOneMtrLine(out.mtrLines[0], "將軍澳線", "TKL", "TKO");
    fetchOneMtrLine(out.mtrLines[1], "觀塘線",   "KTL", "TIK");
    fetchOneMtrLine(out.mtrLines[2], "港島線",   "ISL", "NOP");

    out.mtrApiOk = (out.mtrLines[0].apiOk || out.mtrLines[1].apiOk || out.mtrLines[2].apiOk);
    out.mtrAnyAlert = false;
    for (int i = 0; i < 3; i++) {
        if (out.mtrLines[i].apiOk && !out.mtrLines[i].normal) {
            out.mtrAnyAlert = true;
        }
    }
}

static void fetchBusEta(BusRouteInfo& b, const char* url, const char* expectedDir, time_t nowEpoch) {
    b.count = 0;
    b.fetchOk = false;

    String body;
    if (!httpsGetString(url, body)) return;

    JsonDocument filter;
    filter["data"][0]["dir"] = true;
    filter["data"][0]["seq"] = true;
    filter["data"][0]["eta"] = true;
    filter["data"][0]["rmk_tc"] = true;

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, body, DeserializationOption::Filter(filter));
    if (err) {
        LOG_PRINTF("[bus] %s JSON error: %s\n", b.route, err.c_str());
        return;
    }
    b.fetchOk = true;

    JsonArray arr = doc["data"].as<JsonArray>();
    for (JsonObject item : arr) {
        if (b.count >= 2) break;
        const char* dir = item["dir"] | "";
        if (expectedDir && expectedDir[0] != '\0' && strcmp(dir, expectedDir) != 0) continue;

        const char* etaStr = item["eta"] | "";
        if (strlen(etaStr) < 19) continue;

        time_t etaEpoch = 0;
        char hm[8] = "";
        if (!parseIsoEpoch(etaStr, etaEpoch, hm, sizeof(hm))) continue;
        if (etaEpoch + 60 < nowEpoch) continue;

        int diffMin = (int)((etaEpoch - nowEpoch + 20) / 60);
        if (diffMin < 0) diffMin = 0;

        BusEta& e = b.etas[b.count++];
        strlcpy(e.timeHm, hm, sizeof(e.timeHm));
        e.minutes = diffMin;
        const char* rmk = item["rmk_tc"] | "";
        int seq = item["seq"] | 0;
        e.isScheduled = (strstr(rmk, "原定") != nullptr || seq == 1);
        e.valid = true;
    }
}

static void setBusMeta(BusRouteInfo& b, const char* route, const char* op,
                       const char* dest, const char* stop, const char* via, uint8_t tunnelIdx) {
    strlcpy(b.route, route, sizeof(b.route));
    strlcpy(b.operatorName, op, sizeof(b.operatorName));
    strlcpy(b.destTc, dest, sizeof(b.destTc));
    strlcpy(b.stopTc, stop, sizeof(b.stopTc));
    strlcpy(b.viaTc, via, sizeof(b.viaTc));
    b.tunnelIdx = tunnelIdx;
}

bool fetchTransitData(TransitData& out, const struct tm& nowTm) {
    time_t nowEpoch = mktime(const_cast<struct tm*>(&nowTm));
    if (nowEpoch < 1700000000) nowEpoch = time(nullptr);

    fetchMtrStatus(out);

    // Left column: [0]=290E (top, 將藍 -> 0), [1]=296D (mid, 將隧 -> 1), [2]=793 (bot, 將隧 -> 1)
    setBusMeta(out.buses[0], "290E", "九巴", "荃灣西站", "將軍澳中心", "葵芳・大窩口・荃灣", 0);
    fetchBusEta(out.buses[0], "https://data.etabus.gov.hk/v1/transport/kmb/eta/A1C5849926BE3289/290E/1", "O", nowEpoch);

    setBusMeta(out.buses[1], "296D", "九巴", "九龍站", "唐明街公園", "佐敦・尖沙咀・柯士甸", 1);
    fetchBusEta(out.buses[1], "https://data.etabus.gov.hk/v1/transport/kmb/eta/AB5CF1D729028A16/296D/1", "O", nowEpoch);

    setBusMeta(out.buses[2], "793", "城巴", "蘇屋", "彩明苑彩貴閣", "九龍灣・九龍城・旺角・深水埗", 1);
    fetchBusEta(out.buses[2], "https://rt.data.gov.hk/v2/transport/citybus/eta/CTB/002916/793", "O", nowEpoch);

    // Right column (under MTR panel): [3]=796P (mid, 將隧 -> 1), [4]=795X (bot, 將隧 -> 1)
    setBusMeta(out.buses[3], "796P", "城巴", "尖沙咀東", "將軍澳站", "佐敦・尖沙咀", 1);
    fetchBusEta(out.buses[3], "https://rt.data.gov.hk/v2/transport/citybus/eta/CTB/002918/796P", "O", nowEpoch);

    setBusMeta(out.buses[4], "795X", "城巴", "蘇屋", "TKO Spot (唐明街)", "油麻地・旺角・美孚・長沙灣", 1);
    fetchBusEta(out.buses[4], "https://rt.data.gov.hk/v2/transport/citybus/eta/CTB/002906/795X", "O", nowEpoch);

    out.busValid = false;
    for (int i = 0; i < 5; i++) {
        if (out.buses[i].fetchOk) out.busValid = true;
    }
    return (out.mtrApiOk || out.busValid);
}

bool fetchHourlyAndSun(WeatherData& out, const struct tm& nowTm) {
    out.sunValid = false;
    out.hourlyValid = false;

    // 1. Official HKO Sunrise & Sunset for today
    if (nowTm.tm_year >= 120) {
        char srsUrl[160];
        snprintf(srsUrl, sizeof(srsUrl),
                 "https://data.weather.gov.hk/weatherAPI/opendata/opendata.php?dataType=SRS&lang=tc&rformat=json&year=%d&month=%d&day=%d",
                 nowTm.tm_year + 1900, nowTm.tm_mon + 1, nowTm.tm_mday);
        String srsBody;
        if (httpsGetString(srsUrl, srsBody)) {
            JsonDocument srsDoc;
            if (!deserializeJson(srsDoc, srsBody)) {
                const char* rise = srsDoc["data"][0][1] | "";
                const char* set  = srsDoc["data"][0][3] | "";
                if (strlen(rise) >= 5 && strlen(set) >= 5) {
                    strlcpy(out.sunrise, rise, sizeof(out.sunrise));
                    strlcpy(out.sunset, set, sizeof(out.sunset));
                    out.sunValid = true;
                }
            }
        }
    }

    // 2. Open-Meteo next 6h hourly forecast for Tseung Kwan O (plus sunrise/sunset fallback)
    String omBody;
    const char* omUrl = "https://api.open-meteo.com/v1/forecast?latitude=22.3075&longitude=114.2600"
                        "&hourly=temperature_2m,precipitation_probability,weather_code,uv_index"
                        "&daily=sunrise,sunset&timezone=Asia%2FHong_Kong&forecast_days=2";
    if (!httpsGetString(omUrl, omBody)) {
        return out.sunValid;
    }

    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, omBody);
    if (err) {
        LOG_PRINTF("[meteo] JSON error: %s\n", err.c_str());
        return out.sunValid;
    }

    if (!out.sunValid) {
        const char* sr = doc["daily"]["sunrise"][0] | "";
        const char* ss = doc["daily"]["sunset"][0] | "";
        if (strlen(sr) >= 16 && strlen(ss) >= 16) {
            snprintf(out.sunrise, sizeof(out.sunrise), "%.5s", sr + 11);
            snprintf(out.sunset, sizeof(out.sunset), "%.5s", ss + 11);
            out.sunValid = true;
        }
    }

    JsonArray times = doc["hourly"]["time"].as<JsonArray>();
    JsonArray temps = doc["hourly"]["temperature_2m"].as<JsonArray>();
    JsonArray rains = doc["hourly"]["precipitation_probability"].as<JsonArray>();
    JsonArray wmos  = doc["hourly"]["weather_code"].as<JsonArray>();
    JsonArray uvs   = doc["hourly"]["uv_index"].as<JsonArray>();

    if (times.isNull() || temps.isNull()) return out.sunValid;

    // Build next 6 full-hour timestamps starting at current hour + 1
    struct tm baseTm = nowTm;
    baseTm.tm_min = 0;
    baseTm.tm_sec = 0;
    baseTm.tm_isdst = 0;
    time_t baseEpoch = mktime(&baseTm);
    if (baseEpoch < 1700000000) return out.sunValid;

    for (int h = 0; h < 6; h++) {
        time_t slotEpoch = baseEpoch + (time_t)(h + 1) * 3600;
        struct tm slotTm{};
        localtime_r(&slotEpoch, &slotTm);
        char targetIso[64];
        snprintf(targetIso, sizeof(targetIso), "%04d-%02d-%02dT%02d:00",
                 slotTm.tm_year + 1900, slotTm.tm_mon + 1, slotTm.tm_mday, slotTm.tm_hour);

        out.hourly[h].valid = false;
        for (size_t i = 0; i < times.size(); i++) {
            const char* ts = times[i] | "";
            if (strcmp(ts, targetIso) == 0) {
                snprintf(out.hourly[h].timeHm, sizeof(out.hourly[h].timeHm), "%02d:00", slotTm.tm_hour);
                float tVal = temps[i] | 0.0f;
                out.hourly[h].tempC    = (int)lroundf(tVal);
                out.hourly[h].rainProb = rains[i] | 0;
                out.hourly[h].wmoCode  = wmos[i] | 0;
                float uvVal = (!uvs.isNull() && i < uvs.size()) ? (uvs[i] | 0.0f) : 0.0f;
                out.hourly[h].uvIndex  = (int)lroundf(uvVal);
                out.hourly[h].valid    = true;
                out.hourlyValid        = true;
                break;
            }
        }
    }

    return (out.sunValid || out.hourlyValid);
}
