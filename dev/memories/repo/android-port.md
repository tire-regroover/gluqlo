# Android port (branch `android`)

The Android fork lives on branch `android`; `l-space` is the Linux/Windows/macOS line.
Full handoff notes: `dev/android/README.md` in the repo (committed, so it survives a new
codespace). Build it with `dev/android/setup_toolchain.sh`, `setup_deps.sh`, `build_apk.sh`.

## Facts that cost time to learn
- SDL 3.4.22 `SDL_GetBasePath()` on Android is `./`; the `assets://` scheme is 3.6.0+.
  `SDL_IOFromFile` tries internal storage for a relative path, then the APK asset system.
  SDL3_ttf 3.2.2 opens fonts through `SDL_IOFromFile`, so bundled `.ttf` files load from
  the APK with no extraction.
- POSIX `access()` cannot see inside the APK. Probe with `SDL_GetPathInfo()` instead.
- SDL.h does NOT include SDL_main.h. On Android the header renames `main` to `SDL_main`
  and exports it (SDL_MAIN_EXPORTED) for SDLActivity's thread to call.
- SDL does not inhibit the screen blanker just because a window is fullscreen. Call
  `SDL_DisableScreenSaver()`. There is no `SDL_SuspendScreenSaver()`.
- `SDLActivity.setOrientationBis()` ignores w<=1 or h<=1, so pass real display bounds.
- Static SDL3 means no `libSDL3.so`: override `getLibraries()` to return only `main`.
- The NDK has no freetype/harfbuzz: use `SDLTTF_VENDORED=ON`. Its deps are git submodules
  of SDL3_ttf, so clone with `--recurse-submodules` (a release tarball lacks them).
- bionic `setlocale(LC_TIME, "")` always yields "C", so `strftime` cannot localize.
  Non-Latin dates need JNI into `android.icu` (phase 2).
- A bare `gluqlo` line in .gitignore swallowed the Java package dir
  `com/tireregroover/gluqlo`. Anchor build artifacts as `/gluqlo`.

## Codespace split
GitHub reads `.devcontainer/` from the branch a codespace is created from, so the
`android` branch carries its own config (SDK in a named volume, since /tmp is wiped on
rebuild) and `l-space` has none. Create with:
`gh codespace create --repo tire-regroover/gluqlo --branch android`

The android codespace is `potential-giggle-pjr6j746r5j535vq`. Drive it from the
l-space codespace with `gh codespace ssh -c potential-giggle-... -- '<cmd>'`.

## Phase 1 COMPLETE (2026-12-16)
`app-debug.apk` 3.6 MB, arm64-v8a, `lib/arm64-v8a/libmain.so` 10.7 MB (static SDL3
+ SDL3_ttf + vendored freetype/harfbuzz). Fonts in `assets/`: Audiowide-Regular,
ChakraPetch-Bold, gluqlo.ttf. **Built, installed and ran on a real device** — scene
draws fullscreen, so the APK-asset font path and SDL_GetPathInfo() probing work as
reasoned. Unrecorded: orientation lock, screensaver behaviour, non-Latin numeric date,
heat. Next: phase 2 localized dates via JNI into `android.icu`.

## Driving the android codespace over SSH
- Non-interactive `gh codespace ssh -- 'cmd'` has NO `GITHUB_TOKEN` and no `gh`
  binary. Wrap in `bash -lc "..."` to get the login env (token + PATH).
- The codespace credential helper needs that token, so plain-SSH `git push` fails
  with "could not read Username" unless wrapped in `bash -lc`.
- `git-lfs` was NOT installed there (the desktop image has it). The LFS pre-push
  hook then aborts the push. Fix: `sudo -n apt-get install -y git-lfs` then
  `git lfs update --force` (the hook file already existed, so plain `git lfs install`
  refuses).
- SDK lives at `/usr/local/android-sdk` on a named volume (`/dev/loop4`, 32G).
  NDK 27.2.12479018 and 28.2.13676358 both present; build pins 27.2.
- Java 21 (Microsoft OpenJDK) + gradle via sdkman.
