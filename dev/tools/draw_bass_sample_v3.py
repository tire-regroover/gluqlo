#!/usr/bin/env python3
"""Third sample of the hill_event:300 figure, in a pop art / art deco style.

Flat colours, a red sun with a sunburst, halftone dots, mustard stepped blocks, a cream
outline around the figure, a short tilted fedora, and a bent front knee with both feet
hovering above the treads. Drawn at 4x supersampling, then downscaled.
Output: dev/captures/hill300_sample_v3.png
"""
import math
from PIL import Image, ImageDraw

W, H = 1024, 768
SS = 4
U = 44.0           # pixels per unit
OX, OY = 300, 560  # pixel position of unit (0, 0); y is up in units

CREAM = (246, 236, 208)
SUN_RAY = (234, 214, 160)
MUSTARD = (242, 184, 40)
RED = (214, 52, 40)
INK = (18, 18, 22)

RUN, RISE = 1.7, 1.35   # tread width and step height (units)
TREAD_FIRST, TREAD_LAST = -3, 3  # seven steps
FLOOR = -12.0

img = Image.new("RGB", (W * SS, H * SS), CREAM)
d = ImageDraw.Draw(img)


def P(x, y):
    """Unit coordinates to supersampled pixel coordinates."""
    return ((OX + x * U) * SS, (OY - y * U) * SS)


def pts_px(pts):
    return [P(x, y) for x, y in pts]


def draw_poly(pts, color, grow=0.0):
    """Filled polygon. grow > 0 adds a halo of that many units around it (pass before the body)."""
    p = pts_px(pts)
    if grow:
        d.line(p + [p[0]], fill=color, width=int(2 * grow * U * SS), joint="curve")
    d.polygon(p, fill=color)


def draw_stroke(pts, w, color, grow=0.0):
    """Thick polyline with round joins and caps. w is full width in units."""
    width = int((w + 2 * grow) * U * SS)
    p = pts_px(pts)
    d.line(p, fill=color, width=width, joint="curve")
    r = width / 2
    for x, y in p:
        d.ellipse([x - r, y - r, x + r, y + r], fill=color)


def draw_disc(cx, cy, r, color, grow=0.0):
    x, y = P(cx, cy)
    rr = (r + grow) * U * SS
    d.ellipse([x - rr, y - rr, x + rr, y + rr], fill=color)


def rot(pts, c, deg):
    a = math.radians(deg)
    cs, sn = math.cos(a), math.sin(a)
    return [(c[0] + (x - c[0]) * cs - (y - c[1]) * sn,
             c[1] + (x - c[0]) * sn + (y - c[1]) * cs) for x, y in pts]


def ellipse_pts(cx, cy, rx, ry, n=48):
    return [(cx + rx * math.cos(2 * math.pi * i / n), cy + ry * math.sin(2 * math.pi * i / n))
            for i in range(n)]


# ---------------------------------------------------------------- background

# Sunburst: alternating wedges radiating from the sun centre.
SUN = (1.2, 9.0)
SUN_R = 2.3
sx, sy = P(*SUN)
rays = 32
for i in range(rays):
    a1 = 2 * math.pi * i / rays
    a2 = 2 * math.pi * (i + 1) / rays
    R = 2200 * SS
    wedge = [(sx, sy), (sx + R * math.cos(a1), sy - R * math.sin(a1)),
             (sx + R * math.cos(a2), sy - R * math.sin(a2))]
    d.polygon(wedge, fill=SUN_RAY if i % 2 == 0 else CREAM)

# Halftone dots in the top-right corner, shrinking away from it.
step = 18
for gx in range(0, W + step, step):
    for gy in range(0, H + step, step):
        dist = math.hypot(W - gx, gy)
        r = 8.0 * (1.0 - dist / 560.0)
        if r > 0.8:
            x, y = gx * SS, gy * SS
            d.ellipse([x - r * SS, y - r * SS, x + r * SS, y + r * SS], fill=RED)

# Red sun disc behind the figure.
draw_disc(SUN[0], SUN[1], SUN_R, RED)

# ---------------------------------------------------------------- stairs

tread_xs = [(t * RUN, (t + 1) * RUN, -t * RISE) for t in range(TREAD_FIRST, TREAD_LAST + 1)]

# Solid stepped blocks in mustard.
for x0, x1, top in tread_xs:
    draw_poly([(x0, top), (x1, top), (x1, FLOOR), (x0, FLOOR)], MUSTARD)

# Red stripe just under each tread edge.
for x0, x1, top in tread_xs:
    draw_stroke([(x0, top - 0.14), (x1, top - 0.14)], 0.2, RED)

# Ink outline of the whole stepped profile.
profile = [(tread_xs[0][0], FLOOR), (tread_xs[0][0], tread_xs[0][2])]
for x0, x1, top in tread_xs:
    profile += [(x0, top), (x1, top)]
profile += [(tread_xs[-1][1], FLOOR)]
draw_stroke(profile, 0.1, INK)

# ---------------------------------------------------------------- figure

HAT_C = (1.2, 6.5)  # hat rotation centre (on the brim), sits on the lowered head
HAT_TILT = -8
# Hat sized to about 70% of the previous version.
BRIM_RX, BRIM_RY = 0.74, 0.12
CROWN_REL = [(-0.42, 0.0), (-0.35, 0.35), (-0.07, 0.47), (0.07, 0.39), (0.32, 0.48),
             (0.43, 0.32), (0.42, 0.0)]
BAND_REL = [(-0.42, 0.06), (0.42, 0.06), (0.42, 0.14), (-0.42, 0.14)]


def figure(color, grow=0.0, band=False):
    # Everything below is drawn in one colour and overlaps at the joints, so it reads as a
    # single silhouette rather than separate parts.

    # Coat: one tapered torso from hips to shoulders, leaning slightly forward.
    draw_poly([(0.2, 3.2), (1.15, 3.1), (1.6, 5.5), (0.5, 5.7)], color, grow)

    # Legs start inside the hips. Both stay roughly under the body for a steady, level descent.
    # Back leg: straight, foot just above the top tread.
    draw_stroke([(0.7, 3.1), (0.6, 1.7), (0.6, 0.5)], 0.5, color, grow)
    draw_stroke([(0.6, 0.5), (1.1, 0.5)], 0.26, color, grow)

    # Front leg: knee slightly bent, foot just above the next tread, placed in line with the back foot.
    draw_stroke([(0.8, 3.1), (1.5, 1.9), (1.9, -0.7)], 0.5, color, grow)
    draw_stroke([(1.9, -0.7), (2.5, -0.7)], 0.26, color, grow)

    # Arms hang close to the body and move only a little, so there is no flailing.
    draw_stroke([(1.2, 5.3), (1.7, 4.5), (1.9, 3.9)], 0.3, color, grow)
    draw_stroke([(0.4, 5.3), (0.1, 4.6), (-0.1, 4.0)], 0.3, color, grow)

    # Head, lowered further so it overlaps the top of the coat.
    draw_disc(1.1, 5.95, 0.42, color, grow)

    # Small fedora: flat brim plus a pinched crown, with a slight tilt.
    brim = rot(ellipse_pts(HAT_C[0], HAT_C[1], BRIM_RX, BRIM_RY), HAT_C, HAT_TILT)
    crown = rot([(x + HAT_C[0], y + HAT_C[1]) for x, y in CROWN_REL], HAT_C, HAT_TILT)
    draw_poly(brim, color, grow)
    draw_poly(crown, color, grow)
    if band:
        band_pts = rot([(x + HAT_C[0], y + HAT_C[1]) for x, y in BAND_REL], HAT_C, HAT_TILT)
        draw_poly(band_pts, RED)


# Cream halo for the pop-art outline, then the ink figure on top.
figure(CREAM, grow=0.12)
figure(INK, band=True)

out = img.resize((W, H), Image.LANCZOS)
out.save("/workspaces/gluqlo/dev/captures/hill300_sample_v3.png")
print("saved dev/captures/hill300_sample_v3.png")
