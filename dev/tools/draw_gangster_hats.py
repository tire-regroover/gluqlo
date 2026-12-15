#!/usr/bin/env python3
"""Ten gangster-style hat samples for the hill_event:300 figure, as a contact sheet.

Each hat is drawn in the figure's ink style with a cream outline, a red or mustard accent,
and a clear crown shape. Hats are in unit coordinates (1 unit = 70 px), drawn 4x and downscaled.
Output: dev/captures/gangster_hats.png
"""
import math
from PIL import Image, ImageDraw, ImageFont

CELL_W, CELL_H = 260, 240
COLS, ROWS = 5, 4
SS = 4
UNIT = 70.0
# Hats are drawn at this fraction of the sample size, so their brims match the figure's head
# (head radius 0.42 units, brim about 1.5 units wide in the figure).
HAT_SCALE = 0.7
BG = (246, 236, 208)
INK = (18, 18, 22)
# No bands or accent colours: every hat is solid black, so these are the same as INK.
RED = INK
MUSTARD = INK
CREAM = (246, 236, 208)
GREY = (70, 72, 80)


# How every hat is worn: tipped back and to one side, as a gangster would wear it.
WEAR_TILT = -14.0
WEAR_SHIFT_PX = 6


class Cell:
    def __init__(self, d, cx, cy, scale=1.0, rot=0.0):
        self.d, self.cx, self.cy, self.scale, self.rot = d, cx, cy, scale, rot

    def P(self, x, y, tilt=0.0):
        x, y = x * self.scale, y * self.scale
        a = math.radians(tilt + self.rot)
        x, y = x * math.cos(a) - y * math.sin(a), x * math.sin(a) + y * math.cos(a)
        return ((self.cx + x * UNIT) * SS, (self.cy - y * UNIT) * SS)

    def poly(self, pts, fill, tilt=0.0):
        self.d.polygon([self.P(x, y, tilt) for x, y in pts], fill=fill)

    def line(self, pts, width, fill, tilt=0.0):
        p = [self.P(x, y, tilt) for x, y in pts]
        self.d.line(p, fill=fill, width=int(width * UNIT * SS), joint="curve")
        r = width * UNIT * SS / 2
        for x, y in p:
            self.d.ellipse([x - r, y - r, x + r, y + r], fill=fill)

    def ellipse(self, cx, cy, rx, ry, fill, tilt=0.0):
        pts = []
        for i in range(48):
            t = 2 * math.pi * i / 48
            pts.append((cx + rx * math.cos(t), cy + ry * math.sin(t)))
        self.poly(pts, fill, tilt)


def outlined(c, fn):
    """Draw a hat with a cream outline first (drawn slightly bigger), then the ink."""
    fn(c, CREAM, 0.06)
    fn(c, INK, 0.0)


def al_capone(c, col, grow):
    # Snap-brim fedora: flat brim turned up at the sides, creased crown.
    c.poly([(-0.85, 0.02), (0.85, 0.02), (0.78, 0.14), (-0.78, 0.14)], col)
    c.poly([(-0.5, 0.1), (-0.3, 0.66), (0.0, 0.58), (0.3, 0.66), (0.5, 0.1)], col)
    if col == INK:
        c.poly([(-0.85, 0.02), (-0.78, 0.14), (-0.5, 0.1), (0.5, 0.1), (0.78, 0.14), (0.85, 0.02)],
               col)
        c.line([(-0.05, 0.6), (0.05, 0.25)], 0.05, RED)


def pinstripe(c, col, grow):
    c.poly([(-0.8, 0.0), (0.8, 0.0), (0.7, 0.1), (-0.7, 0.1)], col)
    c.poly([(-0.48, 0.08), (-0.32, 0.62), (0.32, 0.62), (0.48, 0.08)], col)
    if col == INK:
        for x in (-0.2, 0.0, 0.2):
            c.line([(x, 0.12), (x * 0.9, 0.6)], 0.025, GREY)


def gangster_brim(c, col, grow):
    # Wide, flat brim with a sharp pinched crown.
    c.poly([(-0.95, 0.0), (0.95, 0.0), (0.9, 0.09), (-0.9, 0.09)], col)
    c.poly([(-0.46, 0.08), (-0.18, 0.7), (0.0, 0.5), (0.18, 0.7), (0.46, 0.08)], col)
    if col == INK:
        c.poly([(-0.95, 0.0), (0.95, 0.0), (0.95, 0.03), (-0.95, 0.03)], RED)


def borsalino(c, col, grow):
    # Wide, dipped brim with a tall, tapered crown.
    c.poly([(-1.0, 0.0), (1.0, 0.0), (0.92, 0.11), (-0.92, 0.11)], col)
    c.poly([(-0.44, 0.1), (-0.4, 0.8), (0.4, 0.8), (0.44, 0.1)], col)
    if col == INK:
        c.poly([(-0.44, 0.1), (0.44, 0.1), (0.44, 0.2), (-0.44, 0.2)], RED)


def homburg_gangster(c, col, grow):
    c.poly([(-0.78, 0.0), (0.78, 0.0), (0.7, 0.1), (-0.7, 0.1)], col)
    c.poly([(-0.52, 0.08), (-0.42, 0.56), (0.0, 0.7), (0.42, 0.56), (0.52, 0.08)], col)
    if col == INK:
        c.line([(0.0, 0.72), (0.0, 0.1)], 0.04, GREY)


def fedora_tilted(c, col, grow):
    # Short brim tipped hard down at the front, and a dented crown.
    c.poly([(-0.72, 0.0), (0.72, 0.0), (0.72, 0.1), (-0.72, 0.1)], col, tilt=-8)
    c.poly([(-0.44, 0.08), (-0.26, 0.55), (0.0, 0.46), (0.26, 0.55), (0.44, 0.08)], col,
           tilt=-8)


def trilby_sharp(c, col, grow):
    c.poly([(-0.9, 0.0), (0.9, 0.0), (0.8, 0.12), (-0.8, 0.12)], col)
    c.poly([(-0.5, 0.1), (-0.46, 0.6), (0.46, 0.6), (0.5, 0.1)], col)
    if col == INK:
        c.poly([(-0.5, 0.12), (0.5, 0.12), (0.5, 0.22), (-0.5, 0.22)], MUSTARD)


def cuban(c, col, grow):
    c.poly([(-0.82, 0.0), (0.82, 0.0), (0.82, 0.08), (-0.82, 0.08)], col)
    c.poly([(-0.52, 0.06), (-0.5, 0.6), (-0.16, 0.5), (0.16, 0.5), (0.5, 0.6), (0.52, 0.06)], col)
    if col == INK:
        c.poly([(-0.52, 0.06), (0.52, 0.06), (0.52, 0.16), (-0.52, 0.16)], RED)


def dome(c, col, half_w, base, height, pinch=0.0):
    """Curved crown from one side of the brim to the other. pinch dents the top centre."""
    pts = []
    for i in range(17):
        t = math.pi * i / 16
        x = -half_w * math.cos(t)
        dip = pinch * math.exp(-(math.cos(t) / 0.3) ** 2)
        y = base + height * (math.sin(t) ** 0.6) * (1.0 - dip)
        pts.append((x, y))
    c.poly(pts, col)


def brim(c, col, half_w, thick, droop=0.0):
    """Flat brim, slightly narrower at the back edge. droop lowers the ends."""
    c.poly([(-half_w, -droop), (half_w, -droop), (half_w * 0.92, thick),
            (-half_w * 0.92, thick)], col)


def snap_dented(c, col, grow):
    brim(c, col, 0.85, 0.08)
    dome(c, col, 0.46, 0.08, 0.55, pinch=0.5)


def wide_low(c, col, grow):
    brim(c, col, 1.0, 0.07)
    dome(c, col, 0.5, 0.07, 0.35, pinch=0.2)


def tall_trilby(c, col, grow):
    brim(c, col, 0.82, 0.07)
    dome(c, col, 0.44, 0.07, 0.7)


def boater(c, col, grow):
    brim(c, col, 0.95, 0.04)
    c.poly([(-0.4, 0.04), (0.4, 0.04), (0.4, 0.48), (-0.4, 0.48)], col)


def newsboy(c, col, grow):
    dome(c, col, 0.6, 0.02, 0.32)
    c.poly([(0.2, 0.02), (0.85, -0.02), (0.85, 0.06), (0.2, 0.08)], col)


def bowler_low(c, col, grow):
    brim(c, col, 0.75, 0.05)
    dome(c, col, 0.5, 0.05, 0.6)


def fedora_dent(c, col, grow):
    brim(c, col, 0.9, 0.08)
    dome(c, col, 0.46, 0.08, 0.6, pinch=0.7)


def bucket(c, col, grow):
    dome(c, col, 0.6, 0.0, 0.45)
    brim(c, col, 0.8, 0.05, droop=0.1)


def homburg_curl(c, col, grow):
    brim(c, col, 0.8, 0.06)
    dome(c, col, 0.46, 0.06, 0.62, pinch=0.3)


def flat_cap_slant(c, col, grow):
    dome(c, col, 0.6, 0.0, 0.3)
    c.poly([(0.3, 0.02), (0.95, -0.06), (0.95, 0.02), (0.3, 0.1)], col)


def wide_borsalino(c, col, grow):
    brim(c, col, 1.05, 0.09)
    dome(c, col, 0.4, 0.09, 0.75, pinch=0.4)


HATS = [
    ("1. Al Capone snap brim", al_capone),
    ("2. Pinstripe fedora", pinstripe),
    ("3. Gangster wide brim", gangster_brim),
    ("4. Borsalino", borsalino),
    ("5. Gangster homburg", homburg_gangster),
    ("6. Tilted fedora", fedora_tilted),
    ("7. Sharp trilby", trilby_sharp),
    ("8. Cuban fedora", cuban),
    ("9. Fedora, plain", gangster_brim),
    ("10. Snap brim, dented", snap_dented),
    ("11. Wide, low crown", wide_low),
    ("12. Tall trilby", tall_trilby),
    ("13. Boater", boater),
    ("14. Newsboy", newsboy),
    ("15. Low bowler", bowler_low),
    ("16. Dented fedora", fedora_dent),
    ("17. Bucket", bucket),
    ("18. Homburg, curled", homburg_curl),
    ("19. Flat cap, slanted", flat_cap_slant),
    ("20. Wide Borsalino", wide_borsalino),
]


def build():
    W, H = CELL_W * COLS, CELL_H * ROWS
    img = Image.new("RGB", (W * SS, H * SS), BG)
    d = ImageDraw.Draw(img)
    try:
        font = ImageFont.truetype("DejaVuSans-Bold.ttf", 14 * SS)
    except OSError:
        font = ImageFont.load_default()
    for i, (label, fn) in enumerate(HATS):
        col, row = i % COLS, i // COLS
        x0, y0 = col * CELL_W, row * CELL_H
        d.rectangle([(x0 + 6) * SS, (y0 + 6) * SS, (x0 + CELL_W - 6) * SS, (y0 + CELL_H - 6) * SS],
                    outline=(200, 185, 150), width=2 * SS)
        # Head circle as a rough scale reference, below the brim.
        cx, cy = x0 + CELL_W / 2, y0 + CELL_H / 2 + 40
        # Head at the figure's size, with the hat base sitting 0.25 units above its centre.
        Cell(d, cx, cy, 1.0).ellipse(0, -0.25, 0.42, 0.42, INK)
        c = Cell(d, cx + WEAR_SHIFT_PX, cy, HAT_SCALE, rot=WEAR_TILT)
        outlined(c, fn)
        d.text(((x0 + 14) * SS, (y0 + CELL_H - 28) * SS), label, fill=INK, font=font)
    return img.resize((W, H), Image.LANCZOS)


if __name__ == "__main__":
    build().save("/workspaces/gluqlo/dev/captures/gangster_hats.png")
    print("saved dev/captures/gangster_hats.png")
