#!/bin/bash
# usage: draw_trees.sh FIRST LAST [PHASES_MS] [WIDTHxHEIGHT]
#   PHASES_MS is a comma list (default 20000). Renders trees kinds FIRST..LAST offscreen
#   (dummy video driver, no display needed) and writes
#   $OUT/treesharness-KIND-PHASE.png, one per kind and phase, plus a contact sheet
#   $OUT/sheet_trees_FIRST_LAST.png and the per-frame render time.
# Safe to run in parallel from several agents: nothing here runs `make` or touches src/*.o.
# Each run compiles src/trees_*.c into a private temp dir and links against the objects
# already built in src/ (run `make` once first, by hand, if src/*.o are missing).
# Set OUT to a private directory so parallel runs do not overwrite each other's pictures.
ROOT=/workspaces/gluqlo
OUT=${OUT:-/workspaces/gluqlo/dev/kindtest/out}
PHASES=${3:-20000}
SIZE=${4:-1024x768}
mkdir -p "$OUT"
TMP=$(mktemp -d /tmp/draw_trees.XXXXXX)
trap 'rm -rf "$TMP"' EXIT
CFLAGS="-x c++ -O2 -Wall $(pkg-config --cflags sdl3 sdl3-ttf fontconfig pangocairo)"
for f in trees_gallery trees_2d trees_3d; do
  g++ $CFLAGS -c "$ROOT/src/$f.c" -o "$TMP/$f.o" || exit 1
done
objcopy --redefine-sym main=gluqlo_main "$ROOT/src/gluqlo.o" "$TMP/gluqlo_nomain.o" || exit 1
OBJS="$TMP/gluqlo_nomain.o $TMP/trees_gallery.o $TMP/trees_2d.o $TMP/trees_3d.o $(ls "$ROOT/src/"*.o | grep -v '/gluqlo\.o$' | grep -v '/trees_')"
g++ -O1 -w $(pkg-config --cflags sdl3 sdl3-ttf fontconfig pangocairo) \
        -o "$TMP/draw_trees" "$ROOT/dev/tools/draw_trees.cpp" \
        $OBJS $(pkg-config --libs sdl3 sdl3-ttf fontconfig pangocairo) -lm || exit 1
SDL_VIDEODRIVER=dummy "$TMP/draw_trees" "$1" "$2" "$OUT" "$PHASES" "$SIZE" || exit 1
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
        im = Image.open(f"treesharness-{k}-{p}.bmp").convert("RGB")
        im.save(f"treesharness-{k}-{p}.png")
        x, y = c * (tw + 6) + 3, r * (th + 20) + 16
        sheet.paste(im.resize((tw, th)), (x, y))
        d.text((x + 2, y - 14), f"trees:{k} @{p}ms", fill=(255, 255, 255))
out = f"sheet_trees_{first}_{last}.png"
sheet.save(out)
print(f"{sys.argv[0] if False else ''}{out}")
PY
echo "$OUT/sheet_trees_$1_$2.png"
