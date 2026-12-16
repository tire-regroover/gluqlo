#!/usr/bin/env bash
# Build every release package that can be built from this machine.
#
# Built here:    linux-x86_64        (dev/build/build_linux.sh)
# Not built here: steamdeck-x86_64   needs an Ubuntu 22.04 build (older glibc); use CI
#                 windows-x86_64     needs the MSYS2 UCRT64 toolchain; use CI
#                 macos-arm64        needs macOS and Homebrew; use CI
#                 macos-x86_64       dropped: Homebrew no longer supports macOS Intel
# CI (.github/workflows/release.yml, started by hand) produces all four.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
"$ROOT/dev/build/build_linux.sh"

echo
echo "Not built by this script (see dev/build/README.md):"
echo "  steamdeck-x86_64, windows-x86_64, macos-arm64"
