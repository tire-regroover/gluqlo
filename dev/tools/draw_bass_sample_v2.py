#!/usr/bin/env python3
"""Second sample of the hill_event:300 figure, in the style of a pictogram warning sign.

Solid silhouette with a fedora, forward lean, one leg stepping down, and a stepped stair
line with rounded joints. No background plate. Drawn at 4x supersampling, then downscaled.
Output: dev/captures/hill300_sample_v2.png
"""
from PIL import Image, ImageDraw

W, H = 1024, 768
SS = 4
BG = (228, 230, 228)
INK = (28, 30, 34)
STAIR = (58, 62, 68)

U = 44.0      # pixels per figure unit
OX, OY = 260, 560  # pixel position of the stair origin (y is up in units)
RUN, RISE = 1.7, 1.35  # taller steps than before

img = Image.new("RGB", (W * SS, H * SS), BG)
d = ImageDraw.Draw(img)


def px(x, y):
    return ((OX + x * U) * SS, (OY - y * U) * SS)


def poly(pts, fill):
    d.polygon([px(*p) for p in pts], fill=fill)


def stroke(pts, width, fill):
    """Thick polyline with round joins and caps."""
    w = width * U * SS
    coords = [px(*p) for p in pts]
    d.line(coords, fill=fill, width=int(w), joint="curve")
    r = w / 2
    for x, y in coords:
        d.ellipse([x - r, y - r, x + r, y + r], fill=fill)


def ellipse(cx, cy, rx, ry, fill):
    x, y = px(cx, cy)
    d.ellipse([x - rx * U * SS, y - ry * U * SS, x + rx * U * SS, y + ry * U * SS], fill=fill)


def rounded_box(x0, y0, x1, y1, radius, fill):
    # Corners given in units; normalise so the pixel box is always well-formed.
    a = px(min(x0, x1), max(y0, y1))  # top-left in pixels
    b = px(max(x0, x1), min(y0, y1))  # bottom-right in pixels
    d.rounded_rectangle([a[0], a[1], b[0], b[1]], radius=radius * U * SS, fill=fill)


# Stairs: each tread runs RUN wide and sits RISE below the previous one.
stair_pts = []
for t in range(-2, 3):
    x0, x1 = t * RUN, (t + 1) * RUN
    y = -t * RISE
    stair_pts += [(x0, y), (x1, y), (x1, y - RISE)]
stroke(stair_pts, 0.3, STAIR)

# Tread surfaces sit at y, plus half the stair stroke (0.15).
# Leg strokes are 0.42 wide (half = 0.21), so ankle centres are kept clear of the treads.

# Back leg: planted on the top tread but lifted, ankle 0.6 above it.
stroke([(0.6, 3.2), (0.45, 1.7), (0.7, 0.6)], 0.42, INK)
# Front leg: stepping down, ankle hovering above the next tread (surface about -1.2).
stroke([(0.95, 3.2), (2.0, 2.4), (2.9, -0.6)], 0.42, INK)

# Coat: taller, leans forward from hips to shoulders.
poly([(0.2, 3.2), (1.2, 3.2), (1.5, 6.2), (0.4, 6.3)], INK)

# Front arm reaches forward for balance; back arm hangs behind.
stroke([(1.3, 6.0), (2.2, 5.0), (2.7, 5.6)], 0.34, INK)
stroke([(0.5, 6.1), (-0.3, 5.2), (-0.6, 4.3)], 0.34, INK)

# Head, then a fedora: brim across the top of the head, crown above it.
ellipse(1.0, 6.5, 0.45, 0.46, INK)
ellipse(1.0, 6.85, 1.0, 0.17, INK)
rounded_box(0.35, 6.85, 1.65, 8.1, 0.25, INK)

out = img.resize((W, H), Image.LANCZOS)
out.save("/workspaces/gluqlo/dev/captures/hill300_sample_v2.png")
print("saved dev/captures/hill300_sample_v2.png")
