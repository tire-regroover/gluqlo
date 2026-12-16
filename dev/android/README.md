# Android port

Working notes for the Android build of gluqlo L-Space. This branch (`android`) is the
Android fork; `l-space` stays the Linux/Windows/macOS line. The two share `src/`, so a
change here that is not Android-specific should be merged back.

## Status

Phase 1: a fullscreen app that runs the whole scene with the SDL_ttf date path. The
non-Latin date fallback (Pango/Cairo/Fontconfig/GLib) is compiled out on Android — the
NDK ships none of them. Localized dates fall back to the numeric `YYYY · MM · DD` form.

Nothing has been run on a device or emulator yet. The native build has not been verified
with the NDK; see "Not yet done" below.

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

## Not yet done

- The NDK build has not been run. Expect the first compile to surface warnings from the
  bionic toolchain and possibly a CMake issue in SDL3_ttf's vendored freetype.
- No device or emulator test. The asset-loading path is reasoned from the SDL 3.4.22
  source, not observed.
- Orientation: a clock is most useful landscape-locked, but the manifest leaves orientation
  to SDL's hint. Decide after seeing it run.
- Battery: the redraw loop runs every 100 ms forever. Nothing pauses it when the activity
  is backgrounded beyond SDL's own suspend, and there is no doze handling.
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
