#!/usr/bin/env python3
"""Launcher-icon candidates for the Android build, as a contact sheet.

The Android launcher icon is currently the stock SDL one from the phase-1 scaffold. This
draws replacements. Every card is built from the real geometry in src/clock_render.c rather
than eyeballed:

  radius        = card * 0.0952            (layout_clock)
  border width  = max(1, card / 120)       (layout_clock)
  border colour = #383e4c at alpha 232     (CARD_BORDER_COLOR)
  card fill     = #141722 at alpha 190     (BACKGROUND_COLOR)
  digit colour  = #d4d9e4                  (FONT_COLOR)
  digit size    = card / 1.06              (layout_clock, font_time)
  AM/PM size    = card / 9.9, inset 0.07w and 0.127h
                 (layout_clock, render_ampm)
  divider       = card * 0.005 tall, #07090f, with a 1px #3c475d highlight below,
                  drawn over the digits with BLENDMODE_NONE (draw_card_divider)

Digits come from assets/gluqlo.ttf (Helvetica LT Std Bold), the actual clock face. The
digits are lining figures, so centring the ink box of the string on the card is what the
clock does with its cap-height reference in blit_digits().

Sizes follow the adaptive-icon spec: a 108 dp canvas (432 px at xxxhdpi) whose centre 66 dp
is the safe zone under the launcher mask, so nothing may cross a 264 px circle. The pair
candidates use a 105 px card (bounding circle 256 px) and the single-card ones a 180 px card
(255 px). The sheet shows each candidate full-bleed, as a 96 px legacy icon, and inside the
two masks launchers actually use (circle and squircle) so small-size legibility is judged,
not assumed.

Output: with no argument, the contact sheet and one 432 px PNG per candidate, written to
dev/captures/icon-candidates/. With a candidate key, `python3 draw_icon_candidates.py B`, the
five legacy mipmap densities are written straight into android/app/src/main/res/, replacing the
stock SDL icon, and the chosen 432 px art is recorded as icon-final.png. Sizes are the
launcher's own: mdpi 48, hdpi 72, xhdpi 96, xxhdpi 144, xxxhdpi 192.
"""
import math
import os
import random
import sys
from PIL import Image, ImageDraw, ImageFont

# Generated art lands beside the other icon captures, not in dev/tools, so the tool directory
# holds only the script. Resolved from this file so the cwd does not matter.
OUT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                    "..", "captures", "icon-candidates"))

SS = 4                      # supersample factor, downscaled at the end
CANVAS = 432                # 108 dp at xxxhdpi
SAFE = int(CANVAS * 66 / 108)   # 264 px: the adaptive-icon safe-zone diameter

BORDER = (0x38, 0x3e, 0x4c, 232)
CARDFILL = (0x14, 0x17, 0x22, 190)
DIGIT = (0xd4, 0xd9, 0xe4, 255)
DIV_DARK = (0x07, 0x09, 0x0f, 255)
DIV_LIGHT = (0x3c, 0x47, 0x5d, 255)

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
CLOCK_FONT = f"{ROOT}/assets/gluqlo.ttf"
LABEL_FONT = f"{ROOT}/assets/ChakraPetch-Bold.ttf"


def font(path, size):
    return ImageFont.truetype(path, int(round(size * SS)))


def text_centred(d, cx, cy, s, fnt, colour):
    """Draw `s` so its ink box is centred on (cx, cy), in unscaled pixels."""
    bbox = fnt.getbbox(s)
    w, h = bbox[2] - bbox[0], bbox[3] - bbox[1]
    d.text((cx * SS - bbox[0] - w / 2, cy * SS - bbox[1] - h / 2), s, font=fnt, fill=colour)


def draw_card(img, x, y, card, digits, ampm=None):
    """One flip card with its top-left at (x, y), matching clock_render.c."""
    radius = card * 0.0952
    border_w = max(1.0, card / 120)
    tile = Image.new("RGBA", (int(card * SS), int(card * SS)), (0, 0, 0, 0))
    td = ImageDraw.Draw(tile)
    td.rounded_rectangle([0, 0, card * SS - 1, card * SS - 1], radius=radius * SS, fill=BORDER)
    td.rounded_rectangle([border_w * SS, border_w * SS, (card - border_w) * SS,
                          (card - border_w) * SS],
                         radius=max(1, radius - border_w) * SS, fill=CARDFILL)
    img.alpha_composite(tile, (int(round(x * SS)), int(round(y * SS))))

    d = ImageDraw.Draw(img)
    text_centred(d, x + card / 2, y + card / 2, digits, font(CLOCK_FONT, card / 1.06), DIGIT)
    if ampm:
        fnt = font(CLOCK_FONT, card / 9.9)
        bbox = fnt.getbbox(ampm)
        th = bbox[3] - bbox[1]
        offset = card * 0.127
        ty = (y + card - offset - th) if ampm == "PM" else (y + offset)
        d.text((x * SS + card * 0.07 * SS - bbox[0], ty * SS - bbox[1]), ampm, font=fnt,
               fill=DIGIT)

    # The divider is drawn over the digits, opaque.
    div_h = max(1.0, card * 0.005)
    div_y = y + (card - div_h) / 2
    d.rectangle([x * SS, div_y * SS, (x + card) * SS, (div_y + div_h) * SS], fill=DIV_DARK)
    d.rectangle([x * SS, (div_y + div_h) * SS, (x + card) * SS, (div_y + div_h + 1) * SS],
                fill=DIV_LIGHT)


def sky(top, mid, low, seed=7, stars=40, glow=True):
    img = Image.new("RGBA", (CANVAS * SS, CANVAS * SS), (0, 0, 0, 255))
    d = ImageDraw.Draw(img)
    h = CANVAS * SS
    for y in range(h):
        t = y / (h - 1)
        if t < 0.62:
            k = t / 0.62
            c = tuple(int(top[i] + (mid[i] - top[i]) * k) for i in range(3))
        else:
            k = (t - 0.62) / 0.38
            c = tuple(int(mid[i] + (low[i] - mid[i]) * k) for i in range(3))
        d.line([(0, y), (CANVAS * SS, y)], fill=c + (255,))
    if glow:
        blob = Image.new("RGBA", img.size, (0, 0, 0, 0))
        bd = ImageDraw.Draw(blob)
        cx, cy = CANVAS * SS * 0.5, CANVAS * SS * 1.0
        for r, a in ((170, 10), (110, 14), (65, 18)):
            bd.ellipse([(cx - r * SS, cy - r * SS * 0.5), (cx + r * SS, cy + r * SS * 0.5)],
                       fill=(196, 152, 108, a))
        img.alpha_composite(blob)
    # Stars go through a layer and are composited, not drawn straight onto `img`:
    # ImageDraw writes an RGBA fill literally rather than blending, so drawing a
    # translucent dot on an opaque image would punch a transparent hole in it. The
    # launcher icon has to be fully opaque.
    dots = Image.new("RGBA", img.size, (0, 0, 0, 0))
    dd = ImageDraw.Draw(dots)
    rng = random.Random(seed)
    for _ in range(stars):
        x = rng.uniform(0.04, 0.96) * CANVAS * SS
        y = rng.uniform(0.03, 0.60) * CANVAS * SS
        r = rng.choice([0.6, 0.8, 1.0, 1.3]) * SS
        dd.ellipse([x - r, y - r, x + r, y + r], fill=(220, 228, 245, rng.randint(60, 190)))
    img.alpha_composite(dots)
    return img


def flat_gradient(top, bottom):
    img = Image.new("RGBA", (CANVAS * SS, CANVAS * SS), (0, 0, 0, 255))
    d = ImageDraw.Draw(img)
    h = CANVAS * SS
    for y in range(h):
        t = y / (h - 1)
        c = tuple(int(top[i] + (bottom[i] - top[i]) * t) for i in range(3)) + (255,)
        d.line([(0, y), (CANVAS * SS, y)], fill=c)
    return img


def streak(img, angle=-16.0, cy_frac=0.26):
    """A thin diagonal light streak with sparks: the ships/fireworks motif."""
    layer = Image.new("RGBA", img.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    a = math.radians(angle)
    cx, cy = CANVAS * SS * 0.5, CANVAS * SS * cy_frac
    length = CANVAS * SS * 0.80
    dx, dy = math.cos(a) * length / 2, math.sin(a) * length / 2
    for w, col in ((8, (255, 190, 120, 22)), (4, (255, 205, 140, 50)),
                   (2, (255, 228, 186, 125))):
        d.line([(cx - dx, cy - dy), (cx + dx, cy + dy)], fill=col, width=int(w * SS))
    rng = random.Random(3)
    for _ in range(8):
        t = rng.uniform(0.2, 0.8)
        x, y = cx - dx + 2 * dx * t, cy - dy + 2 * dy * t
        r = rng.uniform(1.1, 3.0) * SS
        d.ellipse([x - r, y - r, x + r, y + r], fill=(255, 212, 152, rng.randint(70, 150)))
    img.alpha_composite(layer)
    return img


PAIR_CARD, PAIR_GAP = 105, 24
SINGLE_CARD = 180
NIGHT = ((10, 13, 24), (22, 27, 46), (44, 54, 82))


def pair(img, hour="5", minute="13"):
    total = 2 * PAIR_CARD + PAIR_GAP
    x0 = (CANVAS - total) / 2
    y0 = (CANVAS - PAIR_CARD) / 2
    draw_card(img, x0, y0, PAIR_CARD, hour)
    draw_card(img, x0 + PAIR_CARD + PAIR_GAP, y0, PAIR_CARD, minute)
    return img


def A_flat():
    return pair(flat_gradient((16, 19, 30), (27, 32, 50)))


def B_sky():
    return pair(sky(*NIGHT))


def C_sky_streak():
    return pair(streak(sky(*NIGHT)))


def D_single():
    img = sky(*NIGHT, stars=32)
    draw_card(img, (CANVAS - SINGLE_CARD) / 2, (CANVAS - SINGLE_CARD) / 2, SINGLE_CARD, "13")
    return img


def E_single_ampm():
    img = sky(*NIGHT, stars=32)
    draw_card(img, (CANVAS - SINGLE_CARD) / 2, (CANVAS - SINGLE_CARD) / 2, SINGLE_CARD, "5",
              ampm="PM")
    return img


def F_stack():
    """The phone layout: hours above minutes."""
    img = sky(*NIGHT)
    total = 2 * PAIR_CARD + PAIR_GAP
    x0 = (CANVAS - PAIR_CARD) / 2
    y0 = (CANVAS - total) / 2
    draw_card(img, x0, y0, PAIR_CARD, "5")
    draw_card(img, x0, y0 + PAIR_CARD + PAIR_GAP, PAIR_CARD, "13")
    return img


def G_foreground():
    """Adaptive-icon foreground layer only: transparent, art inside the 66 dp safe zone."""
    return pair(Image.new("RGBA", (CANVAS * SS, CANVAS * SS), (0, 0, 0, 0)))


CANDIDATES = [
    ("A", "flat pair", "Two cards on a plain gradient. Most legible, least L-Space.", A_flat),
    ("B", "sky pair", "Two cards over the night sky: stars plus a horizon glow.", B_sky),
    ("C", "sky pair + streak", "B with one thin light streak — the ships/fireworks motif.", C_sky_streak),
    ("D", "single minute card", "One card at 180 px. Loudest at 48 px, but hides that it is a clock.", D_single),
    ("E", "hour card + PM", "The hour card with its AM/PM badge. Reads as a clock; 24 h mode would lie.", E_single_ampm),
    ("F", "portrait stack", "Hours above minutes, the phone layout. Tall, so cards stay small.", F_stack),
]

COLS = [("full bleed", 200), ("96 legacy", 96), ("96 circle", 96),
        ("96 squircle", 96), ("48 circle", 48), ("36 circle", 36)]
PAD, GAP, ROW_TEXT = 24, 26, 62
SHEET_W = PAD * 2 + sum(w for _, w in COLS) + GAP * len(COLS)
ROW_H = 200 + ROW_TEXT


def down(img, size):
    return img.resize((size, size), Image.LANCZOS)


def mask(img, shape):
    m = Image.new("L", img.size, 0)
    d = ImageDraw.Draw(m)
    if shape == "circle":
        d.ellipse([0, 0, img.width - 1, img.height - 1], fill=255)
    else:
        d.rounded_rectangle([0, 0, img.width - 1, img.height - 1], radius=img.width * 0.2,
                            fill=255)
    out = Image.new("RGBA", img.size, (28, 31, 43, 255))
    out.paste(img, (0, 0), m)
    return out


def main():
    label = ImageFont.truetype(LABEL_FONT, 19)
    small = ImageFont.truetype(LABEL_FONT, 12)
    sheet = Image.new("RGB", (SHEET_W, 62 + ROW_H * len(CANDIDATES) + 150), (14, 16, 25))
    d = ImageDraw.Draw(sheet)
    d.text((PAD, 14), "gluqlo — Android launcher icon candidates "
           f"(432 px canvas, {SAFE} px safe zone)", fill=(160, 166, 186), font=label)
    x = PAD
    for name, w in COLS:
        d.text((x + 4, 42), name, fill=(118, 124, 146), font=small)
        x += w + GAP

    for row, (key, name, note, fn) in enumerate(CANDIDATES):
        art = fn()
        top = 62 + row * ROW_H
        x = PAD
        sheet.paste(down(art, 200).convert("RGB"), (x, top))
        x += 200 + GAP
        for cname, w in COLS[1:]:
            im = down(art, w)
            if "circle" in cname:
                im = mask(im, "circle")
            elif "squircle" in cname:
                im = mask(im, "squircle")
            sheet.paste(im.convert("RGB"), (x, top + (200 - w) // 2))
            x += w + GAP
        d.text((PAD, top + 204), f"{key}. {name}", fill=(226, 229, 240), font=label)
        d.text((PAD + 300, top + 208), note, fill=(140, 146, 166), font=small)
        down(art, CANVAS).save(f"{OUT}/cand_{key}.png")

    top = 62 + len(CANDIDATES) * ROW_H
    d.text((PAD, top + 4), "reference", fill=(226, 229, 240), font=label)
    # The stock icon is read from the snapshot in dev/captures, not from mipmap-xxxhdpi,
    # because emit() overwrites that file.
    for i, (path, nm) in enumerate([
            (f"{OUT}/stock-sdl-xxxhdpi.png", "Android icon before this tool: stock SDL"),
            (f"{OUT}/desktop-gluqlo.png", "desktop icon: a 256 px scene capture")]):
        ref = Image.open(path).convert("RGBA")
        x = PAD + 300 + i * 330
        sheet.paste(ref.resize((96, 96), Image.LANCZOS).convert("RGB"), (x, top))
        sheet.paste(mask(ref.resize((96, 96), Image.LANCZOS), "circle").convert("RGB"),
                    (x + 120, top))
        d.text((x, top + 104), nm, fill=(140, 146, 166), font=small)

    sheet.save(f"{OUT}/icon-sheet.png")
    print("saved icon-sheet.png", sheet.size)
    down(G_foreground(), CANVAS).save(f"{OUT}/cand_G_foreground.png")
    print(f"saved cand_A..F.png and cand_G_foreground.png in {OUT}")


# The launcher's own densities. ic_launcher.png is the only icon the manifest asks for
# (android:icon, no roundIcon), so these five files are the whole story.
DENSITIES = [("mdpi", 48), ("hdpi", 72), ("xhdpi", 96), ("xxhdpi", 144), ("xxxhdpi", 192)]
RES = f"{ROOT}/android/app/src/main/res"


def emit(key):
    """Write candidate `key` as the five legacy mipmap icons, replacing the stock SDL ones.

    The art is authored on a 432 px canvas, so each density is a LANCZOS downscale of it
    rather than a redraw: the same supersampled result at every size.
    """
    fn = next((f for k, _, _, f in CANDIDATES if k == key), None)
    if fn is None:
        sys.exit(f"unknown candidate {key!r}; expected one of "
                 + ", ".join(k for k, _, _, _ in CANDIDATES))
    art = fn()
    for name, size in DENSITIES:
        path = f"{RES}/mipmap-{name}/ic_launcher.png"
        icon = down(art, size).convert("RGBA")
        lo = min(icon.getchannel("A").getdata())
        if lo < 255:
            sys.exit(f"mipmap-{name}: icon is translucent (min alpha {lo}). A legacy launcher "
                     "icon must be fully opaque, or the launcher composites it over white. "
                     "Translucent art must go through a layer and alpha_composite, not a "
                     "direct ImageDraw fill.")
        icon.save(path, optimize=True)
        print(f"mipmap-{name}: {size} px -> {path}")
    # Record the chosen art at full canvas size, over the previous candidate's snapshot.
    down(art, CANVAS).save(f"{OUT}/icon-final.png", optimize=True)
    print(f"chosen art: {CANVAS} px -> {OUT}/icon-final.png")


if __name__ == "__main__":
    if len(sys.argv) > 1:
        emit(sys.argv[1].upper())
    else:
        main()
