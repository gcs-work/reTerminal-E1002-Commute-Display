#include "font_renderer.h"
#include <LittleFS.h>
#include <esp_heap_caps.h>

FontRenderer gFonts;

bool FontRenderer::begin(const char* path) {
    if (_ready) return true;
    if (!LittleFS.begin(false)) {
        Serial.println(F("[font] LittleFS mount failed"));
        return false;
    }
    _file = LittleFS.open(path, "r");
    if (!_file) {
        Serial.printf("[font] Failed to open %s\n", path);
        return false;
    }

    char magic[4] = {};
    if (_file.read((uint8_t*)magic, 4) != 4 || memcmp(magic, "FNT1", 4) != 0) {
        Serial.println(F("[font] Invalid font header"));
        _file.close();
        return false;
    }

    uint32_t numFonts = 0;
    uint64_t reserved = 0;
    _file.read((uint8_t*)&numFonts, 4);
    _file.read((uint8_t*)&reserved, 8);
    if (numFonts == 0 || numFonts > MAX_FONTS) {
        Serial.printf("[font] Bad font count: %lu\n", (unsigned long)numFonts);
        _file.close();
        return false;
    }
    _numFonts = numFonts;

    for (uint32_t i = 0; i < _numFonts; i++) {
        if (_file.read((uint8_t*)&_dirs[i], sizeof(FontDirEntry)) != sizeof(FontDirEntry)) {
            _file.close();
            return false;
        }
        if (_dirs[i].stride > MAX_GLYPH_BYTES) {
            Serial.printf("[font] Stride too large: %u\n", _dirs[i].stride);
            _file.close();
            return false;
        }
    }

    for (uint32_t i = 0; i < _numFonts; i++) {
        uint16_t cnt = _dirs[i].extraCount;
        _extraTables[i] = (uint32_t*)malloc(cnt * sizeof(uint32_t));
        if (!_extraTables[i]) {
            _file.close();
            return false;
        }
        _file.seek(_dirs[i].extraOff);
        _file.read((uint8_t*)_extraTables[i], cnt * sizeof(uint32_t));
    }

    _cache = (CacheEntry*)ps_calloc(CACHE_SLOTS, sizeof(CacheEntry));
    if (!_cache) {
        Serial.println(F("[font] PSRAM cache alloc failed, falling back to DRAM small cache"));
        _cache = (CacheEntry*)calloc(128, sizeof(CacheEntry));
    }

    _ready = (_cache != nullptr);
    Serial.printf("[font] Loaded %lu fonts from %s\n", (unsigned long)_numFonts, path);
    return _ready;
}

void FontRenderer::end() {
    if (_file) _file.close();
    for (uint8_t i = 0; i < MAX_FONTS; i++) {
        if (_extraTables[i]) {
            free(_extraTables[i]);
            _extraTables[i] = nullptr;
        }
    }
    if (_cache) {
        free(_cache);
        _cache = nullptr;
    }
    _ready = false;
}

int16_t FontRenderer::lineHeight(uint8_t fontId) const {
    if (fontId >= _numFonts) return 24;
    return (int16_t)_dirs[fontId].cellH;
}

uint32_t FontRenderer::nextUtf8(const char*& p) {
    uint8_t c = (uint8_t)*p;
    if (c == 0) return 0;
    p++;
    if (c < 0x80) return c;
    if ((c & 0xE0) == 0xC0) {
        uint8_t c2 = (uint8_t)*p;
        if ((c2 & 0xC0) != 0x80) return '?';
        p++;
        return ((c & 0x1F) << 6) | (c2 & 0x3F);
    }
    if ((c & 0xF0) == 0xE0) {
        uint8_t c2 = (uint8_t)p[0];
        uint8_t c3 = (uint8_t)p[1];
        if ((c2 & 0xC0) != 0x80 || (c3 & 0xC0) != 0x80) return '?';
        p += 2;
        return ((c & 0x0F) << 12) | ((c2 & 0x3F) << 6) | (c3 & 0x3F);
    }
    if ((c & 0xF8) == 0xF0) {
        uint8_t c2 = (uint8_t)p[0];
        uint8_t c3 = (uint8_t)p[1];
        uint8_t c4 = (uint8_t)p[2];
        if ((c2 & 0xC0) != 0x80 || (c3 & 0xC0) != 0x80 || (c4 & 0xC0) != 0x80) return '?';
        p += 3;
        return ((c & 0x07) << 18) | ((c2 & 0x3F) << 12) | ((c3 & 0x3F) << 6) | (c4 & 0x3F);
    }
    return '?';
}

int32_t FontRenderer::findExtraIndex(uint8_t fontId, uint32_t cp) const {
    const uint32_t* tbl = _extraTables[fontId];
    int32_t lo = 0;
    int32_t hi = (int32_t)_dirs[fontId].extraCount - 1;
    while (lo <= hi) {
        int32_t mid = (lo + hi) >> 1;
        uint32_t v = tbl[mid];
        if (v == cp) return mid;
        if (v < cp) lo = mid + 1;
        else hi = mid - 1;
    }
    return -1;
}

const uint8_t* FontRenderer::getGlyph(uint8_t fontId, uint32_t cp) {
    if (!_ready || fontId >= _numFonts) return nullptr;

    uint32_t key = ((uint32_t)fontId << 24) | (cp & 0x00FFFFFFu);
    uint32_t slot = (((uint32_t)fontId * 2654435761u) ^ cp) & (CACHE_SLOTS - 1);
    CacheEntry& ent = _cache[slot];
    if (ent.valid && ent.key == key) {
        return ent.data;
    }

    const FontDirEntry& d = _dirs[fontId];
    int32_t idx = -1;
    if (d.cjkStart != 0 && cp >= d.cjkStart && cp <= d.cjkEnd) {
        idx = (int32_t)d.extraCount + (int32_t)(cp - d.cjkStart);
    } else {
        idx = findExtraIndex(fontId, cp);
        if (idx < 0) {
            // Map common fullwidth / alt punctuation to ASCII equivalents
            if (cp == 0x2018 || cp == 0x2019) idx = findExtraIndex(fontId, '\'');
            else if (cp == 0x201C || cp == 0x201D) idx = findExtraIndex(fontId, '"');
            else if (cp == 0x3000) idx = findExtraIndex(fontId, ' ');
            else idx = findExtraIndex(fontId, ' ');
        }
    }
    if (idx < 0) return nullptr;

    uint32_t off = d.glyphsOff + (uint32_t)idx * d.stride;
    _file.seek(off);
    if (_file.read(ent.data, d.stride) != d.stride) {
        return nullptr;
    }
    ent.key = key;
    ent.valid = 1;
    return ent.data;
}

int16_t FontRenderer::measureText(uint8_t fontId, const char* utf8) const {
    if (!_ready || !utf8 || fontId >= _numFonts) return 0;
    FontRenderer* self = const_cast<FontRenderer*>(this);
    const char* p = utf8;
    int16_t total = 0;
    while (*p) {
        uint32_t cp = nextUtf8(p);
        if (!cp) break;
        const uint8_t* g = self->getGlyph(fontId, cp);
        if (g) total += g[0];
    }
    return total;
}

int16_t FontRenderer::drawText(DisplayType& d, uint8_t fontId, int16_t x, int16_t y,
                               const char* utf8, uint16_t color) {
    if (!_ready || !utf8 || fontId >= _numFonts) return 0;
    const FontDirEntry& dir = _dirs[fontId];
    const char* p = utf8;
    int16_t curX = x;

    while (*p) {
        uint32_t cp = nextUtf8(p);
        if (!cp) break;
        const uint8_t* g = getGlyph(fontId, cp);
        if (!g) continue;

        uint8_t adv = g[0];
        int8_t xOff = (int8_t)g[1];
        const uint8_t* bmp = g + 2;

        int16_t gx = curX + xOff;
        // Skip pixel loop if completely outside horizontal screen bounds
        if (gx + (int16_t)dir.cellW > 0 && gx < d.width()) {
            for (uint16_t row = 0; row < dir.cellH; row++) {
                int16_t py = y + row;
                if (py < 0 || py >= d.height()) continue;
                const uint8_t* rowPtr = bmp + row * dir.rowBytes;
                for (uint16_t bx = 0; bx < dir.rowBytes; bx++) {
                    uint8_t b = rowPtr[bx];
                    if (b == 0) continue;
                    for (uint8_t bit = 0; bit < 8; bit++) {
                        if (b & (0x80 >> bit)) {
                            int16_t px = gx + (bx * 8 + bit);
                            if (px >= 0 && px < d.width()) {
                                d.drawPixel(px, py, color);
                            }
                        }
                    }
                }
            }
        }
        curX += adv;
    }
    return curX - x;
}

void FontRenderer::drawCenteredText(DisplayType& d, uint8_t fontId, int16_t centerX, int16_t y,
                                    const char* utf8, uint16_t color) {
    int16_t w = measureText(fontId, utf8);
    drawText(d, fontId, centerX - w / 2, y, utf8, color);
}

void FontRenderer::drawRightText(DisplayType& d, uint8_t fontId, int16_t rightX, int16_t y,
                                 const char* utf8, uint16_t color) {
    int16_t w = measureText(fontId, utf8);
    drawText(d, fontId, rightX - w, y, utf8, color);
}

int16_t FontRenderer::drawWrappedText(DisplayType& d, uint8_t fontId, int16_t x, int16_t y,
                                      int16_t maxWidth, int16_t lineGap, uint8_t maxLines,
                                      const char* utf8, uint16_t color) {
    if (!_ready || !utf8 || fontId >= _numFonts || maxLines == 0) return y;
    const char* p = utf8;
    int16_t curY = y;
    int16_t curX = x;
    uint8_t line = 0;
    int16_t lh = lineHeight(fontId) + lineGap;

    while (*p && line < maxLines) {
        const char* prev = p;
        uint32_t cp = nextUtf8(p);
        if (!cp) break;
        if (cp == '\n') {
            curX = x;
            curY += lh;
            line++;
            continue;
        }
        const uint8_t* g = getGlyph(fontId, cp);
        uint8_t adv = g ? g[0] : 8;
        if (curX - x + adv > maxWidth && curX > x) {
            curX = x;
            curY += lh;
            line++;
            if (line >= maxLines) break;
            if (cp == ' ') continue;
        }
        // Draw single UTF-8 char
        char chBuf[5] = {};
        size_t len = (size_t)(p - prev);
        if (len > 4) len = 4;
        memcpy(chBuf, prev, len);
        drawText(d, fontId, curX, curY, chBuf, color);
        curX += adv;
    }
    return curY + lh;
}
