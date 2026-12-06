#include "ui_common.h"
#include "font_renderer.h"

static const char* kWeekdaysTc[] = {"日", "一", "二", "三", "四", "五", "六"};

static void drawWifiBars(DisplayType& d, int16_t x, int16_t y, bool ok, int rssi, uint16_t barCol) {
    if (!ok) {
        // Red X mark
        d.drawLine(x, y + 3, x + 12, y + 15, barCol);
        d.drawLine(x + 1, y + 3, x + 13, y + 15, barCol);
        d.drawLine(x + 12, y + 3, x, y + 15, barCol);
        d.drawLine(x + 13, y + 3, x + 1, y + 15, barCol);
        return;
    }
    int bars = (rssi >= -62) ? 3 : ((rssi >= -76) ? 2 : 1);
    for (int i = 0; i < 3; i++) {
        int16_t bh = 5 + i * 4;
        int16_t bx = x + i * 5;
        int16_t by = y + 16 - bh;
        if (i < bars) d.fillRect(bx, by, 3, bh, barCol);
        else d.drawRect(bx, by, 3, bh, barCol);
    }
}

void drawTopHeader(DisplayType& d, const struct tm& nowTm, const char* badgeText,
                   uint16_t badgeColor, const SystemStatus& st) {
    d.fillRect(0, 0, 800, 48, C_BLACK);

    char dateBuf[40];
    const char* wk = (nowTm.tm_wday >= 0 && nowTm.tm_wday <= 6) ? kWeekdaysTc[nowTm.tm_wday] : "-";
    snprintf(dateBuf, sizeof(dateBuf), "%d月%d日 (週%s) %02d:%02d",
             nowTm.tm_mon + 1, nowTm.tm_mday, wk, nowTm.tm_hour, nowTm.tm_min);
    gFonts.drawText(d, FONT_MD, 14, 10, dateBuf, C_WHITE);

    // Mode Badge
    int16_t curX = 276;
    if (badgeText && badgeText[0] != '\0') {
        int16_t bw = gFonts.measureText(FONT_SM, badgeText) + 18;
        d.fillRoundRect(curX, 9, bw, 30, 5, badgeColor);
        uint16_t fg = (badgeColor == C_YELLOW || badgeColor == C_WHITE) ? C_BLACK : C_WHITE;
        gFonts.drawCenteredText(d, FONT_SM, curX + bw / 2, 13, badgeText, fg);
        curX += bw + 10;
    }

    // Wi-Fi & Data Connectivity Status Pill
    uint16_t netBg = C_RED;
    uint16_t netFg = C_WHITE;
    const char* netLabel = "Wi-Fi 斷線";
    if (st.wifiOk && st.dataOk) {
        netBg = C_GREEN;
        netFg = C_WHITE;
        netLabel = "Wi-Fi・連線正常";
    } else if (st.wifiOk && !st.dataOk) {
        netBg = C_YELLOW;
        netFg = C_BLACK;
        netLabel = "Wi-Fi✓・數據失敗";
    }

    int16_t lblW = gFonts.measureText(FONT_SM, netLabel);
    int16_t pillW = 24 + lblW + 14;
    int16_t pillX = 678 - pillW;
    if (pillX < curX) pillX = curX;
    d.fillRoundRect(pillX, 9, pillW, 30, 5, netBg);
    drawWifiBars(d, pillX + 7, 14, st.wifiOk, st.rssi, netFg);
    gFonts.drawText(d, FONT_SM, pillX + 26, 13, netLabel, netFg);

    // Battery icon + percentage on top right
    char batBuf[16];
    snprintf(batBuf, sizeof(batBuf), "%d%%", st.battPct);
    uint16_t batCol = (st.battPct <= 20) ? C_RED : (st.battPct <= 45 ? C_YELLOW : C_GREEN);
    gFonts.drawRightText(d, FONT_SM, 742, 13, batBuf, C_WHITE);

    int16_t ix = 748, iy = 15, iw = 34, ih = 18;
    d.drawRect(ix, iy, iw, ih, C_WHITE);
    d.fillRect(ix + iw, iy + 5, 4, 8, C_WHITE);
    int16_t fillW = ((iw - 4) * constrain(st.battPct, 0, 100)) / 100;
    if (fillW > 0) d.fillRect(ix + 2, iy + 2, fillW, ih - 4, batCol);
}

void drawTabBar(DisplayType& d, uint8_t currentPageIdx) {
    const int16_t y = 434;
    const int16_t h = 36;
    const int16_t w = 186;
    const int16_t gap = 8;
    const char* labels[4] = {"港鐵巴士", "隧道交通", "天氣主頁", "五天預報"};

    for (int i = 0; i < 4; i++) {
        int16_t x = 16 + i * (w + gap);
        bool active = (i == currentPageIdx);
        if (active) {
            d.fillRoundRect(x, y, w, h, 7, C_BLUE);
            d.fillRect(x + 10, y + h - 5, w - 20, 4, C_YELLOW);
            d.drawRoundRect(x, y, w, h, 7, C_BLACK);
            gFonts.drawCenteredText(d, FONT_MD, x + w / 2, y + 3, labels[i], C_WHITE);
        } else {
            d.fillRoundRect(x, y, w, h, 7, C_WHITE);
            d.drawRoundRect(x, y, w, h, 7, C_BLACK);
            gFonts.drawCenteredText(d, FONT_SM, x + w / 2, y + 7, labels[i], C_BLACK);
        }
    }
}

void drawMiniWeatherStrip(DisplayType& d, const WeatherData& w,
                          const SystemStatus& st, const char* fallbackText) {
    d.drawRoundRect(16, 400, 768, 28, 5, C_BLACK);
    char miniBuf[192];
    if (w.valid && st.shtValid) {
        if (w.forecastValid && w.dayCount > 0) {
            snprintf(miniBuf, sizeof(miniBuf),
                     "室外(%s) %d°C %s  |  室內 %.1f°C %d%%  |  明日 %d–%d°C",
                     w.stationName, w.tkoTemp, w.weatherDesc,
                     st.indoorTemp, (int)(st.indoorRh + 0.5f),
                     w.days[0].minTemp, w.days[0].maxTemp);
        } else {
            snprintf(miniBuf, sizeof(miniBuf),
                     "室外(%s) %d°C %s  |  室內 %.1f°C %d%%",
                     w.stationName, w.tkoTemp, w.weatherDesc,
                     st.indoorTemp, (int)(st.indoorRh + 0.5f));
        }
    } else if (st.shtValid) {
        snprintf(miniBuf, sizeof(miniBuf), "室內 %.1f°C  相對濕度 %d%%",
                 st.indoorTemp, (int)(st.indoorRh + 0.5f));
    } else {
        strlcpy(miniBuf, fallbackText ? fallbackText : "", sizeof(miniBuf));
    }
    gFonts.drawCenteredText(d, FONT_SM, 400, 403, miniBuf, C_BLACK);
}

static void drawSun(DisplayType& d, int16_t cx, int16_t cy, int16_t r) {
    d.fillCircle(cx, cy, r, C_YELLOW);
    d.drawCircle(cx, cy, r, C_BLACK);
    for (int a = 0; a < 8; a++) {
        float ang = a * 0.785398f;
        int16_t x1 = cx + (int16_t)(cosf(ang) * (r + 5));
        int16_t y1 = cy + (int16_t)(sinf(ang) * (r + 5));
        int16_t x2 = cx + (int16_t)(cosf(ang) * (r + 13));
        int16_t y2 = cy + (int16_t)(sinf(ang) * (r + 13));
        d.drawLine(x1, y1, x2, y2, C_RED);
        d.drawLine(x1 + 1, y1, x2 + 1, y2, C_RED);
    }
}

static void drawCloud(DisplayType& d, int16_t cx, int16_t cy, float s, uint16_t fillCol) {
    int16_t r1 = (int16_t)(16 * s);
    int16_t r2 = (int16_t)(21 * s);
    int16_t r3 = (int16_t)(14 * s);
    int16_t bx = cx - (int16_t)(22 * s);
    int16_t bw = (int16_t)(46 * s);
    int16_t by = cy + (int16_t)(2 * s);
    int16_t bh = (int16_t)(18 * s);

    d.fillCircle(cx - (int16_t)(16 * s), cy + (int16_t)(2 * s), r1 + 2, C_BLACK);
    d.fillCircle(cx + (int16_t)(2 * s),  cy - (int16_t)(6 * s), r2 + 2, C_BLACK);
    d.fillCircle(cx + (int16_t)(20 * s), cy + (int16_t)(4 * s), r3 + 2, C_BLACK);
    d.fillRoundRect(bx - 2, by - 2, bw + 4, bh + 4, 8, C_BLACK);

    d.fillCircle(cx - (int16_t)(16 * s), cy + (int16_t)(2 * s), r1, fillCol);
    d.fillCircle(cx + (int16_t)(2 * s),  cy - (int16_t)(6 * s), r2, fillCol);
    d.fillCircle(cx + (int16_t)(20 * s), cy + (int16_t)(4 * s), r3, fillCol);
    d.fillRoundRect(bx, by, bw, bh, 6, fillCol);
}

void drawHkoIcon(DisplayType& d, int iconCode, int16_t cx, int16_t cy, float scale) {
    if (iconCode == 50 || (iconCode >= 70 && iconCode <= 75) || iconCode == 90) {
        drawSun(d, cx, cy, (int16_t)(24 * scale));
    } else if (iconCode == 51 || iconCode == 52 || iconCode == 77) {
        drawSun(d, cx - (int16_t)(14 * scale), cy - (int16_t)(12 * scale), (int16_t)(17 * scale));
        drawCloud(d, cx + (int16_t)(6 * scale), cy + (int16_t)(8 * scale), scale * 0.9f, C_WHITE);
    } else if (iconCode == 53 || iconCode == 54) {
        drawSun(d, cx - (int16_t)(14 * scale), cy - (int16_t)(14 * scale), (int16_t)(16 * scale));
        drawCloud(d, cx + (int16_t)(4 * scale), cy + (int16_t)(2 * scale), scale * 0.88f, C_WHITE);
        for (int i = -1; i <= 1; i++) {
            int16_t rx = cx + i * (int16_t)(12 * scale);
            int16_t ry = cy + (int16_t)(24 * scale);
            d.fillRect(rx, ry, 3, (int16_t)(10 * scale), C_BLUE);
        }
    } else if (iconCode == 62 || iconCode == 63 || iconCode == 64) {
        drawCloud(d, cx, cy - (int16_t)(6 * scale), scale, C_WHITE);
        int drops = (iconCode == 62) ? 2 : (iconCode == 63 ? 3 : 4);
        for (int i = 0; i < drops; i++) {
            int16_t rx = cx - (int16_t)((drops - 1) * 7 * scale) + i * (int16_t)(14 * scale);
            int16_t ry = cy + (int16_t)(20 * scale);
            d.fillRect(rx, ry, 4, (int16_t)(12 * scale), C_BLUE);
        }
    } else if (iconCode == 65) {
        drawCloud(d, cx, cy - (int16_t)(8 * scale), scale, C_WHITE);
        int16_t lx = cx, ly = cy + (int16_t)(16 * scale);
        d.fillTriangle(lx + 4, ly, lx - 8, ly + (int16_t)(14 * scale), lx + 2, ly + (int16_t)(14 * scale), C_RED);
        d.fillTriangle(lx + 2, ly + (int16_t)(10 * scale), lx - 4, ly + (int16_t)(26 * scale), lx + 10, ly + (int16_t)(10 * scale), C_YELLOW);
    } else if (iconCode >= 83 && iconCode <= 85) {
        drawCloud(d, cx, cy - (int16_t)(10 * scale), scale * 0.85f, C_WHITE);
        for (int i = 0; i < 3; i++) {
            int16_t fy = cy + (int16_t)((14 + i * 8) * scale);
            d.fillRect(cx - (int16_t)(24 * scale), fy, (int16_t)(48 * scale), 3, C_BLACK);
        }
    } else {
        drawCloud(d, cx, cy, scale, C_WHITE);
    }
}

void renderSetupScreen(DisplayType& d) {
    d.setRotation(0);
    d.setFullWindow();
    d.firstPage();
    do {
        d.fillScreen(C_WHITE);
        d.fillRect(0, 0, 800, 64, C_BLUE);
        gFonts.drawCenteredText(d, FONT_LG, 400, 14, "reTerminal E1002 Wi-Fi 初次設定", C_WHITE);

        d.drawRoundRect(40, 90, 720, 320, 12, C_BLACK);
        gFonts.drawText(d, FONT_LG, 72, 120, "請使用 iPhone 進行以下設定：", C_BLACK);

        gFonts.drawText(d, FONT_MD, 72, 182, "1. 打開 iPhone「設定」→「Wi-Fi」", C_BLACK);
        gFonts.drawText(d, FONT_MD, 72, 224, "2. 連接熱點名稱：", C_BLACK);
        d.fillRoundRect(290, 218, 220, 38, 6, C_GREEN);
        gFonts.drawCenteredText(d, FONT_MD, 400, 224, "E1002-Setup", C_WHITE);

        gFonts.drawText(d, FONT_MD, 72, 276, "3. 瀏覽器會自動彈出設定頁（或開啟 192.168.4.1）", C_BLACK);
        gFonts.drawText(d, FONT_MD, 72, 318, "4. 輸入家中 2.4GHz Wi-Fi 密碼並儲存", C_BLACK);
        gFonts.drawText(d, FONT_SM, 72, 368, "提示：日後長按頂部右側綠色重整鍵約 3 秒，可隨時重新設定 Wi-Fi。", C_BLUE);
    } while (d.nextPage());
}
