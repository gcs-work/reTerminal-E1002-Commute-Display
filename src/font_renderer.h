#pragma once

#include <Arduino.h>
#include <FS.h>
#include "display_driver.h"

enum FontSizeId : uint8_t {
    FONT_SM  = 0,  // 18px (cell 20x22)
    FONT_MD  = 1,  // 24px (cell 26x28)
    FONT_LG  = 2,  // 32px (cell 34x36)
    FONT_BIG = 3   // 68px digits & °C%分 (cell 52x72)
};

class FontRenderer {
public:
    bool begin(const char* path = "/fonts.bin");
    void end();

    int16_t lineHeight(uint8_t fontId) const;
    int16_t measureText(uint8_t fontId, const char* utf8) const;

    // Draw UTF-8 string with top-left at (x, y). Returns advance width in px.
    int16_t drawText(DisplayType& d, uint8_t fontId, int16_t x, int16_t y,
                     const char* utf8, uint16_t color);

    void drawCenteredText(DisplayType& d, uint8_t fontId, int16_t centerX, int16_t y,
                          const char* utf8, uint16_t color);

    void drawRightText(DisplayType& d, uint8_t fontId, int16_t rightX, int16_t y,
                       const char* utf8, uint16_t color);

    // Draws UTF-8 text wrapped within maxWidth and maxLines. Returns next Y position.
    int16_t drawWrappedText(DisplayType& d, uint8_t fontId, int16_t x, int16_t y,
                            int16_t maxWidth, int16_t lineGap, uint8_t maxLines,
                            const char* utf8, uint16_t color);

private:
#pragma pack(push, 1)
    struct FontDirEntry {
        uint16_t fontId;
        uint16_t cellW;
        uint16_t cellH;
        uint16_t rowBytes;
        uint16_t stride;
        uint16_t extraCount;
        uint32_t cjkStart;
        uint32_t cjkEnd;
        uint32_t extraOff;
        uint32_t glyphsOff;
        uint32_t reserved;
    };
#pragma pack(pop)

    static constexpr uint8_t MAX_FONTS = 4;
    static constexpr uint16_t CACHE_SLOTS = 1024;
    static constexpr uint16_t MAX_GLYPH_BYTES = 512;

    struct CacheEntry {
        uint32_t key;  // (fontId << 24) | codepoint
        uint8_t  valid;
        uint8_t  data[MAX_GLYPH_BYTES];
    };

    File _file;
    bool _ready = false;
    uint32_t _numFonts = 0;
    FontDirEntry _dirs[MAX_FONTS]{};
    uint32_t* _extraTables[MAX_FONTS]{};
    CacheEntry* _cache = nullptr;

    static uint32_t nextUtf8(const char*& p);
    const uint8_t* getGlyph(uint8_t fontId, uint32_t cp);
    int32_t findExtraIndex(uint8_t fontId, uint32_t cp) const;
};

extern FontRenderer gFonts;
