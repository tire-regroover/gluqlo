#!/bin/bash
# Builds and runs the offscreen menu fling / back-button test.
# Needs no display: SDL_VIDEODRIVER=dummy. Uses the SDL3 headers vendored for
# the Android port and links the desktop SDL3/SDL3_ttf shared libraries.
# Exits non-zero on any failed assertion, so it chains: build && check.
set -e
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
OUT="$ROOT/dev/build"
mkdir -p "$OUT"

# Locate desktop SDL3 shared libraries: installed ones first, then the
# session-state copy used by earlier desktop package builds.
SDLIB=""
for d in /usr/local/lib /usr/lib/x86_64-linux-gnu \
         "$HOME"/.copilot/session-state/*/gluqlo-linux-x86_64/lib; do
  if [ -e "$d/libSDL3.so" ] && [ -e "$d/libSDL3_ttf.so" ]; then SDLIB="$d"; break; fi
done
if [ -z "$SDLIB" ]; then
  echo "no desktop libSDL3/libSDL3_ttf found; run dev/android/setup_deps.sh or install SDL3" >&2
  exit 2
fi

g++ -std=c++17 -O1 -Wall -I"$ROOT/src" \
    -I"$ROOT/android/app/jni/SDL/include" \
    -I"$ROOT/android/app/jni/SDL_ttf/include" \
    -DFONT="\"$ROOT/assets/gluqlo.ttf\"" \
    -DDATE_FONT_PRIMARY_PATH="\"$ROOT/assets/Audiowide-Regular.ttf\"" \
    -DDATE_FONT_PATH="\"$ROOT/assets/ChakraPetch-Bold.ttf\"" \
    -o "$OUT/test_menu_fling" "$ROOT/dev/tools/test_menu_fling.cpp" \
    "$ROOT/src/menu.c" "$ROOT/src/scene_core.c" "$ROOT/src/scene_gallery.c" \
    "$ROOT/src/life_gallery.c" "$ROOT/src/retro_gallery.c" "$ROOT/src/fish_gallery.c" \
    "$ROOT/src/fish_photo.c" "$ROOT/src/moon_gallery.c" "$ROOT/src/i18n.c" \
    "$ROOT/src/effect_info.c" \
    "$ROOT/src/gfx_primitives.c" "$ROOT/src/backdrop.c" "$ROOT/src/ships_battles.c" \
    "$ROOT/src/hill_events_01.c" "$ROOT/src/hill_events_02.c" \
    "$ROOT/src/sky_events_01.c" "$ROOT/src/sky_events_02.c" \
    "$ROOT/src/trees_2d.c" "$ROOT/src/trees_3d.c" "$ROOT/src/trees_gallery.c" \
    -L"$SDLIB" -Wl,-rpath,"$SDLIB" -lSDL3 -lSDL3_ttf -lm

SDL_VIDEODRIVER=dummy "$OUT/test_menu_fling"
