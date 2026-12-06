#include "ui_transit.h"
#include "font_renderer.h"

static void drawTkoTunnelBadge(DisplayType& d, int16_t rightX, int16_t y, const TunnelItem& tkot) {
    uint16_t bg = C_BLACK;
    if (tkot.valid) {
        if (tkot.colourId == 3) bg = C_GREEN;
        else if (tkot.colourId == 2) bg = C_YELLOW;
        else if (tkot.colourId == 1) bg = C_RED;
    }
    const int16_t bw = 48;
    const int16_t bh = 24;
    int16_t bx = rightX - bw;

    d.fillRoundRect(bx, y, bw, bh, 5, bg);
    d.drawRoundRect(bx, y, bw, bh, 5, C_BLACK);

    // Font in white; add subtle 1px black shadow on Yellow for e-Ink legibility
    if (bg == C_YELLOW) {
        gFonts.drawCenteredText(d, FONT_SM, bx + bw / 2 + 1, y + 2, "將隧", C_BLACK);
    }
    gFonts.drawCenteredText(d, FONT_SM, bx + bw / 2, y + 1, "將隧", C_WHITE);
}

static void drawBusCard(DisplayType& d, int16_t y, const BusRouteInfo& b,
                        bool isKmb, const TunnelItem& tkot) {
    const int16_t x = 16;
    const int16_t w = 378;
    const int16_t h = 106;

    d.drawRoundRect(x, y, w, h, 8, C_BLACK);
    d.drawRoundRect(x + 1, y + 1, w - 2, h - 2, 7, C_BLACK);

    // Operator Route Shield
    uint16_t badgeBg = isKmb ? C_RED : C_YELLOW;
    uint16_t badgeFg = isKmb ? C_WHITE : C_BLACK;
    d.fillRoundRect(x + 10, y + 10, 78, 32, 6, badgeBg);
    d.drawRoundRect(x + 10, y + 10, 78, 32, 6, C_BLACK);
    gFonts.drawCenteredText(d, FONT_MD, x + 49, y + 13, b.route, badgeFg);

    // Destination
    char destHdr[40];
    snprintf(destHdr, sizeof(destHdr), "往 %s", b.destTc);
    gFonts.drawText(d, FONT_MD, x + 98, y + 11, destHdr, C_BLACK);

    // Right side: [將隧] congestion badge to the left of [九巴/城巴]
    int16_t opW = gFonts.measureText(FONT_SM, b.operatorName);
    gFonts.drawRightText(d, FONT_SM, x + w - 12, y + 14, b.operatorName, isKmb ? C_RED : C_BLUE);
    drawTkoTunnelBadge(d, x + w - 12 - opW - 8, y + 12, tkot);

    // Bus Stop Name
    char stopLine[56];
    snprintf(stopLine, sizeof(stopLine), "車站：%s", b.stopTc);
    gFonts.drawText(d, FONT_SM, x + 12, y + 45, stopLine, C_BLUE);

    // Next 2 Scheduled / Live Arrivals
    for (int i = 0; i < 2; i++) {
        int16_t px = x + 10 + i * 182;
        int16_t py = y + 68;
        int16_t pw = 176;
        int16_t ph = 30;

        if (i < b.count && b.etas[i].valid) {
            const BusEta& e = b.etas[i];
            // Walking time to stop is ~10 min: highlight < 10 min in Red
            bool tooClose = (e.minutes < 10);
            uint16_t pillBg = tooClose ? C_RED : C_WHITE;
            uint16_t pillFg = tooClose ? C_WHITE : C_BLACK;
            d.fillRoundRect(px, py, pw, ph, 5, pillBg);
            d.drawRoundRect(px, py, pw, ph, 5, C_BLACK);

            char etaTxt[44];
            if (e.minutes == 0) {
                snprintf(etaTxt, sizeof(etaTxt), "即將 (%s)%s",
                         e.timeHm, e.isScheduled ? " 未開車" : "");
            } else {
                snprintf(etaTxt, sizeof(etaTxt), "%d分 (%s)%s",
                         e.minutes, e.timeHm, e.isScheduled ? " 未開車" : "");
                if (gFonts.measureText(FONT_SM, etaTxt) > pw - 8) {
                    snprintf(etaTxt, sizeof(etaTxt), "%d分 %s%s",
                             e.minutes, e.timeHm, e.isScheduled ? " 未開車" : "");
                }
            }
            gFonts.drawCenteredText(d, FONT_SM, px + pw / 2, py + 4, etaTxt, pillFg);
        } else {
            d.fillRoundRect(px, py, pw, ph, 5, C_WHITE);
            d.drawRoundRect(px, py, pw, ph, 5, C_BLACK);
            const char* emptyMsg = b.fetchOk ? "暫無班次" : "未能連線";
            gFonts.drawCenteredText(d, FONT_SM, px + pw / 2, py + 4, emptyMsg, C_BLACK);
        }
    }
}

static void drawMtrPlatformBox(DisplayType& d, int16_t y, int16_t h,
                               const MtrPlatform& p, const char* dirHint,
                               uint16_t hdrBg, const TransitData& tr) {
    const int16_t x = 406;
    const int16_t w = 378;

    d.drawRoundRect(x, y, w, h, 8, C_BLACK);
    d.drawRoundRect(x + 1, y + 1, w - 2, h - 2, 7, C_BLACK);

    // Merged MTR TKO + Platform Header Strip (no timestamp)
    bool hasAlert = (tr.mtrApiOk && (tr.mtrStatus != 1 || tr.mtrDelay));
    uint16_t barBg = (tr.mtrApiOk && tr.mtrStatus != 1) ? C_RED : hdrBg;
    d.fillRoundRect(x + 2, y + 2, w - 4, 36, 6, barBg);
    gFonts.drawText(d, FONT_SM, x + 10, y + 9, "港鐵將軍澳", C_YELLOW);

    d.fillCircle(x + 114, y + 20, 12, C_YELLOW);
    char pNo[4];
    snprintf(pNo, sizeof(pNo), "%u", (unsigned)p.platNo);
    gFonts.drawCenteredText(d, FONT_SM, x + 114, y + 9, pNo, C_BLACK);

    char hdr[48];
    snprintf(hdr, sizeof(hdr), "號月台・%s", dirHint);
    gFonts.drawText(d, FONT_SM, x + 130, y + 9, hdr, C_WHITE);

    if (tr.mtrApiOk && tr.mtrStatus == 1 && tr.mtrDelay) {
        d.fillRoundRect(x + w - 66, y + 7, 58, 24, 4, C_RED);
        d.drawRoundRect(x + w - 66, y + 7, 58, 24, 4, C_WHITE);
        gFonts.drawCenteredText(d, FONT_SM, x + w - 37, y + 8, "延誤", C_WHITE);
    }

    if (!tr.mtrApiOk) {
        gFonts.drawCenteredText(d, FONT_MD, x + w / 2, y + h / 2, "暫時無法獲取港鐵數據", C_RED);
        return;
    }
    if (tr.mtrStatus != 1) {
        d.fillRoundRect(x + 12, y + 48, w - 24, 28, 5, C_RED);
        gFonts.drawCenteredText(d, FONT_SM, x + w / 2, y + 51, "港鐵服務受阻 / 特別列車安排", C_WHITE);
        gFonts.drawWrappedText(d, FONT_SM, x + 14, y + 86, w - 28, 3, 3,
                               tr.mtrAlertMsg[0] ? tr.mtrAlertMsg : "請留意港鐵站內廣播", C_BLACK);
        return;
    }
    if (p.count == 0) {
        gFonts.drawCenteredText(d, FONT_MD, x + w / 2, y + h / 2, "服務時間已過 / 暫無列車", C_BLACK);
        return;
    }

    int16_t rowH = (h - 44) / 3;
    for (int i = 0; i < 3; i++) {
        int16_t ry = y + 42 + i * rowH;
        if (i > 0) d.drawFastHLine(x + 12, ry - 2, w - 24, C_BLACK);

        if (i < p.count && p.trains[i].valid) {
            const MtrTrain& m = p.trains[i];

            char idxStr[6];
            snprintf(idxStr, sizeof(idxStr), "%d.", i + 1);
            gFonts.drawText(d, FONT_SM, x + 14, ry + 9, idxStr, C_BLACK);

            gFonts.drawText(d, FONT_MD, x + 42, ry + 5, m.destTc, C_BLACK);
            gFonts.drawText(d, FONT_SM, x + 150, ry + 9, m.timeHm, C_BLUE);

            bool soon = (m.ttnt <= 2);
            uint16_t pillBg = hasAlert ? C_RED : (soon ? C_GREEN : C_YELLOW);
            uint16_t pillFg = (hasAlert || soon) ? C_WHITE : C_BLACK;
            d.fillRoundRect(x + 256, ry + 4, 108, 30, 6, pillBg);
            d.drawRoundRect(x + 256, ry + 4, 108, 30, 6, C_BLACK);

            char minBuf[24];
            if (m.ttnt <= 0) strlcpy(minBuf, "即將到達", sizeof(minBuf));
            else snprintf(minBuf, sizeof(minBuf), "%d 分鐘", m.ttnt);
            gFonts.drawCenteredText(d, FONT_SM, x + 310, ry + 8, minBuf, pillFg);
        } else {
            gFonts.drawText(d, FONT_SM, x + 14, ry + 9, "-", C_BLACK);
        }
    }
}

void renderTransitPage(DisplayType& d, const struct tm& nowTm,
                       const TransitData& tr, const TrafficData& tf,
                       const WeatherData& w, const SystemStatus& st,
                       bool isAutoRush) {
    d.setRotation(0);
    d.setFullWindow();
    d.firstPage();
    do {
        d.fillScreen(C_WHITE);
        const char* badge = isAutoRush ? "早晨出門模式" : "5分鐘實時";
        uint16_t badgeCol = isAutoRush ? C_YELLOW : C_GREEN;
        if (tr.mtrApiOk && (tr.mtrStatus != 1 || tr.mtrDelay)) {
            badge = "港鐵服務提示";
            badgeCol = C_RED;
        }
        drawTopHeader(d, nowTm, badge, badgeCol, st);

        // Left Half: 3 Bus Cards (all 3 use TKO Tunnel -> tf.tunnels[1] TKOT)
        const TunnelItem& tkot = tf.tunnels[1];
        drawBusCard(d, 56,  tr.buses[0], true,  tkot);  // 296D KMB
        drawBusCard(d, 172, tr.buses[1], false, tkot);  // 793 CTB
        drawBusCard(d, 288, tr.buses[2], false, tkot);  // 796P CTB

        // Right Half: 2 MTR Platform Boxes (no time in Platform 1 header)
        drawMtrPlatformBox(d, 56,  164, tr.plat1, "往 寶琳/康城", C_GREEN, tr);
        drawMtrPlatformBox(d, 230, 164, tr.plat2, "往 北角/調景嶺", C_BLUE, tr);

        // Mini Weather & Indoor Strip (y=400..428)
        drawMiniWeatherStrip(d, w, st, "港鐵將軍澳站及巴士實時到站");

        drawTabBar(d, 0);
    } while (d.nextPage());
}
