#!/usr/bin/env bash
# Build and package the Linux x86_64 release, following the Linux job in .github/workflows/release.yml.
#
# Output: downloads/l-space/gluqlo-linux-x86_64.tar.gz
#   gluqlo-linux-x86_64/
#     gluqlo              the program
#     run-gluqlo.sh       starts gluqlo with lib/ on the library path (used instead of patchelf)
#     lib/                SDL3 and SDL3_ttf shared libraries
#     assets/             fonts
#     README.md LICENSE
#
# Requires SDL3 and SDL3_ttf installed under the pkg-config path (see dev/build/README.md).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT"

name="gluqlo-${PACKAGE:-linux-x86_64}"
out_dir="${OUT_DIR:-$ROOT/downloads/l-space}"
stage="$(mktemp -d)"
trap 'rm -rf "$stage"' EXIT

echo "== make clean && make"
make clean >/dev/null
make

echo "== packaging $name"
mkdir -p "$stage/$name/assets" "$stage/$name/lib"
cp gluqlo "$stage/$name/"
cp assets/gluqlo.ttf assets/ChakraPetch-Bold.ttf assets/Audiowide-Regular.ttf \
   assets/ChakraPetch-OFL.txt assets/Audiowide-OFL.txt "$stage/$name/assets/"
cp README.md LICENSE "$stage/$name/"

sdl_libdir="$(pkg-config --variable=libdir sdl3)"
cp -L "$sdl_libdir"/libSDL3.so* "$sdl_libdir"/libSDL3_ttf.so* "$stage/$name/lib/"

cat > "$stage/$name/run-gluqlo.sh" <<'LAUNCHER'
#!/bin/sh
d="$(cd "$(dirname "$0")" && pwd)"
LD_LIBRARY_PATH="$d/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" exec "$d/gluqlo" "$@"
LAUNCHER
chmod +x "$stage/$name/run-gluqlo.sh"

mkdir -p "$out_dir"
tar -C "$stage" -czf "$out_dir/$name.tar.gz" "$name"
echo "== wrote $out_dir/$name.tar.gz"
