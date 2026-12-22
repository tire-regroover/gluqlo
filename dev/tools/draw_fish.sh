#!/bin/bash
# usage: draw_fish.sh FIRST LAST [PHASES_MS] [WIDTHxHEIGHT]
#   PHASES_MS is a comma list (default 20000). Renders fish kinds FIRST..LAST offscreen
#   (dummy video driver, no display needed) and writes
#   $OUT/fishharness-KIND-PHASE.png, one per kind and phase, plus a contact sheet
#   $OUT/sheet_fish_FIRST_LAST.png and the per-frame render time.
# Safe to run in parallel from several agents: nothing here runs `make` or touches src/*.o.
# Each run compiles src/fish_gallery.c into a private temp dir and links against the
# objects already built in src/ (run `make` once first, by hand, if src/*.o are missing).
# Set OUT to a private directory so parallel runs do not overwrite each other's pictures.
ROOT=/workspaces/gluqlo
OUT=${OUT:-/workspaces/gluqlo/dev/kindtest/out}
PHASES=${3:-20000}
SIZE=${4:-1024x768}
mkdir -p "$OUT"
TMP=$(mktemp -d /tmp/draw_fish.XXXXXX)
trap 'rm -rf "$TMP"' EXIT
CFLAGS="-x c++ -O2 -Wall $(pkg-config --cflags sdl3 sdl3-ttf fontconfig pangocairo)"
g++ $CFLAGS -c "$ROOT/src/fish_gallery.c" -o "$TMP/fish_gallery.o" || exit 1
objcopy --redefine-sym main=gluqlo_main "$ROOT/src/gluqlo.o" "$TMP/gluqlo_nomain.o" || exit 1
OBJS="$TMP/gluqlo_nomain.o $TMP/fish_gallery.o $(ls "$ROOT/src/"*.o | grep -v '/gluqlo\.o$' | grep -v '/fish_gallery\.o$')"
g++ -O1 -w $(pkg-config --cflags sdl3 sdl3-ttf fontconfig pangocairo) \
        -o "$TMP/draw_fish" "$ROOT/dev/tools/draw_fish.cpp" \
        $OBJS $(pkg-config --libs sdl3 sdl3-ttf fontconfig pangocairo) -lm || exit 1
SDL_VIDEODRIVER=dummy "$TMP/draw_fish" "$1" "$2" "$OUT" "$PHASES" "$SIZE" || exit 1
cd "$OUT" || exit 1
python3 - "$1" "$2" "$PHASES" <<'PY'
import sys
from PIL import Image, ImageDraw
first, last = int(sys.argv[1]), int(sys.argv[2])
phases = [int(p) for p in sys.argv[3].split(",")]
tw, th = 400, 300
sheet = Image.new("RGB", (len(phases) * (tw + 6), (last - first + 1) * (th + 20)), (0, 0, 0))
d = ImageDraw.Draw(sheet)
for r, k in enumerate(range(first, last + 1)):
    for c, p in enumerate(phases):
        im = Image.open(f"fishharness-{k}-{p}.bmp").convert("RGB")
        im.save(f"fishharness-{k}-{p}.png")
        x, y = c * (tw + 6) + 3, r * (th + 20) + 16
        sheet.paste(im.resize((tw, th)), (x, y))
        d.text((x + 2, y - 14), f"fish:{k} @{p}ms", fill=(255, 255, 255))
out = f"sheet_fish_{first}_{last}.png"
sheet.save(out)
print(out)
PY
echo "$OUT/sheet_fish_$1_$2.png"
