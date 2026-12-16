# Building the release binaries

## Scripts

- `build_linux.sh`: runs `make clean && make`, then writes
  `downloads/l-space/gluqlo-linux-x86_64.tar.gz`. It follows the Linux job in
  `.github/workflows/release.yml`, except it uses a launcher script instead of
  `patchelf` (so it needs no root).
- `build_all.sh`: runs `build_linux.sh` and lists the packages it cannot build.

Run from anywhere:

    dev/build/build_all.sh

## Packages and where they come from

| Package                    | Built by                | Notes                                   |
|----------------------------|-------------------------|-----------------------------------------|
| linux-x86_64               | `build_linux.sh` or CI  | Local build uses this machine's glibc   |
| steamdeck-x86_64           | CI only                 | CI builds on Ubuntu 22.04 (older glibc) |
| windows-x86_64             | CI only                 | MSYS2 UCRT64 toolchain                  |
| macos-arm64                | CI only                 | Needs macOS and Homebrew                |

## Dependencies

SDL 3.4.22 and SDL_ttf 3.2.2 are what CI builds. This machine has SDL 3.4.20
and SDL_ttf 3.2.2 under `/usr/local`, so a local Linux build is close to, but
not exactly, the CI build. Install the rest with the list in
`.github/workflows/release.yml`.

## Caveats

- The CI workflow (`.github/workflows/release.yml`, started by hand) builds the four packages and
  commits them to `downloads/<ref>/` on `l-space`. A local build and a CI build will
  therefore both end up in `downloads/`.
- Only the Linux package can be rebuilt here. The Windows and macOS archives in
  `downloads/l-space/` are the last CI builds and are not affected by these scripts.
