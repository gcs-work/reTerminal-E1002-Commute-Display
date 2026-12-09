#include "ui_weather.h"
#include "font_renderer.h"

static void getComfortLabel(float temp, float rh, const char*& label, uint16_t& col) {
    if (temp >= 28.0f) {
        label = "偏熱";
        col = C_RED;
    } else if (temp <= 17.5f) {
        label = "偏涼";
        col = C_BLUE;
    } else if (rh >= 75.0f) {
        label = "潮濕";
        col = C_BLUE;
    } else if (rh <= 35.0f) {
        label = "乾燥";
        col = C_YELLOW;
    } else {
        label = "舒適";
        col = C_GREEN;
    }
}

static int findTomorrowIndex(const struct tm& nowTm, const WeatherData& w) {
    if (!w.forecastValid || w.dayCount == 0) return -1;
    time_t nowSec = mktime(const_cast<struct tm*>(&nowTm));
    if (nowSec > 1700000000) {
        time_t tmrSec = nowSec + 86400;
        struct tm tmr{};
        localtime_r(&tmrSec, &tmr);
        char ymd[40];
        snprintf(ymd, sizeof(ymd), "%04d%02d%02d", tmr.tm_year + 1900, tmr.tm_mon + 1, tmr.tm_mday);
        for (uint8_t i = 0; i < w.dayCount; i++) {
            if (strcmp(w.days[i].dateStr, ymd) == 0) return i;
        }
    }
    return 0;
}

static const char* wmoToShortTc(int wmo) {
    if (wmo == 0) return "天晴";
    if (wmo == 1 || wmo == 2) return "間晴";
    if (wmo == 3) return "多雲";
    if (wmo == 45 || wmo == 48) return "有霧";
    if (wmo >= 51 && wmo <= 57) return "微雨";
    if (wmo >= 61 && wmo <= 67) return "有雨";
    if (wmo >= 80 && wmo <= 82) return "驟雨";
    if (wmo >= 95) return "雷暴";
    return "多雲";
}

static void drawMiniWmoIcon(DisplayType& d, int wmo, int16_t cx, int16_t cy) {
    if (wmo == 0) {
        d.fillCircle(cx, cy, 6, C_YELLOW);
        d.drawCircle(cx, cy, 6, C_BLACK);
        d.drawLine(cx, cy - 9, cx, cy - 8, C_RED);
        d.drawLine(cx, cy + 8, cx, cy + 9, C_RED);
        d.drawLine(cx - 9, cy, cx - 8, cy, C_RED);
        d.drawLine(cx + 8, cy, cx + 9, cy, C_RED);
    } else if (wmo == 1 || wmo == 2) {
        d.fillCircle(cx - 4, cy - 3, 5, C_YELLOW);
        d.drawCircle(cx - 4, cy - 3, 5, C_BLACK);
        d.fillRoundRect(cx - 5, cy - 1, 13, 8, 3, C_BLACK);
        d.fillRoundRect(cx - 4, cy, 11, 6, 2, C_WHITE);
    } else if ((wmo >= 51 && wmo <= 67) || (wmo >= 80 && wmo <= 82)) {
        d.fillRoundRect(cx - 8, cy - 7, 16, 8, 3, C_BLACK);
        d.fillRoundRect(cx - 7, cy - 6, 14, 6, 2, C_WHITE);
        d.fillRect(cx - 5, cy + 3, 2, 5, C_BLUE);
        d.fillRect(cx,     cy + 4, 2, 5, C_BLUE);
        d.fillRect(cx + 5, cy + 3, 2, 5, C_BLUE);
    } else if (wmo >= 95) {
        d.fillRoundRect(cx - 8, cy - 7, 16, 8, 3, C_BLACK);
        d.fillTriangle(cx + 1, cy + 1, cx - 3, cy + 6, cx + 2, cy + 6, C_RED);
        d.fillTriangle(cx + 2, cy + 5, cx - 1, cy + 10, cx + 4, cy + 5, C_YELLOW);
    } else {
        // Cloudy / Fog
        d.fillCircle(cx - 4, cy, 5, C_BLACK);
        d.fillCircle(cx + 2, cy - 2, 6, C_BLACK);
        d.fillRoundRect(cx - 7, cy - 1, 15, 7, 3, C_BLACK);
        d.fillCircle(cx - 4, cy, 4, C_WHITE);
        d.fillCircle(cx + 2, cy - 2, 5, C_WHITE);
        d.fillRoundRect(cx - 6, cy, 13, 5, 2, C_WHITE);
    }
}

static void drawUmbrellaGlyph(DisplayType& d, int16_t cx, int16_t cy, uint16_t canopyCol) {
    // Upper dome canopy (7px radius semicircle) + top tip
    d.fillCircle(cx, cy + 1, 7, canopyCol);
    d.fillRect(cx - 8, cy + 1, 17, 9, C_WHITE);
    d.drawFastHLine(cx - 7, cy, 15, canopyCol);
    d.drawFastVLine(cx, cy - 8, 3, C_BLACK);

    // Shaft & J-hook handle
    d.drawFastVLine(cx, cy + 1, 7, C_BLACK);
    d.drawFastHLine(cx, cy + 7, 3, C_BLACK);
    d.drawPixel(cx + 2, cy + 6, C_BLACK);
}

static void drawUvSunGlyph(DisplayType& d, int16_t cx, int16_t cy) {
    // Short red rays around yellow sun disc
    d.drawFastVLine(cx, cy - 8, 2, C_RED);
    d.drawFastVLine(cx, cy + 7, 2, C_RED);
    d.drawFastHLine(cx - 8, cy, 2, C_RED);
    d.drawFastHLine(cx + 7, cy, 2, C_RED);
    d.drawPixel(cx - 6, cy - 6, C_RED);
    d.drawPixel(cx + 6, cy - 6, C_RED);
    d.drawPixel(cx - 6, cy + 6, C_RED);
    d.drawPixel(cx + 6, cy + 6, C_RED);

    // Sun body
    d.fillCircle(cx, cy, 5, C_YELLOW);
    d.drawCircle(cx, cy, 5, C_BLACK);

    // Black sunglasses across face (3x2 tapered lenses with 1px bridge gap)
    d.drawFastHLine(cx - 4, cy - 1, 9, C_BLACK);
    d.fillRect(cx - 3, cy - 1, 3, 2, C_BLACK);
    d.fillRect(cx + 1, cy - 1, 3, 2, C_BLACK);
    d.drawFastHLine(cx - 2, cy + 1, 2, C_BLACK);
    d.drawFastHLine(cx + 1, cy + 1, 2, C_BLACK);
}

static void drawSunHorizonGlyph(DisplayType& d, int16_t cx, int16_t cy, bool isRise) {
    uint16_t sunCol = isRise ? C_YELLOW : C_RED;
    d.fillCircle(cx, cy + 1, 6, sunCol);
    d.drawCircle(cx, cy + 1, 6, C_BLACK);
    d.fillRect(cx - 9, cy + 3, 18, 6, C_WHITE);
    d.drawFastHLine(cx - 9, cy + 3, 18, C_BLACK);
    if (isRise) {
        d.fillTriangle(cx, cy - 9, cx - 3, cy - 5, cx + 3, cy - 5, C_RED);
    } else {
        d.fillTriangle(cx, cy + 9, cx - 3, cy + 5, cx + 3, cy + 5, C_BLUE);
    }
}

void renderWeatherPage(DisplayType& d, const struct tm& nowTm,
                       const WeatherData& w, const SystemStatus& st) {
    d.setRotation(0);
    d.setFullWindow();
    d.firstPage();
    do {
        d.fillScreen(C_WHITE);

        drawTopHeader(d, nowTm, st);

        // ===== Left Main Card (50%): Outdoor (HKO) + Sunrise/Sunset + Indoor (SHT40) =====
        d.drawRoundRect(16, 60, 378, 362, 10, C_BLACK);
        d.drawRoundRect(17, 61, 376, 360, 9, C_BLACK);

        char stationHdr[48];
        snprintf(stationHdr, sizeof(stationHdr), "室外實況・%s", w.stationName);
        gFonts.drawText(d, FONT_SM, 28, 70, stationHdr, C_BLUE);

        if (w.valid) {
            char upd[48];
            snprintf(upd, sizeof(upd), "天文台 %s", w.updateTime);
            gFonts.drawRightText(d, FONT_SM, 380, 70, upd, C_BLACK);

            drawHkoIcon(d, w.iconCode, 64, 136, 0.85f);

            char tempBuf[16];
            snprintf(tempBuf, sizeof(tempBuf), "%d°", w.tkoTemp);
            gFonts.drawText(d, FONT_BIG, 112, 100, tempBuf, C_BLACK);

            uint8_t descFont = (gFonts.measureText(FONT_MD, w.weatherDesc) <= 146) ? FONT_MD : FONT_SM;
            gFonts.drawText(d, descFont, 236, (descFont == FONT_MD) ? 100 : 104, w.weatherDesc, C_BLACK);

            char rhBuf[24];
            snprintf(rhBuf, sizeof(rhBuf), "相對濕度 %d%%", w.humidity);
            gFonts.drawText(d, FONT_SM, 236, 134, rhBuf, C_BLUE);

            if (w.uvIndex >= 0) {
                char uvBuf[48];
                snprintf(uvBuf, sizeof(uvBuf), "紫外線 %d (%s)", w.uvIndex, w.uvDesc);
                gFonts.drawText(d, FONT_SM, 236, 160, uvBuf, C_RED);
            } else {
                char hkoBuf[32];
                snprintf(hkoBuf, sizeof(hkoBuf), "天文台總部 %d°C", w.hkoTemp);
                gFonts.drawText(d, FONT_SM, 236, 160, hkoBuf, C_BLACK);
            }
        } else {
            gFonts.drawText(d, FONT_MD, 28, 126, "暫時無法獲取天文台數據", C_RED);
        }

        // Sunrise & Sunset Bar (y=186..214)
        d.drawRoundRect(28, 186, 354, 28, 5, C_BLACK);
        drawSunHorizonGlyph(d, 44, 200, true);
        char srBuf[24], ssBuf[24];
        snprintf(srBuf, sizeof(srBuf), "今日日出 %s", w.sunValid ? w.sunrise : "--:--");
        snprintf(ssBuf, sizeof(ssBuf), "今日日落 %s", w.sunValid ? w.sunset  : "--:--");
        gFonts.drawText(d, FONT_SM, 58, 189, srBuf, C_BLACK);
        d.drawFastVLine(205, 190, 20, C_BLACK);
        drawSunHorizonGlyph(d, 221, 200, false);
        gFonts.drawText(d, FONT_SM, 235, 189, ssBuf, C_BLACK);

        // Warning / Status Pill (y=220..252)
        if (w.warningText[0] != '\0') {
            d.fillRoundRect(28, 220, 354, 32, 6, C_RED);
            char wBuf[96];
            strlcpy(wBuf, w.warningText, sizeof(wBuf));
            gFonts.drawText(d, FONT_SM, 38, 225, wBuf, C_WHITE);
        } else {
            d.fillRoundRect(28, 220, 354, 32, 6, C_YELLOW);
            char nextBuf[80];
            snprintf(nextBuf, sizeof(nextBuf), "目前無生效警告・下次更新 %02d:%02d",
                     st.nextWakeHour, st.nextWakeMin);
            gFonts.drawCenteredText(d, FONT_SM, 205, 225, nextBuf, C_BLACK);
        }

        d.drawFastHLine(28, 262, 354, C_BLACK);

        // Indoor SHT40 Section (y=272..414)
        gFonts.drawText(d, FONT_SM, 28, 274, "室內環境感測 (SHT40)", C_GREEN);
        if (st.shtValid) {
            char inTemp[16];
            snprintf(inTemp, sizeof(inTemp), "%.1f°", st.indoorTemp);
            gFonts.drawText(d, FONT_BIG, 28, 314, inTemp, C_BLACK);

            char inRh[16];
            snprintf(inRh, sizeof(inRh), "%d%%", (int)(st.indoorRh + 0.5f));
            gFonts.drawText(d, FONT_LG, 216, 318, inRh, C_BLUE);
            gFonts.drawText(d, FONT_SM, 216, 362, "室內濕度", C_BLACK);

            const char* comfort = "舒適";
            uint16_t comCol = C_GREEN;
            getComfortLabel(st.indoorTemp, st.indoorRh, comfort, comCol);
            d.fillRoundRect(298, 322, 84, 42, 8, comCol);
            uint16_t comFg = (comCol == C_YELLOW) ? C_BLACK : C_WHITE;
            gFonts.drawCenteredText(d, FONT_MD, 340, 329, comfort, comFg);
        } else {
            gFonts.drawText(d, FONT_MD, 28, 330, "SHT40 未就緒", C_RED);
        }

        // ===== Right Top Card (50%): Tomorrow Forecast (y=60..208) =====
        int tmrIdx = findTomorrowIndex(nowTm, w);
        d.fillRoundRect(406, 60, 378, 148, 10, C_BLUE);

        if (tmrIdx >= 0) {
            const ForecastDay& tmr = w.days[tmrIdx];
            char tmrHdr[40];
            snprintf(tmrHdr, sizeof(tmrHdr), "明日・%s", tmr.weekStr);
            gFonts.drawText(d, FONT_SM, 422, 70, tmrHdr, C_YELLOW);
            gFonts.drawRightText(d, FONT_SM, 770, 70, tmr.dateShort, C_WHITE);

            char rangeBuf[24];
            snprintf(rangeBuf, sizeof(rangeBuf), "%d° – %d°C", tmr.minTemp, tmr.maxTemp);
            gFonts.drawText(d, FONT_LG, 422, 96, rangeBuf, C_WHITE);

            d.fillRoundRect(714, 94, 58, 50, 7, C_WHITE);
            drawHkoIcon(d, tmr.iconCode, 743, 119, 0.48f);

            gFonts.drawWrappedText(d, FONT_SM, 422, 134, 284, 2, 2, tmr.weather, C_WHITE);

            char rhLine[48];
            snprintf(rhLine, sizeof(rhLine), "濕度 %d–%d%% ・ 降雨：%s",
                     tmr.minRh, tmr.maxRh, tmr.psr);
            gFonts.drawText(d, FONT_SM, 422, 182, rhLine, C_YELLOW);
        } else {
            gFonts.drawText(d, FONT_MD, 422, 90, "明日天氣預報", C_YELLOW);
            gFonts.drawText(d, FONT_SM, 422, 136, "未能讀取預報資料", C_WHITE);
        }

        // ===== Right Bottom Card (50%): Next 6 Hours Hour-by-Hour (y=216..422) =====
        d.drawRoundRect(406, 216, 378, 206, 10, C_BLACK);
        d.drawRoundRect(407, 217, 376, 204, 9, C_BLACK);
        d.fillRoundRect(408, 218, 374, 30, 8, C_BLACK);
        gFonts.drawCenteredText(d, FONT_SM, 595, 222, "未來 6 小時逐時天氣", C_YELLOW);

        if (w.hourlyValid) {
            for (int i = 0; i < 6; i++) {
                int16_t ry = 252 + i * 27;
                if (i > 0) d.drawFastHLine(418, ry - 1, 354, C_BLACK);
                const HourlyPoint& hp = w.hourly[i];
                if (!hp.valid) continue;

                gFonts.drawText(d, FONT_SM, 418, ry + 3, hp.timeHm, C_BLACK);
                drawMiniWmoIcon(d, hp.wmoCode, 497, ry + 13);
                gFonts.drawText(d, FONT_SM, 511, ry + 3, wmoToShortTc(hp.wmoCode), C_BLACK);

                char rainBuf[12];
                snprintf(rainBuf, sizeof(rainBuf), "%d%%", hp.rainProb);
                uint16_t rainCol = (hp.rainProb >= 60) ? C_RED : ((hp.rainProb >= 20) ? C_BLUE : C_BLACK);
                int16_t rainW = gFonts.measureText(FONT_SM, rainBuf);
                uint16_t umbCol = (hp.rainProb >= 60) ? C_RED : C_BLUE;
                drawUmbrellaGlyph(d, 625 - rainW - 11, ry + 13, umbCol);
                gFonts.drawRightText(d, FONT_SM, 625, ry + 3, rainBuf, rainCol);

                char uvBuf[12];
                snprintf(uvBuf, sizeof(uvBuf), "UV%d", hp.uvIndex);
                uint16_t uvCol = (hp.uvIndex >= 6) ? C_RED : ((hp.uvIndex >= 3) ? C_BLUE : C_BLACK);
                int16_t uvW = gFonts.measureText(FONT_SM, uvBuf);
                drawUvSunGlyph(d, 706 - uvW - 12, ry + 13);
                gFonts.drawRightText(d, FONT_SM, 706, ry + 3, uvBuf, uvCol);

                char tBuf[12];
                snprintf(tBuf, sizeof(tBuf), "%d°C", hp.tempC);
                uint16_t tCol = (hp.tempC >= 28) ? C_RED : ((hp.tempC <= 18) ? C_BLUE : C_BLACK);
                gFonts.drawRightText(d, FONT_SM, 772, ry + 3, tBuf, tCol);
            }
        } else {
            gFonts.drawCenteredText(d, FONT_SM, 595, 318, "未能讀取逐時預報", C_RED);
        }

        drawTabBar(d, 2);
    } while (d.nextPage());
}

void renderForecastPage(DisplayType& d, const struct tm& nowTm,
                        const WeatherData& w, const SystemStatus& st,
                        const char* ssid, const char* jtisLoc) {
    d.setRotation(0);
    d.setFullWindow();
    d.firstPage();
    do {
        d.fillScreen(C_WHITE);
        drawTopHeader(d, nowTm, st);

        for (int i = 0; i < 5; i++) {
            int16_t x = 16 + i * 155;
            int16_t y = 60;
            int16_t cw = 147;
            int16_t ch = 294;

            d.drawRoundRect(x, y, cw, ch, 8, C_BLACK);
            uint16_t hdrBg = (i == 0) ? C_BLUE : C_BLACK;
            d.fillRoundRect(x + 2, y + 2, cw - 4, 48, 6, hdrBg);

            if (i < w.dayCount) {
                const ForecastDay& fd = w.days[i];
                gFonts.drawCenteredText(d, FONT_SM, x + cw / 2, y + 6, fd.dateShort, C_YELLOW);
                gFonts.drawCenteredText(d, FONT_SM, x + cw / 2, y + 27, fd.weekStr, C_WHITE);

                drawHkoIcon(d, fd.iconCode, x + cw / 2, y + 92, 0.72f);

                char tr[20];
                snprintf(tr, sizeof(tr), "%d–%d°", fd.minTemp, fd.maxTemp);
                gFonts.drawCenteredText(d, FONT_MD, x + cw / 2, y + 136, tr, C_BLACK);

                char rh[20];
                snprintf(rh, sizeof(rh), "濕度 %d–%d%%", fd.minRh, fd.maxRh);
                gFonts.drawCenteredText(d, FONT_SM, x + cw / 2, y + 170, rh, C_BLUE);

                char psr[20];
                snprintf(psr, sizeof(psr), "降雨:%s", fd.psr);
                uint16_t psrBg = C_GREEN;
                uint16_t psrFg = C_WHITE;
                if (strstr(fd.psr, "高") != nullptr) {
                    psrBg = C_RED;
                } else if (strcmp(fd.psr, "中") == 0) {
                    psrBg = C_YELLOW;
                    psrFg = C_BLACK;
                }
                d.fillRoundRect(x + 14, y + 198, cw - 28, 26, 5, psrBg);
                gFonts.drawCenteredText(d, FONT_SM, x + cw / 2, y + 201, psr, psrFg);

                gFonts.drawWrappedText(d, FONT_SM, x + 10, y + 232, cw - 20, 2, 2, fd.weather, C_BLACK);
            } else {
                gFonts.drawCenteredText(d, FONT_SM, x + cw / 2, y + 130, "無資料", C_BLACK);
            }
        }

        // System Diagnostics Bar
        d.drawRoundRect(16, 364, 768, 58, 8, C_BLACK);
        char sys1[96];
        snprintf(sys1, sizeof(sys1), "Wi-Fi：%s (%d dBm)   |   電池：%.2fV (%d%%)   |   隧道起點：%s",
                 ssid ? ssid : "-", st.rssi, st.battVolt, st.battPct, jtisLoc ? jtisLoc : "N11");
        gFonts.drawText(d, FONT_SM, 28, 370, sys1, C_BLACK);
        gFonts.drawText(d, FONT_SM, 28, 396,
                        "提示：長按頂部右側綠色重整鍵約 3 秒，可隨時重新進入 Wi-Fi 設定頁面。",
                        C_BLUE);

        drawTabBar(d, 3);
    } while (d.nextPage());
}
