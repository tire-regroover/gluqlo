#!/usr/bin/env bash
# Build the debug APK. Assumes setup_toolchain.sh and setup_deps.sh have run.
#
#   dev/android/build_apk.sh                 # arm64-v8a (most phones/tablets)
#   GLUQLO_ABIS=x86_64 dev/android/build_apk.sh   # for an emulator
#
# Output: android/app/build/outputs/apk/debug/app-debug.apk
# Install: adb install -r android/app/build/outputs/apk/debug/app-debug.apk
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
repo="$(cd "$here/../.." && pwd)"

SDK_ROOT="${ANDROID_SDK_ROOT:-/tmp/android-sdk}"
NDK_VERSION="${GLUQLO_NDK:-27.2.12479018}"
ABIS="${GLUQLO_ABIS:-arm64-v8a}"

if [ ! -d "$SDK_ROOT/ndk/$NDK_VERSION" ]; then
  echo "NDK $NDK_VERSION not found under $SDK_ROOT. Run dev/android/setup_toolchain.sh first." >&2
  exit 1
fi
if [ ! -d "$repo/android/app/jni/SDL" ]; then
  echo "SDL sources missing. Run dev/android/setup_deps.sh first." >&2
  exit 1
fi

# Gradle finds the SDK through local.properties (gitignored).
printf 'sdk.dir=%s\n' "$SDK_ROOT" > "$repo/android/local.properties"

cd "$repo/android"
./gradlew --no-daemon assembleDebug \
  -PgluqloAbis="$ABIS" \
  -PgluqloNdk="$NDK_VERSION" \
  "$@"

apk="app/build/outputs/apk/debug/app-debug.apk"
echo
echo "APK: $repo/android/$apk"
ls -lh "$apk"
