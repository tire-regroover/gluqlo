#!/usr/bin/env bash
# Install the Android SDK command-line tools, build-tools, platform and NDK.
#
# Everything lands outside the repository by default (the SDK is ~2.5 GB and must not be
# committed). Set ANDROID_SDK_ROOT to change the location; the .devcontainer on this
# branch points it at a persistent volume.
#
# Idempotent: already-installed packages are skipped by sdkmanager.
set -euo pipefail

SDK_ROOT="${ANDROID_SDK_ROOT:-/tmp/android-sdk}"
CMDLINE_VERSION="13114758"          # commandlinetools-linux r13
BUILD_TOOLS="35.0.0"
PLATFORM="android-35"
CMAKE_VERSION="3.22.1"              # must match externalNativeBuild.cmake.version in
                                    # android/app/build.gradle
NDK_VERSION="${GLUQLO_NDK:-27.2.12479018}"   # matches ndkVersion in app/build.gradle

echo "Android SDK root: $SDK_ROOT"
mkdir -p "$SDK_ROOT"

if [ ! -x "$SDK_ROOT/cmdline-tools/latest/bin/sdkmanager" ]; then
  echo "Downloading command-line tools..."
  tmp="$(mktemp -d)"
  curl -sSL -o "$tmp/tools.zip" \
    "https://dl.google.com/android/repository/commandlinetools-linux-${CMDLINE_VERSION}_latest.zip"
  mkdir -p "$SDK_ROOT/cmdline-tools"
  unzip -q "$tmp/tools.zip" -d "$SDK_ROOT/cmdline-tools"
  mv "$SDK_ROOT/cmdline-tools/cmdline-tools" "$SDK_ROOT/cmdline-tools/latest"
  rm -rf "$tmp"
fi

sdkmanager="$SDK_ROOT/cmdline-tools/latest/bin/sdkmanager"

echo "Accepting licences..."
yes 2>/dev/null | "$sdkmanager" --sdk_root="$SDK_ROOT" --licenses >/dev/null || true

echo "Installing platform-tools, build-tools;$BUILD_TOOLS, platforms;$PLATFORM, cmake, ndk;$NDK_VERSION..."
# cmake is required, not optional: AGP resolves the version named by
# externalNativeBuild.cmake.version inside the SDK and does not fall back to a cmake on
# PATH, so without it the native build fails with "CMake ... not found".
"$sdkmanager" --sdk_root="$SDK_ROOT" \
  "platform-tools" \
  "build-tools;$BUILD_TOOLS" \
  "platforms;$PLATFORM" \
  "cmake;$CMAKE_VERSION" \
  "ndk;$NDK_VERSION"

cat <<EOF

Toolchain ready.

  ANDROID_SDK_ROOT=$SDK_ROOT
  NDK: $SDK_ROOT/ndk/$NDK_VERSION

Next: dev/android/setup_deps.sh, then dev/android/build_apk.sh
EOF
