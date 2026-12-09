#include "ui_traffic.h"
#include "font_renderer.h"

static void drawYellowTextOnWhite(DisplayType& d, uint8_t fontId, int16_t x, int16_t y, const char* txt) {
    // 1px black outline makes yellow strokes crisp and legible on white e-Paper
    static const int8_t DX[4] = { -1, 1, 0, 0 };
    static const int8_t DY[4] = { 0, 0, -1, 1 };
    for (int i = 0; i < 4; i++) {
        gFonts.drawText(d, fontId, x + DX[i], y + DY[i], txt, C_BLACK);
    }
    gFonts.drawText(d, fontId, x, y, txt, C_YELLOW);
}

static void drawRoadSign(DisplayType& d, int16_t y, uint16_t signBg,
                         const TunnelItem& item, bool isFastest) {
    const int16_t x = 16;
    const int16_t w = 768;
    const int16_t h = 96;

    // Outer sign body + authentic white highway sign inner border
    d.fillRoundRect(x, y, w, h, 10, signBg);
    d.drawRoundRect(x, y, w, h, 10, C_BLACK);
    d.drawRoundRect(x + 4, y + 4, w - 8, h - 8, 7, C_WHITE);
    d.drawRoundRect(x + 5, y + 5, w - 10, h - 10, 6, C_WHITE);

    // Yellow HK Route Shield
    d.fillRoundRect(x + 18, y + 20, 52, 56, 7, C_YELLOW);
    d.drawRoundRect(x + 18, y + 20, 52, 56, 7, C_BLACK);
    gFonts.drawCenteredText(d, FONT_LG, x + 44, y + 29, item.routeNo, C_BLACK);

    // Tunnel Name (Large Traditional Chinese)
    gFonts.drawText(d, FONT_LG, x + 86, y + 14, item.titleTc, C_WHITE);

    // Right-side Journey Time Box (x=562, w=192, h=74; leaves room for 2-digit + 分鐘)
    const int16_t tx = x + 562;
    const int16_t ty = y + 11;
    const int16_t tw = 192;
    const int16_t th = 74;

    // Fastest badge next to title
    if (isFastest) {
        int16_t titleW = gFonts.measureText(FONT_LG, item.titleTc);
        int16_t bx = x + 98 + titleW;
        if (bx + 114 < tx - 4) {
            d.fillRoundRect(bx, y + 18, 110, 28, 5, C_YELLOW);
            gFonts.drawCenteredText(d, FONT_SM, bx + 55, y + 21, "★ 最快路線", C_BLACK);
        }
    }

    // Direction / Destination subtitle
    char dirBuf[64];
    const char* arrow = (strcmp(item.routeNo, "6") == 0) ? "↗ " :
                        (strcmp(item.routeNo, "7") == 0 ? "↑ " : "→ ");
    snprintf(dirBuf, sizeof(dirBuf), "%s%s", arrow, item.viaTc);
    uint16_t subCol = (signBg == C_GREEN) ? C_YELLOW : C_WHITE;
    gFonts.drawText(d, FONT_SM, x + 86, y + 58, dirBuf, subCol);

    uint16_t boxBg = C_WHITE;
    uint16_t numCol = C_BLACK;
    uint16_t tagBg = C_GREEN;
    uint16_t tagFg = C_WHITE;
    const char* statusTxt = "暢順";

    if (!item.valid || (item.journeyType == 1 && item.minutes < 0)) {
        boxBg = C_WHITE;
        numCol = C_BLACK;
        tagBg = C_BLACK;
        tagFg = C_WHITE;
        statusTxt = "暫無數據";
    } else if (item.journeyType == 2) {
        boxBg = C_RED;
        numCol = C_WHITE;
        tagBg = C_BLACK;
        tagFg = C_YELLOW;
        statusTxt = (item.journeyData == 3) ? "隧道封閉" :
                    (item.journeyData == 1 ? "交通擠塞" : "無數據");
    } else {
        if (item.colourId == 1) {
            // Red = congestion
            boxBg = C_WHITE;
            numCol = C_RED;
            tagBg = C_RED;
            tagFg = C_WHITE;
            statusTxt = "擠塞";
        } else if (item.colourId == 2) {
            // Yellow = busy
            boxBg = C_WHITE;
            numCol = C_YELLOW;
            tagBg = C_YELLOW;
            tagFg = C_BLACK;
            statusTxt = "繁忙";
        } else {
            // Green = free
            boxBg = C_WHITE;
            numCol = C_GREEN;
            tagBg = C_GREEN;
            tagFg = C_WHITE;
            statusTxt = "暢順";
        }
    }

    d.fillRoundRect(tx, ty, tw, th, 8, boxBg);
    d.drawRoundRect(tx, ty, tw, th, 8, C_BLACK);
    d.drawRoundRect(tx + 1, ty + 1, tw - 2, th - 2, 7, C_BLACK);

    if (item.valid && item.journeyType == 1 && item.minutes >= 0) {
        char minNum[12];
        snprintf(minNum, sizeof(minNum), "%d", item.minutes);
        int16_t nw = gFonts.measureText(FONT_BIG, minNum);
        int16_t unitW = gFonts.measureText(FONT_SM, "分鐘");
        const int16_t gap = 8;
        int16_t totalW = nw + gap + unitW;
        int16_t areaW = tw - 58;
        int16_t startX = tx + (areaW - totalW) / 2 + 2;
        if (startX < tx + 6) startX = tx + 6;
        int16_t unitX = startX + nw + gap;
        if (unitX + unitW > tx + tw - 57) {
            unitX = tx + tw - 57 - unitW;
        }

        if (numCol == C_YELLOW) {
            drawYellowTextOnWhite(d, FONT_BIG, startX, ty + 2, minNum);
            drawYellowTextOnWhite(d, FONT_SM, unitX, ty + 42, "分鐘");
        } else {
            gFonts.drawText(d, FONT_BIG, startX, ty + 2, minNum, numCol);
            gFonts.drawText(d, FONT_SM, unitX, ty + 42, "分鐘", numCol);
        }

        // Status indicator pill on right edge of time box
        d.fillRoundRect(tx + tw - 54, ty + 21, 46, 32, 5, tagBg);
        d.drawRoundRect(tx + tw - 54, ty + 21, 46, 32, 5, C_BLACK);
        gFonts.drawCenteredText(d, FONT_SM, tx + tw - 31, ty + 26, statusTxt, tagFg);
    } else {
        gFonts.drawCenteredText(d, FONT_MD, tx + tw / 2, ty + 23, statusTxt, numCol);
    }
}

void renderTrafficPage(DisplayType& d, const struct tm& nowTm,
                       const TrafficData& t, const WeatherData& w,
                       const SystemStatus& st, bool isAutoMorning) {
    d.setRotation(0);
    d.setFullWindow();
    d.firstPage();
    do {
        d.fillScreen(C_WHITE);

        (void)isAutoMorning;
        drawTopHeader(d, nowTm, st);

        // Gantry Info Sub-header (y=52..82)
        d.fillRoundRect(16, 54, 768, 30, 5, C_BLACK);
        char origBuf[64];
        snprintf(origBuf, sizeof(origBuf), "起點：%s", t.locationLabel);
        gFonts.drawText(d, FONT_SM, 28, 58, origBuf, C_YELLOW);

        char tdTime[64];
        if (t.valid) {
            snprintf(tdTime, sizeof(tdTime), "運輸署數據 %s ・ 下次更新 %02d:%02d",
                     t.captureTime, st.nextWakeHour, st.nextWakeMin);
        } else {
            snprintf(tdTime, sizeof(tdTime), "暫時未能連接運輸署數據");
        }
        gFonts.drawRightText(d, FONT_SM, 772, 58, tdTime, C_WHITE);

        // Find fastest valid tunnel (strictly minimum minutes among valid items)
        int fastestIdx = -1;
        int minTime = 9999;
        for (int i = 0; i < 3; i++) {
            if (t.tunnels[i].valid && t.tunnels[i].journeyType == 1 && t.tunnels[i].minutes >= 0) {
                if (t.tunnels[i].minutes < minTime) {
                    minTime = t.tunnels[i].minutes;
                    fastestIdx = i;
                }
            }
        }

        // Draw 3 Road Signboards
        drawRoadSign(d, 90,  C_GREEN, t.tunnels[0], fastestIdx == 0);
        drawRoadSign(d, 194, C_BLUE,  t.tunnels[1], fastestIdx == 1);
        drawRoadSign(d, 298, C_GREEN, t.tunnels[2], fastestIdx == 2);

        // Mini Weather & Indoor Strip (y=400..428)
        drawMiniWeatherStrip(d, w, st, "香港運輸署行車時間顯示器 (JTIS v2)");

        drawTabBar(d, 1);
    } while (d.nextPage());
}
