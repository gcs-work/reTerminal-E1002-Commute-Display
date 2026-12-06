#pragma once

#include <GxEPD2_7C.h>
#include "board_pins.h"

// 32 KB buffer -> 80px per page -> 6 passes for 800x480
#define MAX_DISPLAY_BUFFER_SIZE 32000u
#define MAX_HEIGHT(EPD) \
    (EPD::HEIGHT <= (MAX_DISPLAY_BUFFER_SIZE) / (EPD::WIDTH / 2) \
         ? EPD::HEIGHT \
         : (MAX_DISPLAY_BUFFER_SIZE) / (EPD::WIDTH / 2))

// Spectra 6 full refresh takes ~25-30s; raise timeout from default 20s to 60s.
class E1002Panel : public GxEPD2_730c_GDEP073E01 {
public:
    E1002Panel(int16_t cs, int16_t dc, int16_t rst, int16_t busy)
        : GxEPD2_730c_GDEP073E01(cs, dc, rst, busy) {
        _busy_timeout = 60000000UL;
    }
};

typedef GxEPD2_7C<E1002Panel, MAX_HEIGHT(GxEPD2_730c_GDEP073E01)> DisplayType;

// Native Spectra 6 ink colors (no orange on GDEP073E01)
#define C_BLACK   GxEPD_BLACK
#define C_WHITE   GxEPD_WHITE
#define C_GREEN   GxEPD_GREEN
#define C_BLUE    GxEPD_BLUE
#define C_RED     GxEPD_RED
#define C_YELLOW  GxEPD_YELLOW
