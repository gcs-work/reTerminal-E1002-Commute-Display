#!/usr/bin/env python3
"""
Build crisp 1-bit bitmap font pack (data/fonts.bin) for ESP32-S3 e-Paper (GxEPD2).

Format of data/fonts.bin:
  Header (16 bytes):
    magic[4]   = b"FNT1"
    numFonts   = uint32_t (4)
    reserved   = uint64_t (0)

  FontDirectoryEntry (32 bytes each, numFonts entries):
    fontId     = uint16_t
    cellW      = uint16_t (max bitmap width in pixels)
    cellH      = uint16_t (bitmap height in pixels)
    rowBytes   = uint16_t (ceil(cellW / 8))
    stride     = uint16_t (2 + rowBytes * cellH: [advanceX:u8][xOffset:i8][bitmap...])
    extraCount = uint16_t (number of non-CJK codepoints in extraTable)
    cjkStart   = uint32_t (0x4E00, or 0 if no CJK block)
    cjkEnd     = uint32_t (0x9FFF, or 0 if no CJK block)
    extraOff   = uint32_t (file offset of extraTable: extraCount * uint32_t codepoints, sorted)
    glyphsOff  = uint32_t (file offset of glyph records: extraCount followed by CJK block)
    reserved   = uint32_t (0)
"""

import os
import struct
import sys
import urllib.request
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

SCRIPT_DIR = Path(__file__).resolve().parent
PROJECT_DIR = SCRIPT_DIR.parent
DATA_DIR = PROJECT_DIR / "data"
FONTS_CACHE_DIR = SCRIPT_DIR / "fonts"

FONT_MEDIUM = FONTS_CACHE_DIR / "NotoSansTC-Medium.otf"
FONT_BOLD = FONTS_CACHE_DIR / "NotoSansTC-Bold.otf"
FALLBACK_FONT = Path("/System/Library/Fonts/STHeiti Medium.ttc")

NOTO_URLS = {
    FONT_MEDIUM: "https://github.com/notofonts/noto-cjk/raw/main/Sans/SubsetOTF/TC/NotoSansTC-Medium.otf",
    FONT_BOLD: "https://github.com/notofonts/noto-cjk/raw/main/Sans/SubsetOTF/TC/NotoSansTC-Bold.otf",
}

# Extra codepoints (ASCII + symbols + CJK punctuation)
EXTRA_CODEPOINTS = sorted(set(
    list(range(0x0020, 0x007F)) + [
        0x00B0,  # °
        0x00B7,  # ·
        0x2013,  # –
        0x2014,  # —
        0x2026,  # …
        0x2103,  # ℃
        0x2191,  # ↑
        0x2192,  # →
        0x2193,  # ↓
        0x2197,  # ↗
        0x2198,  # ↘
        0x3001,  # 、
        0x3002,  # 。
        0x300C,  # 「
        0x300D,  # 」
        0x300E,  # 『
        0x300F,  # 』
        0x3010,  # 【
        0x3011,  # 】
        0xFF01,  # ！
        0xFF05,  # ％
        0xFF08,  # （
        0xFF09,  # ）
        0xFF0C,  # ，
        0xFF0D,  # －
        0xFF0E,  # ．
        0xFF1A,  # ：
        0xFF1B,  # ；
        0xFF1F,  # ？
        0xFF5E,  # ～
        0x30FB,  # ・
    ]
))

BIG_GLYPH_CODEPOINTS = sorted(set(
    [ord(c) for c in " 0123456789.:+-/%°CFmin"] + [0x2013, 0x2014, 0x2103, 0x5206, 0x9418, 0x5EA6]
))  # includes 分, 鐘, 度


def load_font(path: Path, size: int) -> ImageFont.FreeTypeFont:
    if not path.exists() and path in NOTO_URLS:
        try:
            FONTS_CACHE_DIR.mkdir(parents=True, exist_ok=True)
            print(f"Downloading {path.name}...")
            urllib.request.urlretrieve(NOTO_URLS[path], path)
        except Exception as exc:
            print(f"Warning: failed to download {path.name} ({exc}); trying fallback font.")
    if path.exists():
        return ImageFont.truetype(str(path), size=size)
    if FALLBACK_FONT.exists():
        return ImageFont.truetype(str(FALLBACK_FONT), size=size, index=0)
    raise FileNotFoundError(f"Neither {path} nor fallback font {FALLBACK_FONT} was found.")


def render_glyph(font: ImageFont.FreeTypeFont, cp: int, cell_w: int, cell_h: int,
                 baseline_y: int, threshold: int = 120) -> bytes:
    ch = chr(cp)
    row_bytes = (cell_w + 7) // 8
    img = Image.new("L", (cell_w, cell_h), 0)
    draw = ImageDraw.Draw(img)

    # Measure advance & bounding box using anchor 'ls' (left-baseline)
    try:
        adv = int(round(font.getlength(ch)))
    except Exception:
        adv = cell_w // 2

    if cp == 0x0020:
        adv = max(4, min(cell_w // 3, adv if adv > 0 else cell_w // 3))
        return struct.pack("<Bb", adv, 0) + bytes(row_bytes * cell_h)

    bbox = font.getbbox(ch, anchor="ls")
    x_offset = 0
    draw_x = 0
    if bbox is not None:
        left, top, right, bottom = bbox
        if left < 0:
            draw_x = -left
            x_offset = 0
        # Clamp if wider than cell_w
        if right + draw_x > cell_w:
            draw_x = max(0, cell_w - (right - left))

    draw.text((draw_x, baseline_y), ch, fill=255, font=font, anchor="ls")

    adv = max(1, min(255, adv))
    x_offset = max(-128, min(127, x_offset))

    pixels = img.load()
    buf = bytearray(2 + row_bytes * cell_h)
    buf[0] = adv
    buf[1] = x_offset & 0xFF
    idx = 2
    for y in range(cell_h):
        for bx in range(row_bytes):
            byte_val = 0
            for bit in range(8):
                x = bx * 8 + bit
                if x < cell_w and pixels[x, y] >= threshold:
                    byte_val |= (0x80 >> bit)
            buf[idx] = byte_val
            idx += 1
    return bytes(buf)


def main():
    DATA_DIR.mkdir(parents=True, exist_ok=True)
    out_path = DATA_DIR / "fonts.bin"

    font_specs = [
        # (fontId, path, pxSize, cellW, cellH, baselineY, threshold, include_cjk, codepoints)
        (0, FONT_MEDIUM, 18, 20, 22, 17, 118, True,  EXTRA_CODEPOINTS),
        (1, FONT_BOLD,   24, 26, 28, 22, 118, True,  EXTRA_CODEPOINTS),
        (2, FONT_BOLD,   32, 34, 36, 29, 118, True,  EXTRA_CODEPOINTS),
        (3, FONT_BOLD,   68, 52, 72, 58, 120, False, BIG_GLYPH_CODEPOINTS),
    ]

    num_fonts = len(font_specs)
    header_size = 16
    dir_entry_size = 32
    cur_off = header_size + num_fonts * dir_entry_size

    dir_entries = []
    font_blobs = []

    for (fid, fpath, px, cw, ch, base_y, thresh, has_cjk, cps) in font_specs:
        pil_font = load_font(fpath, px)
        row_bytes = (cw + 7) // 8
        stride = 2 + row_bytes * ch
        extra_count = len(cps)
        cjk_start = 0x4E00 if has_cjk else 0
        cjk_end = 0x9FFF if has_cjk else 0

        extra_off = cur_off
        extra_bytes = struct.pack(f"<{extra_count}I", *cps)
        cur_off += len(extra_bytes)

        glyphs_off = cur_off
        print(f"Rendering font {fid}: {px}px ({cw}x{ch}, stride={stride}B), extra={extra_count}, cjk={has_cjk}...")
        chunks = [extra_bytes]
        for cp in cps:
            chunks.append(render_glyph(pil_font, cp, cw, ch, base_y, thresh))

        if has_cjk:
            for cp in range(cjk_start, cjk_end + 1):
                chunks.append(render_glyph(pil_font, cp, cw, ch, base_y, thresh))

        blob = b"".join(chunks)
        cur_off += len(blob) - len(extra_bytes)
        font_blobs.append(blob)

        dir_entries.append(struct.pack(
            "<HHHHHHIIIII",
            fid, cw, ch, row_bytes, stride, extra_count,
            cjk_start, cjk_end, extra_off, glyphs_off, 0
        ))

    with open(out_path, "wb") as f:
        f.write(struct.pack("<4sIQ", b"FNT1", num_fonts, 0))
        for ent in dir_entries:
            f.write(ent)
        for blob in font_blobs:
            f.write(blob)

    size_mb = out_path.stat().st_size / (1024 * 1024)
    print(f"Wrote {out_path} ({size_mb:.2f} MB)")


if __name__ == "__main__":
    main()
