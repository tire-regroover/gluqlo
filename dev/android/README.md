# Android port

Working notes for the Android build of gluqlo L-Space. This branch (`android`) is the
Android fork; `l-space` stays the Linux/Windows/macOS line. The two share `src/`, so a
change here that is not Android-specific should be merged back.

## Status

Phase 1: a fullscreen app that runs the whole scene with the SDL_ttf date path. The
non-Latin date fallback (Pango/Cairo/Fontconfig/GLib) is compiled out on Android — the
NDK ships none of them. Localized dates fall back to the numeric `YYYY · MM · DD` form.

**The first APK build succeeded** (2026-12-16, arm64-v8a) and **ran on two real devices the
same day** — a phone and a tablet. The scene draws, so the APK-asset font path,
`SDL_GetPathInfo()` probing and GLES surface creation all work as reasoned, and the window
follows the display: portrait on the phone, landscape on the tablet. See "First build" and
"Device runs" below.

**Prerelease `v1.1.5-android` is out** (2026-12-16): the tested `app-debug.apk` is attached to
a GitHub prerelease whose target is the `android` branch. It is the first Android artifact
and the only one not built by `.github/workflows/release.yml` — that workflow has no Android
job, and the APK is debug-signed, so the release is sideload-only. Details in
`dev/notes/notes_v1.1.5-android.md`.

## Why it is a port, not a new build target

About 95% of the code is portable as-is: the backdrop, every sky and hill event, Life,
fractals, demoscene and ships are pure SDL3 renderer calls and math, and
`src/gfx_primitives.c` is our own primitive layer, so there is no third-party drawing
library to carry. Three things did not port:

1. **The date/locale stack.** `src/clock_render.c` is the only file with glib, Pango,
   Cairo and Fontconfig. Android has none of them, and bionic has no locale-switching
   libc: `setlocale(LC_TIME, "")` always returns `"C"`, so `strftime` would print English
   weekday names whatever the device locale is. Both are guarded with `#ifdef __ANDROID__`
   and the date falls back to numeric.
2. **Assets.** The executable lives in a read-only APK. POSIX `access()` cannot see
   bundled files, so `is_readable_file()` probes `SDL_GetPathInfo()` for relative paths
   on Android. SDL 3.4.22 resolves a relative path against internal storage and then the
   APK asset system, and SDL3_ttf 3.2.2 opens fonts through `SDL_IOFromFile`, so the
   bundled `.ttf` files load straight from the APK with no extraction step.
3. **Lifecycle and permissions.** No windowed mode, no X11 embedding
   (`XSCREENSAVER_WINDOW` is simply unused), and the screen must be held awake with
   `SDL_DisableScreenSaver()` — SDL does that only when asked, on every platform.

## Layout

    android/                     Gradle project (AGP 8.9.1, Gradle 8.12 wrapper)
      settings.gradle            includes :app
      build.gradle               Android Gradle Plugin classpath
      gradle.properties
      gradlew, gradlew.bat       vendored from SDL 3.4.22's android-project
      gradle/wrapper/            ditto
      app/
        build.gradle             ABI list, NDK version, asset sync, CMake wiring
        jni/CMakeLists.txt       builds SDL3 + SDL3_ttf from source, then the gluqlo root
        src/main/AndroidManifest.xml
        src/main/java/org/libsdl/app/*.java   vendored SDL 3.4.22 Java layer (12 files)
        src/main/java/com/tireregroover/gluqlo/GluqloActivity.java
        src/main/res/            strings, styles, launcher icons
    dev/android/                 this directory: scripts and notes
      setup_toolchain.sh         SDK, build-tools 35, platform android-35, NDK r27
      setup_deps.sh              clones SDL 3.4.22 + SDL3_ttf 3.2.2 with submodules
      build_apk.sh               gradlew assembleDebug
    .devcontainer/               Android codespace config (this branch only)
    CMakeLists.txt               shared: builds gluqlo on desktop, libmain.so on Android

`android/app/jni/SDL/` and `SDL_ttf/` are fetched, not committed — they are submodules of
submodules (freetype and harfbuzz are the libsdl-org forks). `dev/android/build/`,
`android/local.properties` and all Gradle output are gitignored because they are gigabytes
of build products. Unlike the rest of `dev/`, this scratch is generated, not hand-made.

## Building

The `.devcontainer` on this branch provisions everything: run

    dev/android/setup_toolchain.sh
    dev/android/setup_deps.sh
    dev/android/build_apk.sh

The first two run automatically as the codespace's `postCreateCommand`. `build_apk.sh`
defaults to `arm64-v8a`; pass `GLUQLO_ABIS=x86_64` for an emulator. Output is
`android/app/build/outputs/apk/debug/app-debug.apk`, signed with the universal debug key,
so it installs with

    adb install -r android/app/build/outputs/apk/debug/app-debug.apk

To see it run without hardware, install an AVD with `avdmanager` and start it under Xvfb;
the desktop toolchain in the container already has Xvfb.

## Design decisions

- **SDL3 and SDL3_ttf are built from source inside the Gradle native build**, not
  cross-compiled separately into a prefix. The NDK has no freetype or harfbuzz, so
  `SDLTTF_VENDORED=ON` uses SDL3_ttf's own copies. Both link statically, which is why
  `GluqloActivity.getLibraries()` returns only `main` — there is no `libSDL3.so` to load,
  and the default SDLActivity list would fail.
- **One `CMakeLists.txt` at the repository root** serves both worlds: desktop targets
  (`gluqlo` executable, pkg-config deps) and Android (`main` shared library, asset-relative
  font paths). The Makefile remains the desktop build; CMake exists so the NDK toolchain
  can drive the same source list. The desktop CMake path is verified; the Makefile is
  untouched.
- **The sources are compiled as C++** (`set_source_files_properties(... LANGUAGE CXX)`)
  exactly as the Makefile does with `-x c++`. They use `bool` and mixed declarations.
- **Fonts are copied into the asset tree at build time** by the `syncGluqloAssets` task
  rather than committed under `android/`, so there is one copy of each `.ttf`.
- **`fullscreen` is forced in `gluqlo.c` under `#ifdef __ANDROID__`**, and the window size
  is taken from `SDL_GetDisplayBounds()`. SDL uses the requested size only to pick an
  orientation hint and ignores `0x0`, which would leave the manifest orientation in place.

## Working from the Android codespace

Everything needed is on this branch; the desktop codespace is not involved. Open
`potential-giggle-pjr6j746r5j535vq` (or whichever it becomes) in the browser at
[github.com/codespaces](https://github.com/codespaces), and use its integrated terminal.

Provisioning is automatic: `.devcontainer/devcontainer.json` calls `dev/android/provision.sh`
as `postCreateCommand`, which installs the apt dependencies, takes ownership of the SDK
volume, then runs `setup_toolchain.sh` and `setup_deps.sh`. It is idempotent, so re-running
it by hand after a change is safe:

    dev/android/provision.sh

To build after editing sources, just:

    dev/android/build_apk.sh                    # arm64-v8a
    GLUQLO_ABIS=x86_64 dev/android/build_apk.sh # emulator
    tail -f /tmp/build.log                      # in a second terminal if you want to watch

The Gradle and CMake caches under `android/` persist between builds, so an incremental
rebuild of only gluqlo's own sources is fast; a clean rebuild of SDL3 plus the vendored
freetype and harfbuzz is the slow part (tens of minutes on 2 cores).

Nothing needs to be installed into the container image itself, so a container rebuild only
re-downloads the SDK if the named volume is deleted. The SDK volume is
`gluqlo-android-sdk` mounted at `/usr/local/android-sdk`.

## Build gotchas found so far

- **`BUILD_SHARED_LIBS`**: AGP sets it ON. SDL3_ttf then looks for `SDL3::SDL3-shared`,
  which does not exist because `SDL_SHARED` is forced OFF, and its configure dies at
  `find_package(SDL3)`. `app/jni/CMakeLists.txt` forces it OFF. This is the one flag that
  is not a `CACHE ... FORCE` — it must be set before `add_subdirectory(SDL_ttf)`, which
  copies it into `SDLTTF_BUILD_SHARED_LIBS`.
- **Position independence**: with everything static and the output a shared `libmain.so`,
  `CMAKE_POSITION_INDEPENDENT_CODE` must be ON globally.
- **SDK CMake**: AGP resolves `externalNativeBuild.cmake.version` inside the SDK and does
  not fall back to a `cmake` on `PATH`.
- **Volume ownership**: Docker mounts a named volume root-owned, so the codespace user
  cannot write the SDK directory until `provision.sh` chowns it.
- **Gradle version**: the wrapper is 8.12 and AGP 8.9.1, matching SDL 3.4.22's own
  template. Gradle 9 (what the container has on `PATH`) is not used — always go through
  `./gradlew`.

## First build (2026-12-16)

`dev/android/build_apk.sh` produced `android/app/build/outputs/apk/debug/app-debug.apk`:
3.6 MB, arm64-v8a, `lib/arm64-v8a/libmain.so` at 10.7 MB with SDL3, SDL3_ttf and the
vendored freetype/harfbuzz all linked in. `assets/` carries `Audiowide-Regular.ttf`,
`ChakraPetch-Bold.ttf` and `gluqlo.ttf`, synced by the `syncGluqloAssets` task.

Static checks against the built `.so` with the NDK's llvm binutils:

- `DT_NEEDED` is only `liblog`, `libm`, `libOpenSLES`, `libdl`, `libandroid`,
  `libGLESv1_CM`, `libGLESv2`, `libc` — no `libSDL3.so`, which is what the
  `getLibraries()` override needs.
- Zero undefined `SDL_*` / `TTF_*` symbols; `SDL_main` is exported (T); 67 `Java_`
  JNI exports for SDLActivity's layer.
- `aapt2 dump badging`: package `com.tireregroover.gluqlo`, minSdk 21, targetSdk 35,
  launchable activity `GluqloActivity` labelled "Gluqlo L-Space", touchscreen
  not-required, GLES 2 required.
- All 12 `org.libsdl.app` classes plus `GluqloActivity` are in the dex.

So the link is sound, and the first device run confirmed the runtime path that was only
reasoned from the SDL source: fonts open out of the APK, the asset probe works, and the
scene renders fullscreen.

## Device runs (2026-12-16)

The same `app-debug.apk` (3.6 MB, arm64-v8a, SHA-256 `a7ab10081c08ddcfe155826fe93fcde97778b2f7420cdf67651aed300f381c49`)
was installed on two devices:

| Device | Result |
| --- | --- |
| Phone | Runs fullscreen, **portrait** |
| Tablet | Runs fullscreen, **landscape** |

Orientation is therefore not locked: it follows the physical display, which is what the
manifest intends — no `android:screenOrientation`, so SDL picks its hint from the window
size taken from `SDL_GetDisplayBounds()`. For a wall clock this is the wrong default: a
phone held upright wastes the wide layout. Locking landscape in the manifest is the one-line
fix and is listed under "Not yet done".

Still unmeasured after both runs: whether the screen stays awake (`SDL_DisableScreenSaver()`
is called but its effect was not timed), heat after ten minutes of the 100 ms redraw loop,
battery drain, and how the numeric date reads on a device in a non-Latin locale.

## Installing on a device

The APK is debug-signed with the universal debug key, so it installs directly:

    adb install -r android/app/build/outputs/apk/debug/app-debug.apk

Watch the log while it starts — SDL prints a lot there, and a missing font or a failed
asset open shows up as a `gluqlo`/`SDL` line rather than a crash:

    adb logcat -s SDL:ver SDL_app:ver gluqlo:ver ActivityManager:I AndroidRuntime:E

To pull the APK out of the codespace to your own machine, `gh codespace ssh` does not
carry an scp transport; use `gh cs code`/the VS Code Remote explorer, or from the
codespace itself `python3 -m http.server` and download it. It is a build product and is
gitignored, so never commit it. The one exception is the prerelease: the tested APK is
uploaded as an asset of the `v1.1.5-android` GitHub release, which is still not a commit.

Orientation was settled by the two device runs in "Device runs" above: it follows the
display, portrait on a phone and landscape on a tablet. Screen sleep, heat and battery
remain to be measured.

## Not yet done

- Orientation is free, confirmed on two devices. A clock is most useful landscape-locked, so
  decide whether to add `android:screenOrientation="landscape"` to the activity and rebuild.
- Screen sleep, heat after ten minutes, and battery drain are still unmeasured. The redraw
  loop runs every 100 ms forever; nothing pauses it when the activity is backgrounded beyond
  SDL's own suspend, and there is no doze handling.
- The numeric date has not been checked on a device in a non-Latin locale.
- An Android job is not in `.github/workflows/release.yml`. `v1.1.5-android` was built and
  uploaded by hand from the codespace; the next Android release needs either the same manual
  route or an NDK job in CI.
- A release keystore does not exist. Every APK so far is debug-signed with the universal
  debug key, which is fine for sideloading but not for an app store or for upgrade-safe
  distribution.
- The codespace has no `/dev/kvm` and no `emulator` package, so an AVD there would run
  under pure software emulation. A real device is the cheap route and is now proven; an
  emulator is only worth setting up if devices stop being handy.
- Phase 2, the real port work: localized dates. Either JNI into `android.icu` for date
  formatting plus a system-font glyph path, or cross-compile the glib stack. The ICU route
  is the sane one.
- Back-merge: everything guarded with `#ifdef __ANDROID__` should be reviewed before
  merging into `l-space`, and the desktop build re-verified (`make` passes now).

## Codespace handoff

This branch carries `.devcontainer/`, so a codespace created from `android` gets the
Android toolchain; one from `l-space` gets whatever that branch has (currently none, so it
uses the default). The SDK lives in a named volume (`gluqlo-android-sdk` at
`/usr/local/android-sdk`) so it survives rebuilds — recreating a codespace loses
`/tmp`, which is where this container's toolchain was installed.

The working codespace is `potential-giggle-pjr6j746r5j535vq`. Two gotchas if it is driven
over `gh codespace ssh` from another codespace:

- `git-lfs` is not in this image, and the repo uses LFS, so the pre-push hook aborts every
  push. Fix once per rebuild: `sudo -n apt-get install -y git-lfs` then
  `git lfs update --force` (plain `git lfs install` refuses because the hook file exists).
- A non-interactive SSH command gets no `GITHUB_TOKEN` and no `gh` on `PATH`, so git auth
  fails with "could not read Username". Wrap remote commands in `bash -lc "..."`.
