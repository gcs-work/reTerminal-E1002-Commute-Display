#include "ui_transit.h"
#include "font_renderer.h"

static void drawTunnelBadge(DisplayType& d, int16_t rightX, int16_t y,
                            uint8_t tunnelIdx, const TunnelItem& tunnel) {
    uint16_t bg = C_BLACK;
    if (tunnel.valid) {
        if (tunnel.colourId == 3) bg = C_GREEN;
        else if (tunnel.colourId == 2) bg = C_YELLOW;
        else if (tunnel.colourId == 1) bg = C_RED;
    }
    const char* label = (tunnelIdx == 0) ? "將藍" : "將隧";
    const int16_t bw = 48;
    const int16_t bh = 24;
    int16_t bx = rightX - bw;

    d.fillRoundRect(bx, y, bw, bh, 5, bg);
    d.drawRoundRect(bx, y, bw, bh, 5, C_BLACK);

    // White font; add 1px black shadow on Yellow for e-Ink legibility
    if (bg == C_YELLOW) {
        gFonts.drawCenteredText(d, FONT_SM, bx + bw / 2 + 1, y + 3, label, C_BLACK);
    }
    gFonts.drawCenteredText(d, FONT_SM, bx + bw / 2, y + 2, label, C_WHITE);
}

static void drawBusCard(DisplayType& d, int16_t x, int16_t y,
                        const BusRouteInfo& b, const TunnelItem& tunnel) {
    const int16_t w = 378;
    const int16_t h = 108;
    bool isKmb = (strcmp(b.operatorName, "九巴") == 0);

    d.drawRoundRect(x, y, w, h, 8, C_BLACK);
    d.drawRoundRect(x + 1, y + 1, w - 2, h - 2, 7, C_BLACK);

    // Operator Route Shield
    uint16_t badgeBg = isKmb ? C_RED : C_YELLOW;
    uint16_t badgeFg = isKmb ? C_WHITE : C_BLACK;
    d.fillRoundRect(x + 8, y + 6, 70, 28, 5, badgeBg);
    d.drawRoundRect(x + 8, y + 6, 70, 28, 5, C_BLACK);
    gFonts.drawCenteredText(d, FONT_MD, x + 43, y + 8, b.route, badgeFg);

    // Right side: [將隧/將藍] badge to the left of [九巴/城巴]
    int16_t opW = gFonts.measureText(FONT_SM, b.operatorName);
    int16_t opRight = x + w - 10;
    gFonts.drawRightText(d, FONT_SM, opRight, y + 11, b.operatorName, isKmb ? C_RED : C_BLUE);
    int16_t tunnelRight = opRight - opW - 6;
    drawTunnelBadge(d, tunnelRight, y + 8, b.tunnelIdx, tunnel);

    // Destination (auto-scale to FONT_SM if long)
    char destHdr[40];
    snprintf(destHdr, sizeof(destHdr), "往 %s", b.destTc);
    int16_t maxDestW = (tunnelRight - 48 - 6) - (x + 84);
    if (gFonts.measureText(FONT_MD, destHdr) <= maxDestW) {
        gFonts.drawText(d, FONT_MD, x + 84, y + 8, destHdr, C_BLACK);
    } else {
        gFonts.drawText(d, FONT_SM, x + 84, y + 11, destHdr, C_BLACK);
    }

    // Bus Stop & Major Areas Passed
    char stopLine[64];
    snprintf(stopLine, sizeof(stopLine), "車站：%s", b.stopTc);
    gFonts.drawText(d, FONT_SM, x + 10, y + 37, stopLine, C_BLUE);

    if (b.viaTc[0]) {
        char viaLine[88];
        snprintf(viaLine, sizeof(viaLine), "途經：%s", b.viaTc);
        gFonts.drawText(d, FONT_SM, x + 10, y + 56, viaLine, C_BLACK);
    }

    // Next 2 Scheduled / Live Arrivals
    for (int i = 0; i < 2; i++) {
        int16_t px = x + 8 + i * 182;
        int16_t py = y + 76;
        int16_t pw = 178;
        int16_t ph = 26;

        if (i < b.count && b.etas[i].valid) {
            const BusEta& e = b.etas[i];
            // Walking time ~10 min: highlight < 10 min in Red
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

static void drawMtrLineStatusPills(DisplayType& d, int16_t cardX, int16_t py,
                                   int16_t ph, int hhmm, const TransitData& tr) {
    // 128 + 5 + 112 + 5 + 112 = 362px (cardX + 8 .. cardX + 370)
    static const int16_t WIDTHS[3] = { 128, 112, 112 };
    static const char* NAMES[3]    = { "將軍澳線", "觀塘線", "港島線" };
    int16_t cx = cardX + 8;
    int16_t textY = py + (ph - 18) / 2;

    for (int i = 0; i < 3; i++) {
        const MtrLineStatus& ml = tr.mtrLines[i];
        int16_t cw = WIDTHS[i];
        uint16_t bg = C_WHITE;
        uint16_t fg = C_BLACK;
        const char* tag = "正常";
        if (!ml.apiOk) {
            tag = "離線";
        } else if (ml.ended) {
            fg = C_BLUE;
            tag = (hhmm >= 400 && hhmm < 630) ? "未開出" : "已收車";
        } else if (ml.status != 1) {
            bg = C_RED; fg = C_WHITE; tag = "受阻";
        } else if (ml.delayed) {
            bg = C_YELLOW; fg = C_BLACK; tag = "延誤";
        } else {
            bg = C_GREEN; fg = C_WHITE; tag = "正常";
        }
        d.fillRoundRect(cx, py, cw, ph, 5, bg);
        d.drawRoundRect(cx, py, cw, ph, 5, C_BLACK);

        char chipTxt[28];
        snprintf(chipTxt, sizeof(chipTxt), "%s %s", NAMES[i], tag);
        gFonts.drawCenteredText(d, FONT_SM, cx + cw / 2, textY, chipTxt, fg);
        cx += cw + 5;
    }
}

static void drawMtrTrainWindow(DisplayType& d, int16_t x, int16_t y, int hhmm,
                               const TransitData& tr, bool isLastTrain) {
    struct TrainSlot { const char* dir; const char* hm; };
    static const TrainSlot FIRST_TRAINS[3] = {
        { "往 北角", "06:04" },
        { "往 寶琳", "06:17" },
        { "往 康城", "06:20" },
    };
    static const TrainSlot LAST_TRAINS[3] = {
        { "往 北角", "00:54" },
        { "往 寶琳", "01:23" },
        { "往 康城", "01:26" },
    };
    const TrainSlot* slots = isLastTrain ? LAST_TRAINS : FIRST_TRAINS;
    uint16_t timeCol = isLastTrain ? C_RED : C_BLUE;

    const int16_t boxW = 116;
    const int16_t boxH = 42;
    const int16_t gap = 7;
    const int16_t bx0 = x + 8;
    const int16_t by = y + 35;

    for (int i = 0; i < 3; i++) {
        int16_t bx = bx0 + i * (boxW + gap);
        d.drawRoundRect(bx, by, boxW, boxH, 5, C_BLACK);
        gFonts.drawCenteredText(d, FONT_SM, bx + boxW / 2, by + 1, slots[i].dir, C_BLACK);
        gFonts.drawCenteredText(d, FONT_MD, bx + boxW / 2, by + 17, slots[i].hm, timeCol);
    }

    drawMtrLineStatusPills(d, x, y + 81, 22, hhmm, tr);
}

static void drawMtrStatusCard(DisplayType& d, int16_t x, int16_t y,
                              const struct tm& nowTm, const TransitData& tr) {
    const int16_t w = 378;
    const int16_t h = 108;

    d.drawRoundRect(x, y, w, h, 8, C_BLACK);
    d.drawRoundRect(x + 1, y + 1, w - 2, h - 2, 7, C_BLACK);

    int hhmm = nowTm.tm_hour * 100 + nowTm.tm_min;
    bool isBeforeService = (hhmm >= 130 && hhmm < 620);
    bool isLateEvening   = (hhmm >= 2200 || hhmm < 130);

    // Header strip
    uint16_t hdrBg = tr.mtrAnyAlert ? C_RED : C_BLUE;
    d.fillRoundRect(x + 2, y + 2, w - 4, 30, 6, hdrBg);

    const char* title = tr.mtrAnyAlert ? "港鐵服務異常" : "港鐵服務狀態";
    gFonts.drawText(d, FONT_SM, x + 10, y + 7, title, C_WHITE);

    const char* subTag = "將軍澳及轉乘線";
    if (tr.mtrAnyAlert)       subTag = "請留意車務廣播";
    else if (isBeforeService) subTag = "將軍澳站・頭班車";
    else if (isLateEvening)   subTag = "將軍澳站・尾班車";
    gFonts.drawRightText(d, FONT_SM, x + w - 10, y + 7, subTag, C_YELLOW);

    // Priority 1: Service Interruption or Delay on TKL / KTL / ISL
    if (tr.mtrAnyAlert) {
        drawMtrLineStatusPills(d, x, y + 36, 26, hhmm, tr);

        const char* firstAlertMsg = nullptr;
        const char* firstAlertLine = nullptr;
        for (int i = 0; i < 3; i++) {
            const MtrLineStatus& ml = tr.mtrLines[i];
            if (ml.apiOk && !ml.normal) {
                firstAlertMsg = ml.alertMsg;
                firstAlertLine = ml.nameTc;
                break;
            }
        }

        char msgBuf[144];
        if (firstAlertMsg && firstAlertMsg[0]) {
            snprintf(msgBuf, sizeof(msgBuf), "%s：%s", firstAlertLine ? firstAlertLine : "港鐵", firstAlertMsg);
        } else {
            snprintf(msgBuf, sizeof(msgBuf), "%s出現延誤或服務受阻，請改乘其他交通",
                     firstAlertLine ? firstAlertLine : "相關路線");
        }
        gFonts.drawWrappedText(d, FONT_SM, x + 10, y + 66, w - 20, 2, 2, msgBuf, C_RED);
        return;
    }

    // Priority 2: First / Last Train Schedules outside main daytime hours
    if (isBeforeService || isLateEvening) {
        drawMtrTrainWindow(d, x, y, hhmm, tr, isLateEvening);
        return;
    }

    // Priority 3: Normal Daytime Service — 3 connected line boxes
    static const char* LINE_SUBS[3] = { "將軍澳站", "調景嶺・油塘", "北角・鰂魚涌" };
    const int16_t boxW = 116;
    const int16_t boxH = 66;
    const int16_t gap = 7;
    const int16_t bx0 = x + 8;
    const int16_t by = y + 36;

    for (int i = 0; i < 3; i++) {
        const MtrLineStatus& ml = tr.mtrLines[i];
        int16_t bx = bx0 + i * (boxW + gap);
        d.drawRoundRect(bx, by, boxW, boxH, 5, C_BLACK);

        gFonts.drawCenteredText(d, FONT_SM, bx + boxW / 2, by + 3, ml.nameTc, C_BLACK);

        uint16_t pBg = ml.apiOk ? (ml.ended ? C_WHITE : C_GREEN) : C_YELLOW;
        uint16_t pFg = ml.apiOk ? (ml.ended ? C_BLUE : C_WHITE) : C_BLACK;
        const char* pTxt = ml.apiOk ? (ml.ended ? "已收車" : "服務正常") : "未連線";
        d.fillRoundRect(bx + 8, by + 23, boxW - 16, 22, 4, pBg);
        d.drawRoundRect(bx + 8, by + 23, boxW - 16, 22, 4, C_BLACK);
        gFonts.drawCenteredText(d, FONT_SM, bx + boxW / 2, by + 25, pTxt, pFg);

        gFonts.drawCenteredText(d, FONT_SM, bx + boxW / 2, by + 47, LINE_SUBS[i], C_BLUE);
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
        (void)isAutoRush;
        drawTopHeader(d, nowTm, st);

        // 3 Rows x 2 Columns Grid (y=56..392)
        // Left Column: Top 290E (將藍), Middle 296D (將隧), Bottom 793 (將隧)
        drawBusCard(d, 16, 56,  tr.buses[0], tf.tunnels[tr.buses[0].tunnelIdx]);
        drawBusCard(d, 16, 170, tr.buses[1], tf.tunnels[tr.buses[1].tunnelIdx]);
        drawBusCard(d, 16, 284, tr.buses[2], tf.tunnels[tr.buses[2].tunnelIdx]);

        // Right Column: Top MTR Service Status, Middle 796P (將隧), Bottom 795X (將隧)
        drawMtrStatusCard(d, 406, 56, nowTm, tr);
        drawBusCard(d, 406, 170, tr.buses[3], tf.tunnels[tr.buses[3].tunnelIdx]);
        drawBusCard(d, 406, 284, tr.buses[4], tf.tunnels[tr.buses[4].tunnelIdx]);

        // Mini Weather & Indoor Strip (y=400..428)
        drawMiniWeatherStrip(d, w, st, "將軍澳巴士及港鐵實時資訊");

        drawTabBar(d, 0);
    } while (d.nextPage());
}
