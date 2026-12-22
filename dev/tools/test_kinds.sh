#!/usr/bin/env bash
# test_kinds.sh EFFECT [FIRST] [LAST] [SECONDS]
#
# Runs every kind of one effect (or FIRST..LAST) through the real binary on the virtual display,
# captures one frame per kind, and writes a labelled contact sheet. For every kind it reports:
#   REJECTED   the build refuses the kind number
#   CRASHED    the process exits with an error, or exits before its time is up
#   SANITIZER  a sanitizer reports an error (use BIN=... with a sanitizer build)
# A kind that runs for its full time and shows no error counts as ok.
#
# Any effect in `./gluqlo -effect list` works, including screen effects that have no kinds.
# Needs the virtual display (DISPLAY, default :90), xwd, xwdtopnm, pnmtopng and Pillow.
#
# Examples:
#   dev/tools/test_kinds.sh life                  every Life kind, 4 s each
#   dev/tools/test_kinds.sh fractal 30 55 6       fractal kinds 30-55, 6 s each
#   dev/tools/test_kinds.sh screen_fade           the one screen-fade effect
#   BIN=/tmp/gluqlo_asan/gluqlo dev/tools/test_kinds.sh life   the same, under sanitizers
#
# Output: OUT/EFFECT-KIND.png per kind, a log per kind, and OUT/sheet-EFFECT-FIRST-LAST.png.
# OUT defaults to /workspaces/gluqlo/dev/kindtest/kinds. Exit status is 1 if any kind failed.
set -u

EFFECT=${1:?usage: test_kinds.sh EFFECT [FIRST] [LAST] [SECONDS]}
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BIN=${BIN:-$ROOT/gluqlo}
DISP=${DISPLAY:-:90}
OUT=${OUT:-/workspaces/gluqlo/dev/kindtest/kinds}
SECS=${4:-4}
mkdir -p "$OUT"

[ -x "$BIN" ] || { echo "no binary at $BIN; run make first"; exit 2; }
LIST=$("$BIN" -effect list)
LINE=$(printf '%s\n' "$LIST" | grep -E "^$EFFECT( |\$)") || {
  echo "unknown effect: $EFFECT"; printf '%s\n' "$LIST"; exit 2; }
LAST_AVAIL=$(printf '%s\n' "$LINE" | sed -nE 's/.*kinds 0-([0-9]+).*/\1/p')
if [ -z "$LAST_AVAIL" ]; then
  NOKINDS=1; FIRST=0; LAST=0
else
  NOKINDS=0; FIRST=${2:-0}; LAST=${3:-$LAST_AVAIL}
fi

FAIL=0
COUNT=0
for ((k = FIRST; k <= LAST; k++)); do
  if [ "$NOKINDS" -eq 1 ]; then SPEC=$EFFECT; TAG=$EFFECT; else SPEC=$EFFECT:$k; TAG=$k; fi
  COUNT=$((COUNT + 1))
  LOG="$OUT/$EFFECT-$TAG.log"
  PNG="$OUT/$EFFECT-$TAG.png"
  rm -f "$PNG"

  DISPLAY=$DISP ASAN_OPTIONS=detect_leaks=0 timeout "$SECS" "$BIN" -effect "$SPEC" -seed 3 >"$LOG" 2>&1 &
  PID=$!
  # Grab the frame while the effect is well into its run, then let it finish.
  sleep $((SECS > 2 ? SECS - 1 : 1))
  DISPLAY=$DISP xwd -root -silent 2>/dev/null | xwdtopnm 2>/dev/null | pnmtopng >"$PNG" 2>/dev/null
  wait "$PID"
  RC=$?

  if grep -q "takes kinds from\|has no kinds" "$LOG"; then
    STATUS=REJECTED
  elif grep -q "runtime error\|AddressSanitizer" "$LOG"; then
    STATUS=SANITIZER
  elif [ "$RC" -ne 124 ] && [ "$RC" -ne 0 ]; then
    STATUS=CRASHED
  else
    STATUS=ok
  fi
  if [ "$STATUS" != ok ]; then
    FAIL=$((FAIL + 1))
    DETAIL=$(grep -m1 -E "takes a kind|has no kinds|runtime error|AddressSanitizer" "$LOG")
    echo "$STATUS  $SPEC  (exit $RC)  $DETAIL"
  fi
done

python3 - "$EFFECT" "$FIRST" "$LAST" "$OUT" "$NOKINDS" <<'PY'
import os, sys
from PIL import Image, ImageDraw
effect, first, last, out, nokinds = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), sys.argv[4], sys.argv[5] == "1"
tags = [effect] if nokinds else [str(k) for k in range(first, last + 1)]
tiles = []
for tag in tags:
    path = os.path.join(out, f"{effect}-{tag}.png")
    try:
        # the app window sits at (128, 16) on the 1280x800 virtual screen, 1024x768 in size
        im = Image.open(path).convert("RGB").crop((128, 16, 1152, 784)).resize((256, 192))
    except Exception:
        im = Image.new("RGB", (256, 192), (70, 0, 0))
    tiles.append((tag, im))
cols = min(len(tiles), 6 if len(tiles) > 12 else 4)
rows = (len(tiles) + cols - 1) // cols
sheet = Image.new("RGB", (cols * 260, rows * 216), (20, 20, 20))
draw = ImageDraw.Draw(sheet)
for i, (tag, im) in enumerate(tiles):
    x, y = (i % cols) * 260 + 2, (i // cols) * 216 + 2
    sheet.paste(im, (x, y + 16))
    draw.text((x + 2, y + 2), f"{effect} {tag}", fill=(255, 255, 255))
dest = os.path.join(out, f"sheet-{effect}-{first}-{last}.png")
sheet.save(dest)
print(dest)
PY

echo "checked $COUNT kind(s) of $EFFECT: $((COUNT - FAIL)) ok, $FAIL failed"
[ "$FAIL" -eq 0 ]
