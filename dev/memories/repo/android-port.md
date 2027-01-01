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
- SDL.h does NOT include SDL_main.h. `src/gluqlo.c` must include SDL_main.h under
  `__ANDROID__`; it renames `main` to the exported `SDL_main` symbol that SDLActivity
  resolves with `dlsym`. Without it, startup fails with “Couldn't find function SDL_main”.
  `dev/android/check_apk.sh` verifies the export.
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
ran on two real devices** — phone went portrait, tablet went landscape.

CORRECTION (learned in phase 2): that was NOT orientation "following the display". SDL had
LOCKED the activity to the requested window's aspect ratio. `setOrientationBis()`
(SDLActivity.java:1175) with no hint and a non-resizable window gives
`SENSOR_LANDSCAPE` if w>h else `SENSOR_PORTRAIT`. See the phase-2 section for the fix.

Still unmeasured: screen-stay-awake, heat after 10 min, battery drain.

## Phase 2 LANDED (2026-12-16) — localized dates, rotation, back, icon
`src/date_android.{h,cpp}` + `GluqloDate.java`, wired via `target_sources(main PRIVATE ...)`
(NOT GLUQLO_SOURCES, so desktop never sees jni.h) and `target_link_libraries(main PRIVATE
log jnigraphics)`. JNI handles come from `SDL_GetAndroidJNIEnv()`/`SDL_GetAndroidActivity()`
(SDL_system.h:326,351) — both return `void*`, so CAST them. No AttachCurrentThread needed:
gluqlo runs on SDL's "SDLThread", already attached.

Traps that cost real debugging time:
- `DateFormatSymbols.getWeekdays()` is ONE-based (weekdays[0] is a placeholder,
  Calendar.SUNDAY==1) while `getMonths()` is ZERO-based like tm_mon. Handle by array length.
- `Locale.getDefault(Category.FORMAT)` is API 24+, `Paint.hasGlyph` is API 23+ → guard for
  minSdk 21. `hasGlyph` has NO codepoint overload, only `hasGlyph(String)`.
- `Bitmap.Config.ARGB_8888` is bytes R,G,B,A (`ANDROID_BITMAP_FORMAT_RGBA_8888`) = 0xAABBGGRR
  as a LE uint32 — NOT the 0xAARRGGBB cairo word the desktop Pango path shifts. Read bytes
  individually. android.graphics writes PREMULTIPLIED alpha; un-premultiply with the same
  rounding as render_pango_layout_surface() or antialiased edges go dark.
- `GetStringUTFChars` is Modified UTF-8 (6 bytes/ astral cp). Long dates are BMP-only, but
  reject 4-byte lead bytes anyway so the caller falls back to numeric.
- Compose `%A, %d %B %Y` BY HAND from the names. `DateFormat.getDateInstance(FULL)` reorders
  to regional layout and would not match desktop. Pad digits in Java, not String.format, so
  no locale emits Arabic-Indic numerals.
- Use `java.text`, not `android.icu` (icu is API 24+, minSdk is 21). On Android java.text
  already delegates to ICU.
- Keep `date_font_covers_text()` FIRST in render_localized_date() so Latin locales stay on the
  bundled Audiowide path and remain pixel-identical to desktop.
- Everything fails soft → numeric date + `__android_log_print(ANDROID_LOG_WARN,"gluqlo",...)`.

Orientation fix needs TWO levers: `SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft
LandscapeRight Portrait PortraitUpsideDown")` BEFORE SDL_Init, AND
`SDL_PROP_WINDOW_CREATE_RESIZABLE_BOOLEAN = true`. setOrientationBis only promotes to
FULL_USER when resizable && both axes allowed. Resizable is harmless: the backend overwrites
window->w/h with the surface size and there are no decorations. Rotation relayout was already
wired — Android_SendResize posts SDL_EVENT_WINDOW_RESIZED (SDL_androidvideo.c:299) and
gluqlo's loop handles it. configChanges already lists orientation|screenSize.
Back: `SDL_HINT_ANDROID_TRAP_BACK_BUTTON=1` makes onBackPressed() return early (line 731) so
the key reaches SDL as SDLK_AC_BACK (AKEYCODE_BACK→SDL_SCANCODE_AC_BACK,
SDL_androidkeyboard.c:78); set done=true on it. SDLMain.run() calls finish() when SDL_main
returns (line 2181). Leave enableOnBackInvokedCallback=false.

Icon: `dev/tools/draw_icon_candidates.py` (cwd-independent; writes to
dev/captures/icon-candidates/, or with a key emits the 5 mipmap densities). PIL is NOT in the
image — `sudo -n apt-get install -y python3-pil`. Legacy icons MUST be opaque: ImageDraw
writes an RGBA fill literally (no blending), so translucent stars punch holes → draw through a
layer + alpha_composite; emit() asserts min alpha==255. Fit art in the 66dp/264px safe zone.
Only android:icon is set (no roundIcon, no anydpi-v26), so 5 PNGs are the whole story.

## Purge (2026-12-16): android branch is Android-only
680 desktop-only files deleted: Makefile, assets/gluqlo.{desktop,xml}, downloads/, dev/build/,
dev/kindtest/, dev/logs/, dev/design-sheets/, most dev/captures/, all dev/tools except
draw_icon_candidates.py. src/ untouched → back-merge to l-space is still src/ + CMakeLists.txt.
No `make` on this branch; verify with dev/android/build_apk.sh.

## Release v0.0.1-android-preview (2026-12-16)
Supersedes and DELETES the v1.1.5-android prerelease (tag + release + asset). The Android line
restarts at 0.0.1 because it is a new platform, not a continuation of the desktop sequence; the
tag now matches the APK's own versionName `0.0.1-android-preview`. APK sha256
a6013ca7581b014ab4bc7fd7171a35ab0d86867ddc378a9849a838148d06231d, 3.70 MB, arm64-v8a.
Key facts for future releases:
- `release.yml` has NO Android job. Do NOT `gh workflow run` on an android tag — it would
  rebuild/re-ship desktop packages from l-space. Build locally, upload the APK as an asset.
- Uploading from a codespace without `gh`: create the release with POST
  `/repos/{owner}/{repo}/releases`, then POST the bytes to the release's `upload_url`
  (host is **uploads.github.com**, NOT api.github.com — the api host 404s on assets) with
  `?name=<file>` and `Content-Type: application/vnd.android.package-archive`, using
  `$GITHUB_TOKEN`. The codespace token CAN write releases (verified: 422 already_exists,
  not 403) and CAN delete assets (`DELETE /repos/{o}/{r}/releases/assets/{id}` → 204), so an
  asset swap needs neither the web UI nor `gh` (which is absent from this codespace).

## Check the APK before uploading (2026-12-17)
`dev/android/check_apk.sh` does all of this; run it after every release build. It is read-only and
exits non-zero, so `build_apk.sh && check_apk.sh` chains. Why each check exists:
- **Orphan bytes.** Gradle incremental packaging emitted a 7,223,591-byte APK where the norm is
  ~3,700,000: 20 valid central-directory entries, `unzip -t` clean, installs and runs fine, but bytes
  62285..3582220 (a stranded copy of libmain.so's compressed payload) referenced by nothing. Size is
  the ONLY symptom. The script walks `PK\x03\x04` local headers and sums uncovered spans. Fix:
  `rm -rf android/app/build && dev/android/build_apk.sh`.
- **Vacuous checks.** The gallery-symbol pattern was first written anchored (`^render_...`), but src/
  is compiled as C++ so names are mangled `_Z20render_retro_galleryP…` — the anchored pattern matched
  nothing and the check passed silently. Never anchor a symbol pattern here; the script now FAILs if
  the pattern matches 0 DEFINED symbols. Match anywhere in the name.
- Also: DT_NEEDED has no libSDL3.so, 0 undefined SDL_/TTF_, SDL_main exported exactly once, JNI export
  count, fonts present, no preview_*.png in the APK (313 undefined syms total, so those zeros are real).

## Release v0.0.1b "Audiowide Blue" (2026-12-17)
Tag on af0f5c7 (the l-space merge): night-blue default backdrop, `src/backdrop.c` the only source
change. Asset gluqlo-v0.0.1b-android-arm64-v8a-debug.apk, 3,700,591 bytes, sha256
c7b9c48e4b9486302a4909b6ad02b1336571884b6217fdfdcb368b1f181baac5.

## Release v0.0.2 "An Adventurer is You Android" (2026-12-17)
APK built from dd3bb32 (83 l-space commits: the new `retro` effect, 3 kinds, kind 2 the Tambry
cinematic; bluer night sky; less-brown hills). Tag v0.0.2 = 0e187af, the docs-only commit above it.
Asset gluqlo-v0.0.2-android-arm64-v8a-debug.apk, 3,730,717 bytes, sha256
bff98aad477ec987a804d5d00dba5531eb3b0945c3c9fa09499832691f388e45, versionCode 2,
versionName 0.0.2-android. **Not device-tested.**
- **A new src/ file from l-space needs a manual GLUQLO_SOURCES entry.** l-space has no CMakeLists.txt
  (it builds from the Makefile), so a merge that adds a source leaves the Android list stale and the
  link undefined. After every merge:
  `comm -3 <(grep -oE '[A-Za-z_0-9]+\.(c|cpp)' CMakeLists.txt | sort -u) <(ls src | grep -E '\.(c|cpp)$' | sort -u)`
  (empty = all wired; date_android.cpp is legitimately reached via target_sources).
- **dev/tools/*.inc can be compiled in, not a tool.** src/retro_gallery.c #includes
  dev/tools/cine_font_5x7.inc, so it must survive the purge even though its sibling draw_retro.{sh,cpp}
  go. Check `grep -rn '#include "\.\./dev/' src/` before pruning dev/tools.

## Standing release rules
The full procedure lives in `README.md` §**Cutting a release** (8 steps, every command tested). The
non-negotiables:
- ALWAYS delete `android/app/build` before a release build, then run `dev/android/check_apk.sh`.
  Incremental rebuilds have rewritten libmain.so in place and left ~3.5 MB of dead bytes in the APK.
- Bump `versionCode` every release (v0.0.1 and v0.0.1b were both 1; `adb install -r` refuses to
  upgrade over the same code). Set `versionName` to match the tag.
- **versionName tracks l-space EXACTLY** (user rule 2027-01-01): latest l-space tag version, and
  if that already shipped as android, a letter suffix (1.3.1b, c, ...) — never an independent
  android patch number. Also bump the GLUQLO_VERSION fallback in src/gluqlo.h to the l-space
  version (the phone's About reads it; it sat at 1.3.0 through the 1.3.2 release).
- **NEVER take l-space's src/gluqlo.c wholesale in a merge** (regression 2027-01-01): l-space
  carries none of the android wiring — fullscreen force + display bounds, ORIENTATIONS and
  TRAP_BACK hints, AC_BACK quit, DisableScreenSaver, orientation arm/begin/pause/suspend/resume,
  SDL_WaitEventTimeout(16) animation loop. v1.3.0–v1.3.2-android shipped without them (menu lag,
  not fullscreen, back broken). shipit.sh now aborts if the markers are missing post-merge, and
  check_apk.sh §5 greps them as a release gate.
- After any merge that adds a src/ file, re-check `GLUQLO_SOURCES` in CMakeLists.txt — l-space has no
  CMakeLists.txt, so the merge will not update it and the link fails on undefined gallery symbols.
- Commit message on a code push needs `[skip ci]`; never push l-space from the android codespace;
  never start release.yml on an Android tag.
- Debug-signed only, arm64-v8a, sideload-only. No release keystore exists.
- Asset name: `gluqlo-<tag>-android-arm64-v8a-debug.apk`. Release title: `<tag> <name> Android`.

Next: device-run v0.0.2 (the `retro` effect and the date-line suppression have never been seen on a
phone), then a release keystore, then CI if Android releases stop being one-off.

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
