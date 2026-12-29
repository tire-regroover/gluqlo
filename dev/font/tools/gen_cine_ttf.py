#!/usr/bin/env python3
"""Build LSpaceCine5x7.ttf from the cinematic bitmap face.

Reads dev/font/src/cine_font_5x7.inc (ASCII 32-126) and cine_font_acc.inc (French
accents) and emits a TrueType font where every lit bitmap pixel is one square
contour. At sizes that are multiples of the pixel grid the TTF renders exactly
like the in-scene bitmap; at other sizes it scales as a normal font.

The face is the L-Space cinematic UI font, hand-placed for Gluqlo L-Space.
Credit lives in the font's name table.

Usage: python3 dev/font/tools/gen_cine_ttf.py [output.ttf]
"""
import re
import sys
from pathlib import Path

from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen

ROOT = Path(__file__).resolve().parent          # dev/font/tools
FONT_DIR = ROOT.parent                          # dev/font
REPO = FONT_DIR.parent.parent                   # repo root
PIXEL = 100          # font units per bitmap pixel
CELL_W, CELL_H = 5, 7
ASCENT = CELL_H * PIXEL      # top of the cell
DESCENT = PIXEL              # one descender row below the baseline (the g's tail)
ADVANCE = (CELL_W + 1) * PIXEL  # 5 px cell + 1 px gap, like cine_adv's nominal grid

# The lowercase g's descender tail, drawn in the C renderer as a separate hook
# one row below the cell (cols 1-3, pattern 0x0E). In a standalone font the
# tail belongs IN the glyph, below the baseline, like any proper descender —
# so the generator bakes it into the g outline instead of leaving it to code.
G_TAIL_ROW = 0x0E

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


def pixel_glyph(rows, tail=0):
    """One square contour per lit pixel; y flipped so row 0 is the top.
    `tail` is an optional extra row drawn one cell-row below the baseline
    (row CELL_H), used for the g's descender so it lives in the outline."""
    pen = TTGlyphPen(None)
    all_rows = list(rows) + ([tail] if tail else [])
    for r, bits in enumerate(all_rows):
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


def left_bearing(rows):
    """Leftmost inked column of a glyph, in font units. The hmtx LSB must
    match the contour's xMin, or rasterizers (FreeType) slide the ink to
    column 0 and narrow glyphs like '!' or 'i' render in the wrong place."""
    any_bits = 0
    for bits in rows:
        any_bits |= bits
    for c in range(CELL_W):
        if any_bits & (0x10 >> c):
            return c * PIXEL
    return 0


def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else REPO / "assets" / "LSpaceCine5x7.ttf"

    ascii_pat = re.compile(r"\{([^}]*)\},\s*//\s*(.+)")
    glyphs = {}   # name -> rows
    cmap = {}     # codepoint -> name

    # ASCII block: comments name the character ("space", "!", "A", "backslash"...).
    named = {"space": 0x20, "backslash": 0x5C}
    for i, (comment, rows) in enumerate(parse_glyphs(FONT_DIR / "src" / "cine_font_5x7.inc", ascii_pat)):
        cp = 32 + i
        if comment in named:
            cp = named[comment]
        if cp > 126:
            break
        name = f"uni{cp:04X}"
        glyphs[name] = rows
        cmap[cp] = name

    # Accent block: comments start with the accented character itself.
    for comment, rows in parse_glyphs(FONT_DIR / "src" / "cine_font_acc.inc", ascii_pat):
        ch = comment.split()[0]
        if len(ch) != 1:
            continue
        cp = ord(ch)
        name = f"uni{cp:04X}"
        glyphs[name] = rows
        cmap[cp] = name

    glyphs[".notdef"] = glyphs.get("uni003F")  # '?'
    order = [".notdef"] + sorted(g for g in glyphs if g != ".notdef")

    # unitsPerEm stays 700 (the 7-row cell): the descender row lives BELOW the
    # baseline, outside the em, so adding it must not rescale the pixel grid.
    fb = FontBuilder(ASCENT, isTTF=True)
    fb.setupGlyphOrder(order)
    fb.setupCharacterMap(cmap)
    # The g carries its descender tail in the outline (one row below the
    # baseline); every other glyph is the plain 7-row cell.
    fb.setupGlyf({
        name: pixel_glyph(rows, tail=G_TAIL_ROW if name == "uni0067" else 0)
        for name, rows in glyphs.items()
    })
    fb.setupHorizontalMetrics({name: (ADVANCE, left_bearing(glyphs[name])) for name in order})
    fb.setupHorizontalHeader(ascent=ASCENT, descent=-DESCENT)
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
    # Declare what the font actually covers: Basic Latin + Latin-1 Supplement
    # (the French accents) + Latin Extended-A (OE/oe) + General Punctuation
    # (guillemets); CP1252 on the codepage side. fsSelection REGULAR + USE_TYPO_METRICS.
    fb.setupOS2(
        sTypoAscender=ASCENT, sTypoDescender=-DESCENT,
        usWinAscent=ASCENT, usWinDescent=DESCENT,
        ulUnicodeRange1=(1 << 0) | (1 << 1) | (1 << 2) | (1 << 31),
        ulCodePageRange1=(1 << 0),  # CP1252 Latin 1
        fsSelection=(1 << 6) | (1 << 7),  # REGULAR | USE_TYPO_METRICS
    )
    fb.setupPost(isFixedPitch=1)  # every advance is equal: it is monospaced
    out.parent.mkdir(parents=True, exist_ok=True)
    fb.save(out)
    print(f"{out}: {len(cmap)} characters")


if __name__ == "__main__":
    main()
