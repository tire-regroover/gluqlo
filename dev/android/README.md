# Android port

Working notes for the Android build of gluqlo L-Space. This branch (`android`) is the
Android fork; `l-space` stays the Linux/Windows/macOS line. The two share `src/`, so a
change here that is not Android-specific should be merged back.

## Status

Phase 1 is done and phase 2 has landed. The app is a fullscreen clock that runs the whole scene, and
**localized long dates now work** — desktop's `%A, %d %B %Y` in the device's own language, with system
font fallback for non-Latin scripts — through JNI into `java.text` and `android.graphics` rather than
Pango. The numeric `YYYY · MM · DD` form is now only a fallback for a script the device cannot draw or
a JNI failure, not the default. Orientation follows the device and the back button exits. See
"Localized dates (phase 2)" below.

**The first APK build succeeded** (2026-12-16, arm64-v8a) and **ran on two real devices the same day** —
a phone and a tablet. The scene draws, so the APK-asset font path, `SDL_GetPathInfo()` probing and GLES
surface creation all work as reasoned. Those runs were portrait-on-phone and landscape-on-tablet, which
turned out to be SDL locking the activity to the requested window's aspect ratio.

**The phase-2 APK is device-verified** (2026-12-16, same phone and tablet): rotation re-lays out in both
directions, a non-Latin locale prints a real localized date, back exits cleanly, and the launcher icon
shows. See "Device runs" below. Still unmeasured: screen sleep, heat and battery drain.

**Prerelease `v1.1.5-android` is superseded.** It carried the phase-1 APK with the stock SDL icon and the
numeric-only date. The tag and its release are being removed and replaced by **`v0.0.1`**, which is the
phase-2 APK: localized dates, rotation, back-exits, and a real launcher icon. Details in
`dev/notes/notes_v0.0.1-android.md`.

## Why it is a port, not a new build target

About 95% of the code is portable as-is: the backdrop, every sky and hill event, Life,
fractals, demoscene and ships are pure SDL3 renderer calls and math, and
`src/gfx_primitives.c` is our own primitive layer, so there is no third-party drawing
library to carry. Three things did not port:

1. **The date/locale stack.** `src/clock_render.c` is the only file with glib, Pango,
   Cairo and Fontconfig. Android has none of them, and bionic has no locale-switching
   libc: `setlocale(LC_TIME, "")` always returns `"C"`, so `strftime` would print English
   weekday names whatever the device locale is. Both halves are now replaced by the Java
   framework through JNI — `java.text.DateFormatSymbols` for the names, `android.graphics.Paint`
   for the glyph fallback — so the localized date works. Only the Pango/Cairo/Fontconfig
   includes and helpers are `#ifdef`'d out; see "Localized dates (phase 2)".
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
        src/main/java/com/tireregroover/gluqlo/GluqloDate.java   localized-date helper (phase 2)
        src/main/res/            strings, styles, launcher icons
    src/date_android.{h,cpp}     JNI bridge for the localized date (Android target only)
    dev/android/                 this directory: scripts and notes
      setup_toolchain.sh         SDK, build-tools 35, platform android-35, NDK r27
      setup_deps.sh              clones SDL 3.4.22 + SDL3_ttf 3.2.2 with submodules
      build_apk.sh               gradlew assembleDebug
    dev/tools/draw_icon_candidates.py   generates the launcher icons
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
  font paths). The desktop Makefile was removed from this branch in the purge, so CMake is the
  only build here; the desktop line keeps its Makefile on `l-space`.
- **The sources are compiled as C++** (`set_source_files_properties(... LANGUAGE CXX)`)
  exactly as the Makefile does with `-x c++`. They use `bool` and mixed declarations.
- **Fonts are copied into the asset tree at build time** by the `syncGluqloAssets` task
  rather than committed under `android/`, so there is one copy of each `.ttf`.
- **`fullscreen` is forced in `gluqlo.c` under `#ifdef __ANDROID__`**, and the window size
  is taken from `SDL_GetDisplayBounds()`. The earlier note here that SDL "uses the requested
  size only to pick an orientation hint and ignores `0x0`" was wrong in a way that mattered:
  the requested size *is* what locks the orientation. See "Orientation and back" below.

## Localized dates (phase 2)

Desktop does two things Android's C toolchain cannot: name the weekday and month in the user's
language, and draw scripts the bundled faces have no glyphs for. The Java framework is the
platform equivalent of both, so `src/date_android.cpp` bridges to
`com.tireregroover.gluqlo.GluqloDate` through SDL's own JNI handles —
`SDL_GetAndroidJNIEnv()` and `SDL_GetAndroidActivity()` — with no thread attach needed, because
gluqlo runs on SDL's "SDLThread" which is already attached.

- **Formatting replaces `strftime`.** `java.text.DateFormatSymbols.getInstance(locale)` supplies
  the translated weekday and month names, and they are composed by hand into desktop's literal
  `%A, %d %B %Y` order. Deliberately *not* `DateFormat.getDateInstance(DateFormat.FULL)`, which
  would reorder to the region's own layout and stop matching desktop. `java.text` rather than
  `android.icu` because minSdk is 21 and `android.icu` is 24+; on Android `java.text` already
  delegates to ICU. Two traps found while writing this: `getWeekdays()` is **one-based**
  (`weekdays[0]` is an ignored placeholder, `Calendar.SUNDAY == 1`) while `getMonths()` is
  zero-based like `tm_mon`, and `Locale.getDefault(Locale.Category.FORMAT)` is API 24+, so both
  are handled by length test and version guard. The day and year are zero-padded in Java rather
  than via `String.format` so no locale converts them to Arabic-Indic digits — glibc's `%d` and
  `%Y` always print ASCII.
- **Glyph fallback replaces Pango + Fontconfig.** `android.graphics.Paint` is asked to draw the
  string; its default typeface walks the system fallback chain (Roboto, then Noto Sans CJK, Noto
  Sans Tibetan, …) exactly as Pango asks fontconfig for a face that covers the text, so no font
  is shipped or registered. The auto-shrink loop and the 55% floor are copied from
  `create_pango_date_layout()`, and `Paint.hasGlyph(String)` stands in for
  `pango_layout_get_unknown_glyphs_count() != 0` — note it takes the whole string, there is no
  codepoint overload in the SDK, and it is API 23+.
- **Pixel transfer.** The Bitmap is read with `AndroidBitmap_lockPixels` (hence `jnigraphics` in
  the CMake link list). `Bitmap.Config.ARGB_8888` is stored as the bytes **R,G,B,A** — the NDK
  calls it `ANDROID_BITMAP_FORMAT_RGBA_8888` — which is *not* the `0xAARRGGBB` word the desktop
  cairo path reads, so the pixels are taken byte by byte rather than by shifting a `Uint32`.
  android.graphics writes premultiplied alpha while SDL's ARGB8888 is straight alpha, so the
  components are un-premultiplied with the same rounding `render_pango_layout_surface()` uses;
  skipping that darkens every antialiased edge against the date outline.
- **Everything fails soft.** Any JNI problem returns false/NULL, the caller draws the numeric
  date, and the failure is logged to `gluqlo` in logcat. A localization bug is therefore a
  cosmetic downgrade, never a crash, which matters for an app that runs unattended for hours.
- **The Latin fast path is untouched.** `date_font_covers_text()` still runs first in
  `render_localized_date()`, so Latin locales keep using the bundled Audiowide face through
  SDL_ttf with its own kerning and are pixel-identical to desktop. Only the non-Latin branch
  changed. `date_android.cpp` is added with `target_sources(main PRIVATE ...)` rather than to
  `GLUQLO_SOURCES`, so the desktop build never sees `<jni.h>`.

## Orientation and back

Both were decided by reading SDL 3.4.22's Android backend rather than guessing, and both
mechanisms are in `SDLActivity.java`:

- **Why it never rotated.** `Android_CreateWindow()` calls
  `Android_JNI_SetOrientation(window->w, window->h, RESIZABLE, SDL_GetHint(SDL_HINT_ORIENTATIONS))`
  (`SDL_androidwindow.c:54`), and `setOrientationBis()` then does: with no hint and a **fixed**
  window it derives the lock from the requested aspect ratio — `w > h` gives
  `SCREEN_ORIENTATION_SENSOR_LANDSCAPE`, otherwise `SENSOR_PORTRAIT` (line 1175). gluqlo asked for
  the display bounds and was not resizable, so a phone locked portrait and a tablet locked
  landscape. That is exactly what the first two device runs showed, and it is why the earlier
  note in this file about `0x0` being ignored was misleading.
- **The fix is two levers, not one.** `SDL_HINT_ORIENTATIONS` must name *both* landscape and
  portrait axes, and it must be set **before `SDL_Init`** (its doc says so; it is read at window
  creation). But a full hint alone still does nothing for a fixed window — `setOrientationBis()`
  only promotes to `SCREEN_ORIENTATION_FULL_USER` when `resizable` is true (line 1172). So
  `SDL_PROP_WINDOW_CREATE_RESIZABLE_BOOLEAN` is forced true on Android. It is purely that lever:
  the backend overwrites `window->w/h` with the surface size at creation and there are no
  decorations to drag, so nothing about the window actually becomes user-resizable.
  `FULL_USER` also honours the user's own orientation lock, which is the correct behaviour for a
  clock.
- **Rotation relayout was already wired.** `Android_SendResize()` posts
  `SDL_EVENT_WINDOW_RESIZED` (`SDL_androidvideo.c:299`), and gluqlo's loop already relayouts on
  that event, so no rendering change was needed. `configChanges` already lists
  `orientation|screenSize|screenLayout|smallestScreenSize`, so the activity is not recreated.
- **Back exits through the native loop, not the activity.** `SDL_androidkeyboard.c:78` maps
  `AKEYCODE_BACK` to `SDL_SCANCODE_AC_BACK`, so the key can reach SDL — but by default
  `SDLActivity.onBackPressed()` calls `super.onBackPressed()` and tears down the activity from the
  Java thread while `SDL_main()` is still rendering. Setting
  `SDL_HINT_ANDROID_TRAP_BACK_BUTTON` makes `onBackPressed()` return early (line 731), the key
  arrives as `SDLK_AC_BACK`, and gluqlo sets its `done` flag on it. Cleanup then runs normally and
  `SDLMain.run()` calls `finish()` once `SDL_main()` returns (line 2181). `enableOnBackInvokedCallback`
  stays false: the predictive-back API would need an `OnBackInvokedCallback` registration for no
  benefit in a fullscreen app.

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

## Phase 2 build (2026-12-16)

Same scripts, now with `src/date_android.cpp`, `GluqloDate.java`, the orientation and back hints
in `gluqlo.c`, and the new launcher icons. `libjnigraphics` joins `DT_NEEDED` for the Bitmap read.
Static checks on the rebuilt APK:

- `classes2.dex` contains `GluqloDate`, `formatLongDate`, `renderDate`, `DateFormatSymbols` and
  `hasGlyph`; the JNI descriptors match what `cache_jni()` looks up — `(IIII)Ljava/lang/String;`
  and `(Ljava/lang/String;IFI)Landroid/graphics/Bitmap;`.
- `libmain.so` carries the bridge's log strings (`GluqloDate.formatLongDate() threw; ...`) and the
  two hint names `SDL_ORIENTATIONS` and `SDL_ANDROID_TRAP_BACK_BUTTON`, plus the four-axis
  orientation value. Still zero undefined `SDL_*`/`TTF_*` and 67 `Java_` exports.
- The xxxhdpi `ic_launcher.png` inside the APK is byte-identical to the generated art and fully
  opaque (min alpha 255).
- `apksigner verify` passes on schemes v1 and v2; `zipalign -c 4` is clean.

One trap worth recording: an **incremental** rebuild produced a 6.9 MB APK whose central directory
accounted for only 3.5 MB — 3.49 MB of dead NUL padding where the previous `libmain.so` had been
rewritten in place. It still verified and aligned, but for a release artifact `./gradlew clean`
first; the clean build is 3.70 MB with the expected 4 KB signing block. (AGP's `clean` does not
remove `app/.cxx`, so the expensive native objects survive and the rebuild is still fast.)

None of this proves the runtime. The JNI path, the Paint fallback for a given locale, rotation and
back all need a device.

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
and battery drain. The non-Latin date was covered by the phase-2 run below.

### Phase 2 run (2026-12-16, same two devices)

The device-verified build: `app-debug.apk` 3.70 MB, SHA-256
`a6013ca7581b014ab4bc7fd7171a35ab0d86867ddc378a9849a838148d06231d` — the artifact attached
to the `v0.0.1` release, so the released APK is the tested one.

| Behaviour | Result |
| --- | --- |
| Rotation | Re-lays out in both directions on both devices: cards side by side in landscape, stacked with the date below in portrait. The aspect-ratio lock seen in the phase-1 runs is gone. |
| Localized date | A non-Latin locale really prints the translated long date; the `java.text` + `Paint` JNI path and the system-font fallback work on hardware. |
| Back button | Exits through the native cleanup path — no black frame, no zombie activity. |
| Launcher icon | The generated icon displays in the launcher. |

That closes the "reasoned from the SDL source" gap for every phase-2 item. What a two-device
run still does not prove: locales whose system font has no glyphs for the script (the numeric
fallback path), API 21–22 devices (`Paint.hasGlyph()` is skipped there), Android TV, and any
ABI other than arm64-v8a.

## Installing on a device

The APK is debug-signed with the universal debug key, so it installs directly:

    adb install -r android/app/build/outputs/apk/debug/app-debug.apk

Watch the log while it starts — SDL prints a lot there, and a missing font or a failed
asset open shows up as a `gluqlo`/`SDL` line rather than a crash:

    adb logcat -s SDL:ver SDL_app:ver gluqlo:ver ActivityManager:I AndroidRuntime:E

To pull the APK out of the codespace to your own machine, `gh codespace ssh` does not
carry an scp transport; use `gh cs code`/the VS Code Remote explorer, or from the
codespace itself `python3 -m http.server` and download it. It is a build product and is
gitignored, so never commit it. The one exception is a release: the tested APK is
uploaded as an asset of the `v0.0.1` GitHub release, which is still not a commit.

Orientation is now unlocked deliberately (see "Orientation and back"), and the phase-2 run above
confirms it on both devices. Screen sleep, heat and battery remain to be measured.

## Launcher icon

The stock SDL icon from the phase-1 scaffold is replaced. `dev/tools/draw_icon_candidates.py`
draws the candidates and, given a key, writes the chosen one as the five legacy densities:

    python3 dev/tools/draw_icon_candidates.py          # contact sheet -> dev/captures/icon-candidates/icon-sheet.png
    python3 dev/tools/draw_icon_candidates.py B        # emit into android/app/src/main/res/

The cards are built from the real geometry in `src/clock_render.c` — radius `card * 0.0952`,
border `#383e4c` at alpha 232, fill `#141722` at alpha 190, digits from `assets/gluqlo.ttf` at
`card / 1.06`, the opaque `#07090f` divider with its `#3c475d` highlight — over a night sky, so
the icon is the app rather than a generic clock face. Candidate B (two cards, stars, horizon
glow) was chosen for staying legible at 36 px inside a circle mask.

Two things the tool enforces, both learned the hard way:

- **Art must fit the 66 dp safe zone** of the 108 dp adaptive canvas (264 px of 432), because
  launchers crop with their own mask. The pair uses a 105 px card, the single-card candidates
  180 px.
- **Legacy icons must be fully opaque.** `ImageDraw` writes an RGBA fill *literally* rather than
  blending, so drawing a translucent star onto an opaque image punches a transparent hole and the
  launcher composites the icon over white. Stars go through a layer and `alpha_composite`;
  `emit()` refuses any icon whose minimum alpha is below 255 rather than writing it silently.

Only `android:icon` is set in the manifest — there is no `roundIcon` and no adaptive
`mipmap-anydpi-v26` — so these five PNGs are the whole story. Adaptive icons are a possible
improvement, not a requirement.

## Not yet done

- **Screen sleep, heat and battery are still unmeasured.** The redraw loop runs every 100 ms forever
  (`AMBIENT_FRAME_INTERVAL` in `src/gluqlo.c`); nothing pauses it when the activity is backgrounded
  beyond SDL's own suspend, and there is no doze handling. `SDL_DisableScreenSaver()` is called but
  its effect was never timed. The phase-2 devices run covered behaviour, not endurance.
- **No long-run device soak.** Both device runs were short. Ten-plus minutes of the 100 ms loop on a
  phone is the measurement that would tell whether the port is fit to be left on as a wall clock.
- `Paint.hasGlyph()` is skipped below API 23, so a very old device can in principle draw tofu for
  a script the bundled face lacks. Unlikely to matter in practice; worth knowing.
- An Android job is not in `.github/workflows/release.yml`. Every Android APK is built in the
  codespace and uploaded by hand. The route is now documented — `README.md` §**Cutting a release**,
  with the artifact checks in `dev/android/check_apk.sh` — so what is left is an NDK job in CI, if
  Android releases stop being one-off.
- A release keystore does not exist. Every APK so far is debug-signed with the universal debug
  key, which is fine for sideloading but not for an app store or for upgrade-safe distribution.
- `versionCode` rose to 2 and `versionName` to `0.0.2-android` for v0.0.2, so the two agree with the
  tag and `adb install -r` upgrades over v0.0.1b. Bump `versionCode` on every release after this.
- **v0.0.2 has not been run on a device.** It is the v0.0.1b build plus the `retro` effect and the
  bluer sky, and `retro:2` in particular wants a real screen — the date line is suppressed while it
  runs, which is shared-code behaviour never exercised on a phone or tablet.
- Adaptive icons (`mipmap-anydpi-v26` with a foreground/background pair, plus a monochrome layer
  for themed icons) would let the launcher mask the art properly and support Android 13 theming.
  The legacy PNGs work but are cropped by the launcher rather than composed.
- The codespace has no `/dev/kvm` and no `emulator` package, so an AVD there would run
  under pure software emulation. A real device is the cheap route and is now proven; an
  emulator is only worth setting up if devices stop being handy.
- Back-merge: everything guarded with `#ifdef __ANDROID__` should be reviewed before
  merging into `l-space`, and the desktop build re-verified there. Note this branch no longer has
  a Makefile or `downloads/` — the purge removed every desktop-only file — so a back-merge is
  `src/` and `CMakeLists.txt` only.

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
