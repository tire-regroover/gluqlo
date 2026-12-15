#!/usr/bin/env python3
"""Standalone sample of the hill_event:300 figure and stairway (no background plate).

Drawn at 4x supersampling and downscaled so edges are smooth. Output:
    dev/captures/hill300_sample.png
"""
from PIL import Image, ImageDraw

W, H = 1024, 768
SS = 4  # supersampling factor
BG = (226, 229, 226)
STAIR = (44, 48, 53)
FIG = (24, 26, 29)

img = Image.new("RGB", (W * SS, H * SS), BG)
d = ImageDraw.Draw(img)


def P(x, y):
    return (x * SS, y * SS)


# Staircase: descends from upper-left to lower-right, treads and risers drawn as one stroke.
X0, Y0 = 60, 80
RUN, RISE = 110, 75
STEPS = 8
pts = []
for i in range(STEPS):
    x1 = X0 + i * RUN
    x2 = x1 + RUN
    y = Y0 + i * RISE
    pts.append((x1, y))
    pts.append((x2, y))
    if i + 1 < STEPS:
        pts.append((x2, y + RISE))
stair_w = 14
d.line([P(*p) for p in pts], fill=STAIR, width=stair_w * SS, joint="curve")
# Round caps at both ends of the stroke.
for p in (pts[0], pts[-1]):
    r = stair_w / 2
    d.ellipse([(p[0] - r) * SS, (p[1] - r) * SS, (p[0] + r) * SS, (p[1] + r) * SS], fill=STAIR)

# Figure: anchored at the front foot on tread 3. u = unit size, y is up (negative = higher).
u = 35.0
fx = X0 + 3.6 * RUN
fy = Y0 + 3 * RISE  # tread surface height


def F(ux, uy):
    return (fx + ux * u, fy + uy * u)


def limb(points, width_u):
    w = int(width_u * u * SS)
    coords = [(F(*p)[0] * SS, F(*p)[1] * SS) for p in points]
    d.line(coords, fill=FIG, width=w, joint="curve")
    r = w / 2
    for cx, cy in (coords[0], coords[-1]):
        d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=FIG)


# Back leg (on the upper tread) and front leg (reaching to the lower tread).
limb([(0.0, -2.6), (-0.5, -1.3), (-0.7, 0.0)], 0.42)
limb([(0.2, -2.6), (0.9, -1.4), (1.2, 0.0)], 0.42)
d.polygon([tuple(c * SS for c in F(-0.95, 0.0)), tuple(c * SS for c in F(-0.45, 0.0)),
           tuple(c * SS for c in F(-0.45, 0.18)), tuple(c * SS for c in F(-0.95, 0.18))], fill=FIG)
d.polygon([tuple(c * SS for c in F(1.0, 0.0)), tuple(c * SS for c in F(1.5, 0.0)),
           tuple(c * SS for c in F(1.5, 0.18)), tuple(c * SS for c in F(1.0, 0.18))], fill=FIG)

# Coat: shoulders to hem, slightly flared, leaning forward.
coat = [F(-0.6, -5.0), F(0.7, -5.0), F(1.0, -2.3), F(-0.7, -2.3)]
d.polygon([(x * SS, y * SS) for x, y in coat], fill=FIG)

# Arms: back arm swings back, front arm forward.
limb([(-0.45, -4.8), (-1.0, -3.7), (-1.3, -2.9)], 0.3)
limb([(0.6, -4.8), (1.2, -3.7), (1.45, -2.9)], 0.3)

# Head and bowler hat (brim + crown).
hx, hy = F(0.1, -5.9)
hr = 0.55 * u * SS
d.ellipse([hx * SS - hr, hy * SS - hr, hx * SS + hr, hy * SS + hr], fill=FIG)
bx, by = F(0.1, -6.55)
d.ellipse([(bx - 1.25 * u) * SS, (by - 0.22 * u) * SS, (bx + 1.25 * u) * SS, (by + 0.22 * u) * SS],
          fill=FIG)
cx0, cy0 = F(-0.42, -7.45)
cx1, cy1 = F(0.62, -6.5)
d.rounded_rectangle([cx0 * SS, cy0 * SS, cx1 * SS, cy1 * SS], radius=0.25 * u * SS, fill=FIG)

out = img.resize((W, H), Image.LANCZOS)
out.save("/workspaces/gluqlo/dev/captures/hill300_sample.png")
print("saved dev/captures/hill300_sample.png")
