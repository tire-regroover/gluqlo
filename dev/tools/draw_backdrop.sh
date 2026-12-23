#!/bin/bash
# usage: draw_backdrop.sh  -> /workspaces/gluqlo/dev/kindtest/out/backdrop-N.png and sheet_backdrop.png
# Renders the default backdrop offscreen at several points of the season/weather
# schedule, so sky colour can be checked without a display (SDL dummy driver).
ROOT=/workspaces/gluqlo
OUT=${OUT:-/workspaces/gluqlo/dev/kindtest/out}
mkdir -p "$OUT"
make -s -C "$ROOT" -j4 || exit 1
# clock_render.c needs the globals defined in gluqlo.c, so leave both out.
OBJS=$(ls "$ROOT/src/"*.o | grep -vE '/(gluqlo|clock_render)\.o$')
g++ -O1 -w $(pkg-config --cflags sdl3 sdl3-ttf fontconfig) \
	-o /tmp/draw_backdrop "$ROOT/dev/tools/draw_backdrop.cpp" \
	$OBJS $(pkg-config --libs sdl3 sdl3-ttf fontconfig) -lm || exit 1
SDL_VIDEODRIVER=dummy /tmp/draw_backdrop "$OUT" || exit 1
cd "$OUT" || exit 1
if command -v convert >/dev/null && command -v montage >/dev/null; then
	for k in 0 1 2 3 4 5; do convert "backdrop-$k.bmp" "backdrop-$k.png"; rm -f "backdrop-$k.bmp"; done
	montage backdrop-0.png backdrop-1.png backdrop-2.png backdrop-3.png backdrop-4.png backdrop-5.png \
		-tile 2x -geometry 480x300+2+2 "sheet_backdrop.png"
else
	python3 - <<'PY' || exit 1
from PIL import Image
ims = [Image.open(f"backdrop-{k}.bmp").convert("RGB") for k in range(6)]
w, h = ims[0].size
tw, th = w // 2, h // 2
sheet = Image.new("RGB", (tw * 2 + 6, th * 3 + 8))
for k, im in enumerate(ims):
    sheet.paste(im.resize((tw, th)), (2 + (k % 2) * (tw + 2), 2 + (k // 2) * (th + 2)))
    im.close()
sheet.save("sheet_backdrop.png")
PY
	rm -f backdrop-*.bmp
fi
echo "$OUT/sheet_backdrop.png"
