#!/usr/bin/env python3
"""Build LSpaceCine5x7.ttf from the cinematic bitmap face.

Reads dev/tools/cine_font_5x7.inc (ASCII 32-126) and cine_font_acc.inc (French
accents) and emits a TrueType font where every lit bitmap pixel is one square
contour. At sizes that are multiples of the pixel grid the TTF renders exactly
like the in-scene bitmap; at other sizes it scales as a normal font.

The face is the L-Space cinematic UI font, hand-placed for Gluqlo L-Space.
Credit lives in the font's name table.

Usage: python3 dev/tools/gen_cine_ttf.py [output.ttf]
"""
import re
import sys
from pathlib import Path

from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen

ROOT = Path(__file__).resolve().parent
PIXEL = 100          # font units per bitmap pixel
CELL_W, CELL_H = 5, 7
ASCENT = CELL_H * PIXEL      # top of the cell
DESCENT = 0                  # baseline at the bottom row of the cell
ADVANCE = (CELL_W + 1) * PIXEL  # 5 px cell + 1 px gap, like cine_adv's nominal grid

FAMILY = "L-Space Cine 5x7"
STYLE = "Regular"
PSNAME = "LSpaceCine5x7-Regular"
VERSION = "1.000"
CREDIT = (
    "L-Space Cine 5x7 — the cinematic UI face of Gluqlo L-Space. "
    "Hand-placed 5x7 bitmap design by the L-Space project "
    "(https://github.com/tire-regroover/gluqlo, branch l-space). "
    "Generated pixel-exact from the in-game bitmap tables."
)


def parse_glyphs(path, pattern):
    """Yield (comment, [7 row bytes]) for each glyph line in an .inc file."""
    text = path.read_text(encoding="utf-8")
    for m in pattern.finditer(text):
        rows = [int(v, 16) for v in re.findall(r"0x([0-9A-Fa-f]{2})", m.group(1))]
        if len(rows) == 7:
            yield m.group(2).strip(), rows


def pixel_glyph(rows):
    """One square contour per lit pixel; y flipped so row 0 is the top."""
    pen = TTGlyphPen(None)
    for r, bits in enumerate(rows):
        for c in range(CELL_W):
            if bits & (0x10 >> c):
                x0, x1 = c * PIXEL, (c + 1) * PIXEL
                y1 = (CELL_H - r) * PIXEL
                y0 = y1 - PIXEL
                pen.moveTo((x0, y0))
                pen.lineTo((x0, y1))
                pen.lineTo((x1, y1))
                pen.lineTo((x1, y0))
                pen.closePath()
    return pen.glyph()


def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT.parent.parent / "assets" / "LSpaceCine5x7.ttf"

    ascii_pat = re.compile(r"\{([^}]*)\},\s*//\s*(.+)")
    glyphs = {}   # name -> rows
    cmap = {}     # codepoint -> name

    # ASCII block: comments name the character ("space", "!", "A", "backslash"...).
    named = {"space": 0x20, "backslash": 0x5C}
    for i, (comment, rows) in enumerate(parse_glyphs(ROOT / "cine_font_5x7.inc", ascii_pat)):
        cp = 32 + i
        if comment in named:
            cp = named[comment]
        if cp > 126:
            break
        name = f"uni{cp:04X}"
        glyphs[name] = rows
        cmap[cp] = name

    # Accent block: comments start with the accented character itself.
    for comment, rows in parse_glyphs(ROOT / "cine_font_acc.inc", ascii_pat):
        ch = comment.split()[0]
        if len(ch) != 1:
            continue
        cp = ord(ch)
        name = f"uni{cp:04X}"
        glyphs[name] = rows
        cmap[cp] = name

    glyphs[".notdef"] = glyphs.get("uni003F")  # '?'
    order = [".notdef"] + sorted(g for g in glyphs if g != ".notdef")

    fb = FontBuilder(ASCENT + DESCENT, isTTF=True)
    fb.setupGlyphOrder(order)
    fb.setupCharacterMap(cmap)
    fb.setupGlyf({name: pixel_glyph(rows) for name, rows in glyphs.items()})
    fb.setupHorizontalMetrics({name: (ADVANCE, 0) for name in order})
    fb.setupHorizontalHeader(ascent=ASCENT, descent=DESCENT)
    fb.setupNameTable({
        "familyName": FAMILY,
        "styleName": STYLE,
        "uniqueFontIdentifier": f"{PSNAME};{VERSION}",
        "fullName": f"{FAMILY} {STYLE}",
        "psName": PSNAME,
        "version": f"Version {VERSION}",
        "description": CREDIT,
        "copyright": "Copyright (c) 2026 the Gluqlo L-Space project. MIT License.",
        "licenseDescription": "MIT License",
    })
    fb.setupOS2(sTypoAscender=ASCENT, sTypoDescender=DESCENT, usWinAscent=ASCENT, usWinDescent=PIXEL)
    fb.setupPost()
    out.parent.mkdir(parents=True, exist_ok=True)
    fb.save(out)
    print(f"{out}: {len(cmap)} characters")


if __name__ == "__main__":
    main()
