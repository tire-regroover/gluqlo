#!/usr/bin/env python3
# Author the cinematic UI font as a 6x7 bitmap in the style of the Amiga ROM
# face Topaz I: chunky 1px strokes, flat terminals, squared bowls. Emits a C
# array (.inc) and a zoomed PNG proof sheet so flaws are visible.
#
# Each glyph is 7 rows of 6 chars, '.'=off 'X'=on. In the emitted bytes the
# LOW 6 bits are the columns, bit 5 (0x20) = leftmost pixel. ASCII 32..126.
import os

G = {}


def gl(ch, rows):
    assert len(rows) == 7, (ch, len(rows))
    for r in rows:
        assert len(r) == 6, (ch, r)
    G[ord(ch)] = rows


# --- space & punctuation -----------------------------------------------------
gl(" ", ["......"] * 7)
gl("!", ["..X...", "..X...", "..X...", "..X...", "..X...", "......", "..X..."])
gl('"', [".X.X..", ".X.X..", "......", "......", "......", "......", "......"])
gl("#", [".X.X..", "XXXXXX", ".X.X..", ".X.X..", "XXXXXX", ".X.X..", "......"])
gl("$", ["..X...", ".XXXXX", "X.X...", ".XXXX.", "..X.X.", "XXXXX.", "..X..."])
gl("%", ["XX...X", "XX..X.", "...X..", "..X...", ".X..XX", "X...XX", "......"])
gl("&", [".XX...", "X..X..", "X.X...", "..X...", "X.X.X.", "X..X..", ".XX.X."])
gl("'", ["..X...", "..X...", "......", "......", "......", "......", "......"])
gl("(", ["...X..", "..X...", ".X....", ".X....", ".X....", "..X...", "...X.."])
gl(")", [".X....", "..X...", "...X..", "...X..", "...X..", "..X...", ".X...."])
gl("*", ["......", "..X...", "X.X.X.", ".XXX..", "X.X.X.", "..X...", "......"])
gl("+", ["......", "..X...", "..X...", "XXXXX.", "..X...", "..X...", "......"])
gl(",", ["......", "......", "......", "......", "..XX..", "..X...", ".X...."])
gl("-", ["......", "......", "......", "XXXXX.", "......", "......", "......"])
gl(".", ["......", "......", "......", "......", "......", "..XX..", "..XX.."])
gl("/", [".....X", "....X.", "....X.", "...X..", "..X...", "..X...", ".X...."])
gl(":", ["......", "..XX..", "..XX..", "......", "..XX..", "..XX..", "......"])
gl(";", ["......", "..XX..", "..XX..", "......", "..XX..", "..X...", ".X...."])
gl("<", ["....X.", "...X..", "..X...", ".X....", "..X...", "...X..", "....X."])
gl("=", ["......", "......", "XXXXX.", "......", "XXXXX.", "......", "......"])
gl(">", [".X....", "..X...", "...X..", "....X.", "...X..", "..X...", ".X...."])
gl("?", [".XXXX.", "X....X", ".....X", "...XX.", "..X...", "......", "..X..."])
gl("@", [".XXX..", "X...X.", "X.XXX.", "X.X.X.", "X.XXX.", "X.....", ".XXXX."])
gl("[", ["..XXX.", "..X...", "..X...", "..X...", "..X...", "..X...", "..XXX."])
gl("\\", ["X.....", ".X....", ".X....", "..X...", "...X..", "...X..", "....X."])
gl("]", [".XXX..", "...X..", "...X..", "...X..", "...X..", "...X..", ".XXX.."])
gl("^", ["..X...", ".X.X..", "X...X.", "......", "......", "......", "......"])
gl("_", ["......", "......", "......", "......", "......", "......", "XXXXXX"])
gl("`", [".X....", "..X...", "......", "......", "......", "......", "......"])
gl("{", ["...XX.", "..X...", "..X...", ".X....", "..X...", "..X...", "...XX."])
gl("|", ["..X...", "..X...", "..X...", "..X...", "..X...", "..X...", "..X..."])
gl("}", [".XX...", "...X..", "...X..", "....X.", "...X..", "...X..", ".XX..."])
gl("~", ["......", "......", ".XX..X", "X..XX.", "......", "......", "......"])

# --- digits ------------------------------------------------------------------
gl("0", [".XXXX.", "X....X", "X...XX", "X..X.X", "XX...X", "X....X", ".XXXX."])
gl("1", ["..XX..", ".XXX..", "..XX..", "..XX..", "..XX..", "..XX..", ".XXXX."])
gl("2", [".XXXX.", "X....X", ".....X", "....X.", "...X..", "..X...", "XXXXXX"])
gl("3", [".XXXX.", "X....X", ".....X", "...XX.", ".....X", "X....X", ".XXXX."])
gl("4", ["....X.", "...XX.", "..X.X.", ".X..X.", "XXXXXX", "....X.", "....X."])
gl("5", ["XXXXXX", "X.....", "XXXXX.", ".....X", ".....X", "X....X", ".XXXX."])
gl("6", ["..XXX.", ".X....", "X.....", "XXXXX.", "X....X", "X....X", ".XXXX."])
gl("7", ["XXXXXX", ".....X", "....X.", "...X..", "..X...", "..X...", "..X..."])
gl("8", [".XXXX.", "X....X", "X....X", ".XXXX.", "X....X", "X....X", ".XXXX."])
gl("9", [".XXXX.", "X....X", "X....X", ".XXXXX", ".....X", "....X.", ".XXX.."])

# --- uppercase ---------------------------------------------------------------
gl("A", ["..XX..", ".X..X.", "X....X", "XXXXXX", "X....X", "X....X", "X....X"])
gl("B", ["XXXXX.", "X....X", "X....X", "XXXXX.", "X....X", "X....X", "XXXXX."])
gl("C", [".XXXX.", "X....X", "X.....", "X.....", "X.....", "X....X", ".XXXX."])
gl("D", ["XXXX..", "X...X.", "X....X", "X....X", "X....X", "X...X.", "XXXX.."])
gl("E", ["XXXXXX", "X.....", "X.....", "XXXX..", "X.....", "X.....", "XXXXXX"])
gl("F", ["XXXXXX", "X.....", "X.....", "XXXX..", "X.....", "X.....", "X....."])
gl("G", [".XXXX.", "X....X", "X.....", "X..XXX", "X....X", "X....X", ".XXXX."])
gl("H", ["X....X", "X....X", "X....X", "XXXXXX", "X....X", "X....X", "X....X"])
gl("I", ["XXXXXX", "..XX..", "..XX..", "..XX..", "..XX..", "..XX..", "XXXXXX"])
gl("J", ["XXXXX.", "....X.", "....X.", "....X.", "X...X.", "X...X.", ".XXX.."])
gl("K", ["X....X", "X...X.", "X..X..", "XXX...", "X..X..", "X...X.", "X....X"])
gl("L", ["X.....", "X.....", "X.....", "X.....", "X.....", "X.....", "XXXXXX"])
gl("M", ["X....X", "XX..XX", "X.XX.X", "X.XX.X", "X....X", "X....X", "X....X"])
gl("N", ["X....X", "XX...X", "X.X..X", "X..X.X", "X...XX", "X....X", "X....X"])
gl("O", [".XXXX.", "X....X", "X....X", "X....X", "X....X", "X....X", ".XXXX."])
gl("P", ["XXXXX.", "X....X", "X....X", "XXXXX.", "X.....", "X.....", "X....."])
gl("Q", [".XXXX.", "X....X", "X....X", "X....X", "X.XX.X", "X..X..", ".XX.X."])
gl("R", ["XXXXX.", "X....X", "X....X", "XXXXX.", "X.X...", "X..X..", "X...X."])
gl("S", [".XXXXX", "X.....", "X.....", ".XXXX.", ".....X", ".....X", "XXXXX."])
gl("T", ["XXXXXX", "..XX..", "..XX..", "..XX..", "..XX..", "..XX..", "..XX.."])
gl("U", ["X....X", "X....X", "X....X", "X....X", "X....X", "X....X", ".XXXX."])
gl("V", ["X....X", "X....X", "X....X", "X....X", "X....X", ".X..X.", "..XX.."])
gl("W", ["X....X", "X....X", "X....X", "X.XX.X", "X.XX.X", "XX..XX", "X....X"])
gl("X", ["X....X", "X....X", ".X..X.", "..XX..", ".X..X.", "X....X", "X....X"])
gl("Y", ["X....X", "X....X", ".X..X.", "..XX..", "..XX..", "..XX..", "..XX.."])
gl("Z", ["XXXXXX", ".....X", "....X.", "...X..", "..X...", ".X....", "XXXXXX"])

# --- lowercase (x-height sits rows 2..6; ascenders 0..6; descenders to row 6) -
gl("a", ["......", "......", ".XXXX.", ".....X", ".XXXXX", "X....X", ".XXXXX"])
gl("b", ["X.....", "X.....", "XXXXX.", "X....X", "X....X", "X....X", "XXXXX."])
gl("c", ["......", "......", ".XXXX.", "X.....", "X.....", "X....X", ".XXXX."])
gl("d", [".....X", ".....X", ".XXXXX", "X....X", "X....X", "X....X", ".XXXXX"])
gl("e", ["......", "......", ".XXXX.", "X....X", "XXXXXX", "X.....", ".XXXX."])
gl("f", ["..XX..", ".X..X.", ".X....", "XXX...", ".X....", ".X....", ".X...."])
gl("g", ["......", "......", ".XXXXX", "X....X", ".XXXXX", "....X.", "XXXX.."])
gl("h", ["X.....", "X.....", "XXXXX.", "X....X", "X....X", "X....X", "X....X"])
gl("i", ["..X...", "......", ".XX...", "..X...", "..X...", "..X...", ".XXX.."])
gl("j", ["...X..", "......", "...X..", "...X..", "...X..", "X..X..", ".XX..."])
gl("k", ["X.....", "X.....", "X..X..", "X.X...", "XXX...", "X.X...", "X..X.."])
gl("l", [".XX...", "..X...", "..X...", "..X...", "..X...", "..X...", ".XXX.."])
gl("m", ["......", "XXXXXX", "X.XX.X", "X.XX.X", "X.XX.X", "X....X", "X....X"])
gl("n", ["......", "XXXXX.", "X....X", "X....X", "X....X", "X....X", "X....X"])
gl("o", ["......", "......", ".XXXX.", "X....X", "X....X", "X....X", ".XXXX."])
gl("p", ["......", "......", "XXXXX.", "X....X", "X....X", "XXXXX.", "X....."])
gl("q", ["......", "......", ".XXXXX", "X....X", "X....X", ".XXXXX", ".....X"])
gl("r", ["......", "X.XX..", "XX..X.", "X....X", "X.....", "X.....", "X....."])
gl("s", ["......", ".XXXXX", "X.....", ".XXXX.", ".....X", "X....X", "XXXXX."])
gl("t", ["..X...", "..X...", "XXXXX.", "..X...", "..X...", "..X..X", "...XX."])
gl("u", ["......", "X....X", "X....X", "X....X", "X....X", "X....X", ".XXXXX"])
gl("v", ["......", "X....X", "X....X", "X....X", "X....X", ".X..X.", "..XX.."])
gl("w", ["......", "X....X", "X....X", "X.XX.X", "X.XX.X", "XX..XX", "X....X"])
gl("x", ["......", "X....X", ".X..X.", "..XX..", ".X..X.", "X....X", "X....X"])
gl("y", ["......", "......", "X....X", "X....X", ".XXXXX", "....X.", "XXXX.."])
gl("z", ["......", "XXXXXX", "...X..", "..X...", ".X....", "X.....", "XXXXXX"])


def rows_to_bytes(rows):
    out = []
    for r in rows:
        b = 0
        for c, chx in enumerate(r):
            if chx == "X":
                b |= 0x20 >> c
        out.append(b)
    return out


def name(cp):
    return {32: "space", 92: "backslash", 96: "backtick", 126: "tilde"}.get(
        cp, chr(cp)
    )


def emit_inc(path):
    lines = [
        "// The cinematic UI font: a 6x7 bitmap in the style of the Amiga ROM",
        "// face Topaz I. ASCII 32-126; each glyph is 7 bytes, low 6 bits are the",
        "// columns, bit 5 (0x20) the leftmost pixel. Generated by",
        "// dev/tools/gen_cine_font.py.",
        "static const Uint8 cine_font[95][7] = {",
    ]
    for cp in range(32, 127):
        b = rows_to_bytes(G[cp])
        body = ", ".join("0x%02X" % x for x in b)
        lines.append("    {%s},  // %s" % (body, name(cp)))
    lines.append("};")
    with open(path, "w") as f:
        f.write("\n".join(lines) + "\n")


def render_preview(path):
    from PIL import Image, ImageDraw

    Z = 6
    cols = 16
    cw, ch = 6, 7
    gap = 1
    cellw, cellh = (cw + gap) * Z, (ch + gap) * Z
    ink = (32, 24, 16)
    parch = (232, 214, 178)
    grid = (200, 182, 150)
    cps = list(range(32, 127))
    rowsn = (len(cps) + cols - 1) // cols
    sample = "The goblins have taken the bridge. Julian, 8!"
    w = cols * cellw + gap
    h = rowsn * cellh + (ch + 4) * Z + 2 * gap
    img = Image.new("RGB", (w, h), parch)
    d = ImageDraw.Draw(img)
    for i, cp in enumerate(cps):
        gx = (i % cols) * cellw
        gy = (i // cols) * cellh
        d.rectangle([gx, gy, gx + cw * Z, gy + ch * Z], outline=grid)
        rows = G[cp]
        for r, rr in enumerate(rows):
            for c, chx in enumerate(rr):
                if chx == "X":
                    d.rectangle(
                        [gx + c * Z, gy + r * Z, gx + (c + 1) * Z - 1, gy + (r + 1) * Z - 1],
                        fill=ink,
                    )
    # sample sentence at the bottom
    sy = rowsn * cellh + gap
    sx = 0
    d.rectangle([0, sy - 1, w, h], fill=(214, 196, 160))
    for chx in sample:
        rows = G[ord(chx)]
        for r, rr in enumerate(rows):
            for c, cc in enumerate(rr):
                if cc == "X":
                    d.rectangle(
                        [sx + c * Z, sy + r * Z, sx + (c + 1) * Z - 1, sy + (r + 1) * Z - 1],
                        fill=ink,
                    )
        sx += (cw + 1) * Z
    img.save(path)


if __name__ == "__main__":
    root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    inc = os.path.join(root, "dev", "tools", "cine_font_topaz.inc")
    png = os.path.join(root, "dev", "captures", "font_sheets", "topaz6x7.png")
    os.makedirs(os.path.dirname(png), exist_ok=True)
    emit_inc(inc)
    render_preview(png)
    # sanity: every byte <= 0x3F
    for cp in range(32, 127):
        for x in rows_to_bytes(G[cp]):
            assert x <= 0x3F, (cp, x)
    print("wrote", inc)
    print("wrote", png)
