#!/bin/bash
# Headless probe for the staged intruder alert (no display needed).
# Verifies: USR1 red 3 min -> orange 3 min -> schedule restored; USR2 orange
# 3 min -> schedule; re-trigger restarts; menu play/reset release; alert kinds
# 5-8 never picked by the normal schedule. Takes ~9 real minutes (the stages
# run on the SDL tick clock, like the real app).
# All build intermediates stay inside the workspace (dev/build/), never /tmp.
ROOT=/workspaces/gluqlo
BUILD="$ROOT/dev/build/alert_probe"
mkdir -p "$BUILD"
make -s -C "$ROOT" -j4 || exit 1
# gluqlo.o holds the program's globals; link it with main renamed.
objcopy --redefine-sym main=gluqlo_main "$ROOT/src/gluqlo.o" "$BUILD/gluqlo_nomain.o" || exit 1
OBJS="$BUILD/gluqlo_nomain.o $(ls "$ROOT/src/"*.o | grep -v '/gluqlo\.o$')"
g++ -O1 -w $(pkg-config --cflags sdl3 sdl3-ttf fontconfig pangocairo) \
    -o "$BUILD/alert_probe" "$ROOT/dev/tools/alert_probe.cpp" \
    $OBJS $(pkg-config --libs sdl3 sdl3-ttf fontconfig pangocairo) -lm || exit 1
"$BUILD/alert_probe"