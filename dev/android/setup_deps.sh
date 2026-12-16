#!/usr/bin/env bash
# Fetch SDL3 and SDL3_ttf into android/app/jni/ so the Gradle native build compiles them
# from source for the NDK.
#
# The versions match what the desktop CI builds (release.yml) and what the local Linux
# build uses, so the three platforms stay in step. SDL3_ttf's freetype and harfbuzz come
# from its own vendored submodules (the libsdl-org forks), which is why --recurse-submodules
# is required: the GitHub tarball for a tag does not include submodule contents.
#
# These trees are build inputs, not sources, and are gitignored.
set -euo pipefail

SDL_VERSION="release-3.4.22"
SDLTTF_VERSION="release-3.2.2"

here="$(cd "$(dirname "$0")" && pwd)"
jni="$here/../../android/app/jni"
mkdir -p "$jni"

clone() {
  local url="$1" ref="$2" dest="$3"
  if [ -d "$dest/.git" ]; then
    echo "Keeping $dest (already cloned)"
    return
  fi
  rm -rf "$dest"
  echo "Cloning $(basename "$dest") at $ref..."
  git clone --depth 1 --branch "$ref" --recurse-submodules --shallow-submodules \
    "$url" "$dest"
}

clone https://github.com/libsdl-org/SDL.git "$SDL_VERSION" "$jni/SDL"
clone https://github.com/libsdl-org/SDL_ttf.git "$SDLTTF_VERSION" "$jni/SDL_ttf"

echo
echo "Dependencies ready in android/app/jni/:"
du -sh "$jni/SDL" "$jni/SDL_ttf"
