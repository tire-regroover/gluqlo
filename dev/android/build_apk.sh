#!/usr/bin/env bash
# Build the debug APK. Assumes dev/android/provision.sh has run.
#
#   dev/android/build_apk.sh                 # arm64-v8a (most phones/tablets)
#   GLUQLO_ABIS=x86_64 dev/android/build_apk.sh   # for an emulator
#
# Output: android/app/build/outputs/apk/debug/app-debug.apk
# Install: adb install -r android/app/build/outputs/apk/debug/app-debug.apk
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
repo="$(cd "$here/../.." && pwd)"

NDK_VERSION="${GLUQLO_NDK:-27.2.12479018}"
ABIS="${GLUQLO_ABIS:-arm64-v8a}"

# The devcontainer sets ANDROID_SDK_ROOT for VS Code terminals, but not in every
# non-interactive context (an SSH command, for example), so fall back to the known
# locations instead of assuming one.
SDK_ROOT="${ANDROID_SDK_ROOT:-${ANDROID_HOME:-}}"
if [ -z "$SDK_ROOT" ]; then
  for candidate in /usr/local/android-sdk "$HOME/android-sdk" /tmp/android-sdk; do
    if [ -d "$candidate/ndk/$NDK_VERSION" ]; then SDK_ROOT="$candidate"; break; fi
  done
fi
SDK_ROOT="${SDK_ROOT:-/usr/local/android-sdk}"

if [ ! -d "$SDK_ROOT/ndk/$NDK_VERSION" ]; then
  echo "NDK $NDK_VERSION not found under $SDK_ROOT." >&2
  echo "Run dev/android/provision.sh (or dev/android/setup_toolchain.sh) first." >&2
  exit 1
fi
echo "[build] SDK: $SDK_ROOT"
echo "[build] NDK: $NDK_VERSION"
echo "[build] ABIs: $ABIS"

# Gradle finds the SDK through local.properties (gitignored).
printf "sdk.dir=%s\n" "$SDK_ROOT" > "$repo/android/local.properties"

cd "$repo/android"
./gradlew --no-daemon assembleDebug \
  -PgluqloAbis="$ABIS" \
  -PgluqloNdk="$NDK_VERSION" \
  "$@"

apk="app/build/outputs/apk/debug/app-debug.apk"
echo
echo "APK: $repo/android/$apk"
ls -lh "$apk"
