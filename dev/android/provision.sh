#!/usr/bin/env bash
# Provision the Android codespace. Called from .devcontainer/devcontainer.json's
# postCreateCommand so the JSON stays a one-line call and the real logic lives in the
# repo, where it can be read, run by hand and fixed without touching devcontainer config.
#
# Safe to re-run: apt skips installed packages, setup_toolchain.sh relies on sdkmanager
# skipping installed packages, and setup_deps.sh keeps existing clones.
set -euo pipefail

SDK_ROOT="${ANDROID_SDK_ROOT:-/usr/local/android-sdk}"

echo "[provision] installing desktop build dependencies..."
export DEBIAN_FRONTEND=noninteractive
sudo apt-get update -qq
sudo apt-get install -y -qq \
  cmake ninja-build pkg-config git \
  libfontconfig-dev libpango1.0-dev libcairo2-dev libglib2.0-dev \
  libfreetype-dev libharfbuzz-dev patchelf xvfb rsync

# Docker creates a named-volume mount point owned by root, so the codespace user cannot
# write into it until it is chowned. Without this, setup_toolchain.sh fails with
# "mkdir: cannot create directory .../cmdline-tools: Permission denied".
echo "[provision] taking ownership of the SDK volume at $SDK_ROOT..."
sudo mkdir -p "$SDK_ROOT"
sudo chown -R "$(id -u):$(id -g)" "$SDK_ROOT"

echo "[provision] installing the Android SDK, NDK and CMake..."
dev/android/setup_toolchain.sh

echo "[provision] fetching SDL3 and SDL3_ttf sources..."
dev/android/setup_deps.sh

echo "[provision] done. Next: dev/android/build_apk.sh"
