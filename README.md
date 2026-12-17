# Gluqlo L-Space

A flip clock that sits inside a night landscape. Things happen behind it while it keeps the time.

**This branch (`android`) is the Android fork** — a phone/tablet clock that fills the screen and never
sleeps. For the desktop build (Linux, macOS, Windows, XScreenSaver) use the
[`l-space`](https://github.com/tire-regroover/gluqlo/tree/l-space) branch, which is the default. The two
share `src/`, so a change here that is not Android-specific gets merged back. The preview captures
below are desktop captures of the same scene the Android app renders.

![Gluqlo L-Space: the clock over a Game of Life scene](assets/preview.png)
*Game of Life behind the cards: a tiled rule kind (kinds 86–96).*

![Gluqlo L-Space: the date in Japanese](assets/preview_japanese.png)
*The date in Japanese (`LC_TIME=ja_JP.UTF-8`) over the procedural-fire effect, drawn with the script fallback.*

![Gluqlo L-Space: the date in French](assets/preview_french.png)
*The date in French (`LC_TIME=fr_FR.UTF-8`) over the Maze rule (life:5), drawn with the bundled font.*

![Gluqlo L-Space: the date in Tibetan, with the stair walker](assets/preview_tibetan_stairs.png)
*The date in Tibetan (`LC_TIME=bo_CN.UTF-8`).*

![Gluqlo L-Space: the retro cinematic, the hero talking to a villager](assets/preview_faery.png)
*The Amiga-RPG cinematic (`retro:2`): you stop on the cobbled road to chat with a villager, framed as a game
screen with the parchment message box, verb buttons and date.*

L-Space is a fork of [Gluqlo](https://github.com/alexanderk23/gluqlo) by Alexander Kovalenko, an SDL remake of the
[Fliqlo screensaver](http://9031.com/goodies/#fliqlo). Gluqlo is itself based on
[noflipqlo](https://github.com/bhm/noflipqlo) (Now Open Flipqlo 2.0) by [Jacek Kuźniarski](https://github.com/bhm).
The flip cards and the flip animation are theirs. Everything behind and around the cards is new in this branch.
It is not affiliated with, or endorsed by, the upstream project.

## What L-Space adds


- A landscape behind the cards that changes with the seasons, the weather and the time of day.
- A stair walker on a hill that walks down a stairway on a timed schedule, plus the regular hill events.
- Demoscene effects, including classic effects and a line-art gallery.
- Fractals (Julia sets, Mandelbrot variants, Newton basins), scheduled as their own effect.
- Conway's Game of Life, including the Gosper guns, the famous Sir Robin knightship and Snark reflector, and seeds such as Pentadecathlon, a spaceship, Acorn and Pulsar.
- Rare sky events, hill events, battles, autumn leaves and cherry blossoms.

The full documentation of the scene is in `GLUQLO.md`: how it works, every effect, and the change
history. Its build and release sections describe the desktop line; the Android specifics are in
`dev/android/README.md`.

## Device support

- **Android 5.0 (API 21) and up**, targeted at API 35.
- **arm64-v8a** by default, which covers essentially every phone and tablet sold since 2016. Other ABIs
  are a build-time flag, not a runtime one.
- **OpenGL ES 2.0** is required — the floor for the SDL3 renderer.
- **A touchscreen is not required**, nor are a gamepad, Bluetooth or USB host, so the app installs on
  Android TV and on desktop-class devices.
- **One permission, `VIBRATE`**, inherited from SDL's own manifest. There is no network access and
  nothing is collected.

## Building

The short route is the codespace: this branch carries a `.devcontainer` that provisions the SDK, the NDK
and the SDL sources automatically, after which one script produces the APK.

    dev/android/provision.sh          # idempotent; runs automatically on codespace create
    dev/android/build_apk.sh          # arm64-v8a
    GLUQLO_ABIS=x86_64 dev/android/build_apk.sh   # for an emulator

Output is `android/app/build/outputs/apk/debug/app-debug.apk`. Without a codespace the same three steps
are `dev/android/setup_toolchain.sh`, `dev/android/setup_deps.sh` and `dev/android/build_apk.sh`.

Two things to know: always go through `./gradlew` — the project is Gradle 8.12 / AGP 8.9.1, and the
Gradle 9 on a container's `PATH` is not what it wants — and the first build is slow because SDL3,
SDL3_ttf and the vendored freetype and harfbuzz are compiled from source for the NDK. Incremental
rebuilds of gluqlo's own sources take seconds. `dev/android/README.md` has the details and the gotchas.

## Installing

The APK is signed with the universal Android debug key, so it installs directly with `adb`:

    adb install -r android/app/build/outputs/apk/debug/app-debug.apk

That also means it is **sideload-only**: there is no release keystore, so this build cannot go to the
Play Store and cannot be upgraded by a signed release that does.

## What is different from desktop

- **Localized dates come from the Android framework, not from Pango.** The NDK ships no
  Pango/Cairo/Fontconfig/GLib, and bionic has no locale-switching libc: `setlocale(LC_TIME, "")` always
  returns `"C"`, so `strftime` would print English weekday names whatever the device locale is. The
  weekday and month names are fetched through JNI from `java.text.DateFormatSymbols` for the device
  locale and composed into desktop's literal `%A, %d %B %Y` layout; the text is drawn by
  `android.graphics.Paint`, whose default typeface walks the system font fallback chain (Roboto, then
  Noto Sans CJK, Noto Sans Tibetan, …) exactly as Pango drives fontconfig on desktop, so no extra font
  has to be shipped or installed. Latin locales skip all of this and use the bundled Audiowide face
  through SDL_ttf with its own kerning, so they are pixel-identical to the desktop clock. If a script
  has no system glyph, or a JNI step fails, the date falls back to the language-independent
  `YYYY · MM · DD` form rather than drawing boxes. Implementation: `src/date_android.cpp` and
  `android/app/src/main/java/com/tireregroover/gluqlo/GluqloDate.java`.
- **Always fullscreen.** There is no windowed mode and no X11 window to embed in, so the SDL surface
  fills the activity and `fullscreen` is forced in `src/gluqlo.c`.
- **Orientation follows the device.** Rotating a phone or tablet re-lays-out the clock: the two cards
  sit side by side in landscape and stack vertically in portrait with the date below them.
- **The back button exits.** It is trapped out of the system so quitting unwinds the normal cleanup
  path instead of tearing down the activity underneath the render loop.
- **The screen is held awake** with `SDL_DisableScreenSaver()`. SDL does that only when asked, on every
  platform, and a clock that lets the display blank is useless.
- **Fonts load straight out of the APK.** They are bundled as assets and opened through SDL's IO layer,
  so there is no extraction step and nothing is written to storage at first run.

## Options

`GluqloActivity.getArguments()` currently passes `-ampm`, the 12-hour clock with an AM/PM badge; that
method is where to change what the app starts with. The options that mean something on Android:

- `-ampm` — 12-hour clock with an AM/PM badge (otherwise 24-hour).
- `-leadingzero` — always pad the hour to two digits.
- `-noflip` — change the time in one frame instead of animating the cards.
- `-effect NAME[:KIND]` — show only one scheduled effect, repeating. `-effect list` names them.
- `-sweep SECONDS` — with `-effect NAME`, show each of its kinds in turn, that many seconds each.
- `-seed N` — start the scenery at a fixed point instead of a random one, so a launch is reproducible.
- `-anykeyclose` — exit on any key press or mouse movement.

The windowing and screensaver options — `-root`, `-f`, `-w`, `-h`, `-r`, `-s`, `-window-id` and the
`XSCREENSAVER_WINDOW` environment variable — are still parsed but have no effect: the app is always
fullscreen on the device's own display.

Scene effects scale to both the landscape and portrait layouts. The Conway Life gallery includes a classic
Gosper glider gun (`life:20`) and an original three-by-three Gosper gun bank (`life:21`). The `retro` gallery
holds whole-screen classic-game homages; `retro:2` frames itself as a game screen, so the date line is hidden
while it runs and the clock cards stay.

To see one effect on the device, add the flags to `GluqloActivity.getArguments()`, rebuild and reinstall:

    return new String[] { "-ampm", "-effect", "life:26", "-seed", "3" };

## Downloads

Prebuilt Android APKs are attached to the
[releases page](https://github.com/tire-regroover/gluqlo/releases). Android is not in
`.github/workflows/release.yml` — that workflow builds only the desktop packages on `l-space` — so an
APK is built in the codespace and uploaded to its release by hand. Every Android release so far is
debug-signed and arm64-v8a only.

## Repository layout

- `src/` – the program, shared with the desktop branch. `src/date_android.cpp` and `src/date_android.h`
  are the Android-only JNI bridge for the localized date.
- `android/` – the Gradle project: manifest, launcher icons, `GluqloActivity`/`GluqloDate`, the vendored
  `org.libsdl.app` Java layer, and `app/jni/` which builds SDL3 and SDL3_ttf from source
- `assets/` – the fonts and their OFL licences, `gluqlo.ttf`, `gluqlo.png` (the desktop icon), and the
  `preview*.png` captures used above. The fonts are copied into the APK asset tree at build time by the
  `syncGluqloAssets` Gradle task rather than committed twice.
- `dev/android/` – the Android build scripts and the port's working notes
- `dev/tools/draw_icon_candidates.py` – generates the launcher icons from the clock's own card geometry
- `dev/notes/` – per-release notes
- `GLUQLO.md` – the full documentation of the scene and its effects

## Credits and licence

- Gluqlo © 2014 Alexander Kovalenko; noflipqlo © 2010–2012 Jacek Kuźniarski.
- SDL3 and SDL3_ttf are by the SDL project under the zlib licence, and are linked statically into
  `libmain.so` — there is no `libSDL3.so` in the APK. freetype and harfbuzz come from SDL3_ttf's own
  submodules and are vendored the same way. The `org.libsdl.app` Java layer is SDL's, unmodified.
- Audiowide is by Brian J. Bonislawsky and is licensed under the SIL Open Font License 1.1;
  see [assets/Audiowide-OFL.txt](./assets/Audiowide-OFL.txt). Chakra Petch is by The Chakra Petch Project
  Authors and is licensed under the same licence; see [assets/ChakraPetch-OFL.txt](./assets/ChakraPetch-OFL.txt).
- L-Space © 2026 tire-regroover, developed with AI assistance (GitHub Copilot: Claude, Gemini, GPT, DeepSeek,
  Qwen, Z.ai GLM, Brave). Directed and reviewed by tire-regroover.

Released under the ISC licence, the same as upstream. See `LICENSE`.


## Contributing

Desktop work goes to `l-space`, the default branch. Android work goes to `android`; the branches share
`src/`, so a change that is not Android-specific should be merged back, and anything guarded with
`#ifdef __ANDROID__` should be reviewed before it moves. There is no `make` on this branch — verify a
build with `dev/android/build_apk.sh` and, where the change touches rendering, on a real device.
