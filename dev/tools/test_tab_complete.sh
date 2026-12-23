#!/bin/bash
# Build and run the headless Tab-completion probe (workspace-local build dir).
set -e
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
BUILD="$ROOT/dev/build/tab_complete"
mkdir -p "$BUILD"
CXXFLAGS="$(pkg-config --cflags sdl3 sdl3-ttf fontconfig pangocairo)"
LDFLAGS="$(pkg-config --libs sdl3 sdl3-ttf fontconfig pangocairo) -lm"
OBJS=$(ls "$ROOT"/src/*.o | grep -v -e gluqlo.o)
g++ -O2 -Wall $CXXFLAGS \
    -DFONT='"/usr/share/gluqlo/gluqlo.ttf"' \
    -DDATE_FONT_PATH='"/usr/share/gluqlo/ChakraPetch-Bold.ttf"' \
    -DDATE_FONT_PRIMARY_PATH='"/usr/share/gluqlo/Audiowide-Regular.ttf"' \
    -x c++ "$ROOT/dev/tools/test_tab_complete.cpp" -x none $OBJS $LDFLAGS \
    -o "$BUILD/test_tab_complete"
SDL_VIDEODRIVER=dummy "$BUILD/test_tab_complete"