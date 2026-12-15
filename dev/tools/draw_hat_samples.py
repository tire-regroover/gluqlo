#!/usr/bin/env python3
"""Ten hat samples for the hill_event:300 figure, drawn as a contact sheet.

Each hat is drawn in the same ink style as the figure: a crown, a brim, and no band.
Output: dev/captures/hat_samples.png
"""
import math
from PIL import Image, ImageDraw, ImageFont

CELL_W, CELL_H = 260, 240
COLS, ROWS = 5, 2
BG = (246, 236, 208)
INK = (18, 18, 22)
RED = (214, 52, 40)
MUSTARD = (242, 184, 40)
SS = 1  # no supersampling: the hat helpers take unscaled cell coordinates


def poly(d, pts, fill):
    d.polygon(pts, fill=fill)


def rot(pts, c, deg):
    a = math.radians(deg)
    cs, sn = math.cos(a), math.sin(a)
    out = []
    for x, y in pts:
        dx, dy = x - c[0], y - c[1]
        out.append((c[0] + dx * cs - dy * sn, c[1] + dx * sn + dy * cs))
    return out


def ellipse_pts(cx, cy, rx, ry, n=48):
    return [(cx + rx * math.cos(2 * math.pi * i / n), cy + ry * math.sin(2 * math.pi * i / n))
            for i in range(n)]


def fedora(d, cx, cy, s, tilt=-8, band=False):
    """Current figure hat: short brim, pinched crown."""
    brim = rot([(cx - 0.74 * s, cy), (cx + 0.74 * s, cy)], (cx, cy), tilt)
    crown_rel = [(-0.42, 0.0), (-0.35, 0.35), (-0.07, 0.47), (0.07, 0.39), (0.32, 0.48),
                 (0.43, 0.32), (0.42, 0.0)]
    crown = rot([(cx + x * s, cy + y * s) for x, y in crown_rel], (cx, cy), tilt)
    d.line(brim, fill=INK, width=int(0.12 * s * SS * 2))
    poly(d, crown, INK)
    if band:
        b = rot([(cx - 0.42 * s, cy + 0.06 * s), (cx + 0.42 * s, cy + 0.06 * s),
                 (cx + 0.42 * s, cy + 0.14 * s), (cx - 0.42 * s, cy + 0.14 * s)], (cx, cy), tilt)
        poly(d, b, RED)


def trilby(d, cx, cy, s):
    brim = rot(ellipse_pts(cx, cy, 0.85 * s, 0.14 * s), (cx, cy), -6)
    poly(d, brim, INK)
    crown = [(cx - 0.5 * s, cy - 0.02 * s), (cx - 0.46 * s, cy - 0.55 * s),
             (cx + 0.46 * s, cy - 0.55 * s), (cx + 0.5 * s, cy - 0.02 * s)]
    poly(d, crown, INK)
    poly(d, [(cx - 0.5 * s, cy - 0.12 * s), (cx + 0.5 * s, cy - 0.12 * s),
             (cx + 0.5 * s, cy - 0.02 * s), (cx - 0.5 * s, cy - 0.02 * s)], MUSTARD)


def bowler(d, cx, cy, s):
    poly(d, ellipse_pts(cx, cy, 0.7 * s, 0.12 * s), INK)
    poly(d, ellipse_pts(cx, cy - 0.32 * s, 0.5 * s, 0.4 * s), INK)


def homburg(d, cx, cy, s):
    poly(d, rot(ellipse_pts(cx, cy, 0.78 * s, 0.13 * s), (cx, cy), -4), INK)
    crown = [(cx - 0.46 * s, cy), (cx - 0.4 * s, cy - 0.42 * s), (cx, cy - 0.5 * s),
             (cx + 0.4 * s, cy - 0.42 * s), (cx + 0.46 * s, cy)]
    poly(d, crown, INK)
    poly(d, [(cx - 0.46 * s, cy - 0.12 * s), (cx + 0.46 * s, cy - 0.12 * s),
             (cx + 0.46 * s, cy - 0.04 * s), (cx - 0.46 * s, cy - 0.04 * s)], RED)


def flat_cap(d, cx, cy, s):
    poly(d, [(cx - 0.55 * s, cy), (cx + 0.55 * s, cy), (cx + 0.5 * s, cy - 0.28 * s),
             (cx - 0.5 * s, cy - 0.28 * s)], INK)
    poly(d, ellipse_pts(cx + 0.7 * s, cy - 0.05 * s, 0.4 * s, 0.1 * s), INK)


def pork_pie(d, cx, cy, s):
    poly(d, ellipse_pts(cx, cy, 0.8 * s, 0.1 * s), INK)
    poly(d, [(cx - 0.5 * s, cy), (cx + 0.5 * s, cy), (cx + 0.5 * s, cy - 0.3 * s),
             (cx - 0.5 * s, cy - 0.3 * s)], INK)
    poly(d, [(cx - 0.5 * s, cy - 0.1 * s), (cx + 0.5 * s, cy - 0.1 * s),
             (cx + 0.5 * s, cy - 0.05 * s), (cx - 0.5 * s, cy - 0.05 * s)], MUSTARD)


def panama(d, cx, cy, s):
    poly(d, ellipse_pts(cx, cy, 0.95 * s, 0.16 * s), INK)
    poly(d, [(cx - 0.42 * s, cy), (cx + 0.42 * s, cy), (cx + 0.36 * s, cy - 0.4 * s),
             (cx - 0.36 * s, cy - 0.4 * s)], INK)
    poly(d, [(cx - 0.42 * s, cy - 0.05 * s), (cx + 0.42 * s, cy - 0.05 * s),
             (cx + 0.42 * s, cy - 0.12 * s), (cx - 0.42 * s, cy - 0.12 * s)], RED)


def beret(d, cx, cy, s):
    poly(d, ellipse_pts(cx + 0.05 * s, cy - 0.12 * s, 0.6 * s, 0.32 * s), INK)
    poly(d, ellipse_pts(cx - 0.05 * s, cy - 0.12 * s, 0.1 * s, 0.05 * s), RED)


def top_hat(d, cx, cy, s):
    poly(d, ellipse_pts(cx, cy, 0.78 * s, 0.13 * s), INK)
    poly(d, [(cx - 0.45 * s, cy), (cx + 0.45 * s, cy), (cx + 0.42 * s, cy - 0.95 * s),
             (cx - 0.42 * s, cy - 0.95 * s)], INK)
    poly(d, [(cx - 0.45 * s, cy - 0.12 * s), (cx + 0.45 * s, cy - 0.12 * s),
             (cx + 0.45 * s, cy - 0.2 * s), (cx - 0.45 * s, cy - 0.2 * s)], RED)


def cowboy(d, cx, cy, s):
    poly(d, ellipse_pts(cx, cy, 1.0 * s, 0.14 * s), INK)
    poly(d, [(cx - 0.45 * s, cy), (cx + 0.45 * s, cy), (cx + 0.4 * s, cy - 0.5 * s),
             (cx + 0.1 * s, cy - 0.38 * s), (cx - 0.1 * s, cy - 0.38 * s),
             (cx - 0.4 * s, cy - 0.5 * s)], INK)
    poly(d, [(cx - 0.45 * s, cy - 0.06 * s), (cx + 0.45 * s, cy - 0.06 * s),
             (cx + 0.45 * s, cy - 0.13 * s), (cx - 0.45 * s, cy - 0.13 * s)], MUSTARD)


HATS = [
    ("1. Fedora (current)", lambda d, x, y, s: fedora(d, x, y, s, tilt=-8)),
    ("2. Fedora, angled", lambda d, x, y, s: fedora(d, x, y, s, tilt=-18)),
    ("3. Fedora with band", lambda d, x, y, s: fedora(d, x, y, s, tilt=-18, band=True)),
    ("4. Trilby", trilby),
    ("5. Bowler", bowler),
    ("6. Homburg", homburg),
    ("7. Flat cap", flat_cap),
    ("8. Pork pie", pork_pie),
    ("9. Panama", panama),
    ("10. Top hat", top_hat),
]


def build():
    W, H = CELL_W * COLS, CELL_H * ROWS
    img = Image.new("RGB", (W * SS, H * SS), BG)
    d = ImageDraw.Draw(img)
    try:
        font = ImageFont.truetype("DejaVuSans-Bold.ttf", 16 * SS)
    except OSError:
        font = ImageFont.load_default()
    for i, (label, draw_hat) in enumerate(HATS):
        col, row = i % COLS, i // COLS
        x0, y0 = col * CELL_W * SS, row * CELL_H * SS
        d.rectangle([x0 + 6 * SS, y0 + 6 * SS, x0 + (CELL_W - 6) * SS, y0 + (CELL_H - 6) * SS],
                    outline=(200, 185, 150), width=2 * SS)
        # Hat centred in the cell, with the head as a reference circle below the brim.
        cx = (x0 / SS + CELL_W / 2)
        cy = (y0 / SS + CELL_H / 2 + 30)
        d.ellipse([(cx - 24) * SS, (cy - 4) * SS, (cx + 24) * SS, (cy + 44) * SS], fill=INK)
        draw_hat(d, cx, cy, 70)
        d.text((x0 + 14 * SS, y0 + (CELL_H - 30) * SS), label, fill=INK, font=font)
    return img.resize((W, H), Image.LANCZOS)


if __name__ == "__main__":
    out = build()
    out.save("/workspaces/gluqlo/dev/captures/hat_samples.png")
    print("saved dev/captures/hat_samples.png")
