#!/usr/bin/env bash
# Build every release package that can be built from this machine.
#
# Built here:    linux-x86_64        (dev/build/build_linux.sh)
# Not built here: steamdeck-x86_64   needs an Ubuntu 22.04 build (older glibc); use CI
#                 windows-x86_64     needs the MSYS2 UCRT64 toolchain; use CI
#                 macos-x86_64/arm64 needs macOS and Homebrew; use CI
# CI (.github/workflows/release.yml) produces all five on push to l-space.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
"$ROOT/dev/build/build_linux.sh"

echo
echo "Not built by this script (see dev/build/README.md):"
echo "  steamdeck-x86_64, windows-x86_64, macos-x86_64, macos-arm64"
