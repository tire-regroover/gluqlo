#!/usr/bin/env python3
"""Verify LSpaceCine5x7.ttf rasterizes pixel-identical to the bitmap tables.

Rasterizes every glyph with FreeType at native pixel size (no hinting,
mono target) and compares against the .inc row bytes. This is the proof that
rendering the scenes from the TTF can be pixel-exact.

Usage: .venv/bin/python dev/font/tools/verify_ttf_pixels.py
"""
import re
import sys
from pathlib import Path

import freetype

FONT_DIR = Path(__file__).resolve().parent.parent
REPO = FONT_DIR.parent.parent
TTF = REPO / "assets" / "LSpaceCine5x7.ttf"


def parse_glyphs(path):
    text = path.read_text(encoding="utf-8")
    pat = re.compile(r"\{([^}]*)\},\s*//\s*(.+)")
    for m in pat.finditer(text):
        rows = [int(v, 16) for v in re.findall(r"0x([0-9A-Fa-f]{2})", m.group(1))]
        if len(rows) == 7:
            yield m.group(2).strip(), rows


def main():
    face = freetype.Face(str(TTF))
    # 100 font units per bitmap pixel; 72 dpi -> 1 px = 100 units at size 7.
    face.set_char_size(7 * 64, 0, 72, 72)

    named = {"space": 0x20, "backslash": 0x5C}
    checks = []
    for i, (comment, rows) in enumerate(parse_glyphs(FONT_DIR / "src" / "cine_font_5x7.inc")):
        cp = 32 + i
        if comment in named:
            cp = named[comment]
        if cp > 126:
            break
        # The g's descender tail is baked into the TTF outline (row 7, 0x0E);
        # the bitmap table keeps 7 rows and the C renderer draws the tail.
        checks.append((cp, rows + [0x0E] if cp == ord('g') else rows))
    for comment, rows in parse_glyphs(FONT_DIR / "src" / "cine_font_acc.inc"):
        ch = comment.split()[0]
        if len(ch) == 1:
            checks.append((ord(ch), rows))

    bad = 0
    for cp, rows in checks:
        face.load_char(chr(cp), freetype.FT_LOAD_RENDER | freetype.FT_LOAD_TARGET_MONO
                       | freetype.FT_LOAD_NO_HINTING)
        slot = face.glyph
        bmp = slot.bitmap
        # Reconstruct the cell: bitmap top sits at rows (7 - bitmap_top),
        # and the ink starts at column bitmap_left (FreeType trims blank cols).
        # The g has 8 rows (descender below the baseline); everything else 7.
        nrows = len(rows)
        got = [0] * nrows
        y0 = 7 - slot.bitmap_top
        x0 = slot.bitmap_left
        for r in range(bmp.rows):
            byte = 0
            for c in range(bmp.width):
                # MONO buffer: 1 bit per pixel, MSB first, rows padded to bytes.
                pitch = bmp.pitch
                if bmp.buffer[r * pitch + (c >> 3)] & (0x80 >> (c & 7)):
                    if 0 <= x0 + c < 5:
                        byte |= 0x10 >> (x0 + c)
            if 0 <= y0 + r < nrows:
                got[y0 + r] = byte
        if got != rows:
            bad += 1
            print(f"MISMATCH U+{cp:04X} {chr(cp)!r}")
            print(f"  table: {[hex(v) for v in rows]}")
            print(f"  ttf:   {[hex(v) for v in got]}")
    print(f"{len(checks)} glyphs checked, {bad} mismatches")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())