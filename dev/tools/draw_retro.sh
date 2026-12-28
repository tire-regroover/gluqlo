#!/bin/bash
# usage: draw_retro.sh FIRST LAST [PHASE_MS] [WxH]
#   -> /workspaces/gluqlo/dev/kindtest/out/retroharness-N.png and a labelled contact sheet
#      /workspaces/gluqlo/dev/kindtest/out/sheet_retro_FIRST_LAST.png
ROOT=/workspaces/gluqlo
OUT=${OUT:-/workspaces/gluqlo/dev/kindtest/out}
PHASE=${3:-20000}
SIZE=${4:-640x480}
mkdir -p "$OUT"
make -s -C "$ROOT" -j4 || exit 1
# gluqlo.o holds the program's globals (renderer, font_*), so it is linked too, with its
# main renamed so it does not clash with the harness's main.
objcopy --redefine-sym main=gluqlo_main "$ROOT/src/gluqlo.o" /tmp/gluqlo_nomain.o || exit 1
OBJS="/tmp/gluqlo_nomain.o $(ls "$ROOT/src/"*.o | grep -v '/gluqlo\.o$')"
g++ -O1 -w $(pkg-config --cflags sdl3 sdl3-ttf fontconfig pangocairo) \
        -o /tmp/draw_retro "$ROOT/dev/tools/draw_retro.cpp" \
        $OBJS $(pkg-config --libs sdl3 sdl3-ttf fontconfig pangocairo) -lm || exit 1
# Needs no display: renders through a software renderer with the dummy video driver.
SDL_VIDEODRIVER=dummy /tmp/draw_retro "$1" "$2" "$OUT" "$PHASE" "$SIZE" || exit 1
cd "$OUT" || exit 1
python3 - "$1" "$2" <<'PY'
import sys
from PIL import Image, ImageDraw
first, last = int(sys.argv[1]), int(sys.argv[2])
ks = list(range(first, last + 1))
tw, th, cols = 480, 360, 4
rows = (len(ks) + cols - 1) // cols
sheet = Image.new("RGB", (cols * (tw + 8), rows * (th + 24)), (0, 0, 0))
d = ImageDraw.Draw(sheet)
for i, k in enumerate(ks):
    im = Image.open(f"retroharness-{k}.bmp").resize((tw, th))
    x, y = (i % cols) * (tw + 8) + 4, (i // cols) * (th + 24) + 20
    sheet.paste(im, (x, y))
    d.text((x + 4, y - 16), f"retro:{k}", fill=(255, 255, 255))
out = f"sheet_retro_{first}_{last}.png"
sheet.save(out)
print(out)
PY
echo "$OUT/sheet_retro_$1_$2.png"
