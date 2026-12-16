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

The android codespace is `potential-giggle-pjr6j746r5j535vq`. The user works in it
directly; do not build android there from the l-space codespace.

## Phase 1 COMPLETE (2026-12-16)
`app-debug.apk` 3.6 MB, arm64-v8a, `libmain.so` 10.7 MB (static SDL3 + SDL3_ttf +
vendored freetype/harfbuzz). Fonts in `assets/`: Audiowide-Regular, ChakraPetch-Bold,
gluqlo.ttf. Statically verified: DT_NEEDED has no libSDL3.so, 0 undefined SDL_/TTF_
symbols, SDL_main exported, 67 Java_ JNI exports, manifest OK. **Built, installed and
ran on two real devices** — phone goes portrait, tablet goes landscape, so orientation
follows the display and is NOT locked (no `android:screenOrientation` in the manifest).

Still unmeasured: screen-stay-awake, heat after 10 min, battery drain, numeric date in a
non-Latin locale.

## Prerelease v1.1.5-android (2026-12-16)
First Android GitHub release, tagged on `android` (not `l-space`), prerelease, target
`android`. APK sha256 a7ab10081c08ddcfe155826fe93fcde97778b2f7420cdf67651aed300f381c49.
Key facts for future releases:
- `release.yml` has NO Android job. Do NOT `gh workflow run` on an android tag — it would
  rebuild/re-ship desktop packages from l-space. Build locally, upload the APK as an asset.
- Uploading from a codespace without `gh`: POST the JSON body to
  `/repos/{owner}/{repo}/releases/{id}/assets?name=app-debug.apk` with
  `Content-Type: application/vnd.android.package-archive` using `$GITHUB_TOKEN`. The
  codespace token CAN write releases (verified: 422 already_exists, not 403).
- APK `versionName` is `0.0.1-android-preview` / versionCode 1, which does not match the
  tag. Reconcile before the next Android release.
- Debug-signed only; no release keystore exists. Sideload-only, no Play Store.

Next: phase 2, localized dates via JNI into `android.icu`.

## Driving the android codespace over SSH (only for inspection; user works there)
- Non-interactive `gh codespace ssh -- 'cmd'` has NO GITHUB_TOKEN and no `gh`. Wrap in
  `bash -lc "..."` or git auth fails with "could not read Username".
- `git-lfs` is absent from that image but the repo uses LFS, so pre-push aborts. Fix:
  `sudo -n apt-get install -y git-lfs` then `git lfs update --force` (plain
  `git lfs install` refuses; hook file already exists).
- SDK at `/usr/local/android-sdk` on named volume `/dev/loop4` (32G, 9.1G used).
  NDK 27.2.12479018 + 28.2.13676358; build pins 27.2. Java 21 via sdkman.
- No `/dev/kvm`, no `emulator` package → an AVD there is pure software emulation.
- NDK llvm binutils for static checks:
  `$ND/toolchains/llvm/prebuilt/linux-x86_64/bin/{llvm-readelf,llvm-nm}`;
  `aapt2 dump badging <apk>` under `/usr/local/android-sdk/build-tools/<ver>/`.
