# Gluqlo L-Space

A flip clock that sits inside a night landscape. Things happen behind it while it keeps the time.

**This branch (`android`) is the Android fork** — a phone/tablet clock that fills the screen and never
sleeps. For the desktop build (Linux, macOS, Windows, XScreenSaver) use the
[`l-space`](https://github.com/tire-regroover/gluqlo/tree/l-space) branch, which is the default. The two
share `src/`, so a change here that is not Android-specific gets merged back. The preview captures
below are desktop captures of the same scene the Android app renders.

![Gluqlo L-Space: a rotating Menger sponge at 4:05 PM](assets/preview_menger.png)
*A rotating Menger sponge (`demoscene:31`), 4:05 PM.*

![Gluqlo L-Space: the kaleidoscope at 4:20 PM](assets/preview_kaleidoscope.png)
*The kaleidoscope (`demoscene:18`), 4:20 PM.*

![Gluqlo L-Space: the ancient hollow tree at 4:35 PM](assets/preview_trees_hollow.png)
*The ancient hollow tree (`trees:7`), 4:35 PM.*

![Gluqlo L-Space: the moonlit oak at 4:50 PM](assets/preview_trees_moonoak.png)
*The moonlit oak (`trees:0`), 4:50 PM.*

![Gluqlo L-Space: the clock over a Game of Life scene](assets/preview.png)
*Game of Life behind the cards: a tiled rule kind (kinds 86–96).*

![Gluqlo L-Space: the date in Japanese](assets/preview_japanese.png)
*The date in Japanese (`LC_TIME=ja_JP.UTF-8`) over the procedural-fire effect, drawn with the script fallback.*

![Gluqlo L-Space: the date in French](assets/preview_french.png)
*The date in French (`LC_TIME=fr_FR.UTF-8`) over the Maze rule (life:5), drawn with the bundled font.*

![Gluqlo L-Space: the date in Tibetan, with the stair walker](assets/preview_tibetan_stairs.png)
*The date in Tibetan (`LC_TIME=bo_CN.UTF-8`).*

![Gluqlo L-Space: the retro cinematic, the hero talking to a villager](assets/preview_faery.png)
*An Amiga RPG cinematic (`retro:2`).*

![Gluqlo L-Space: the menu](assets/preview_menu.png)
*Space menu.*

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

<<<<<<< HEAD
## Installing
=======
Run the focused menu and effect-catalogue checks with `make test`.

Install:
>>>>>>> origin/l-space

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

<<<<<<< HEAD
    return new String[] { "-ampm", "-effect", "life:26", "-seed", "3" };

## Downloads

Prebuilt Android APKs are attached to the
[releases page](https://github.com/tire-regroover/gluqlo/releases). Android is not in
`.github/workflows/release.yml` — that workflow builds only the desktop packages on `l-space` — so an
APK is built in the codespace and uploaded to its release by hand. Every Android release so far is
debug-signed and arm64-v8a only. The whole procedure is under **Cutting a release** below.
=======
Under Wayland, XScreenSaver is not yet fully compatible. Elsewhere you can run `gluqlo` directly.

Options: `-root` (fullscreen), `-window-id ID`, `-w WIDTH`, `-h HEIGHT`, `-r WxH`, `-s SCALE`, `-noflip`, `-ampm`,
`-leadingzero`,
`-anykeyclose`, `-noclock`, `-nodate`, `-show-info` (with `-no-info-desc`), `-info NAME[:KIND]`, `-seed N` and
`-effect LIST` (with `-pause SECONDS`, `-time SECONDS` and `-shuffle`). Every menu setting also has a
launch option, including the default forms `-window`, `-flip`, `-24h`, `-noleadingzero`, `-clock`,
`-date`, `-hide-info` and `-noshuffle`.
`-effect` takes `NAME:KIND` for one event, `NAME` for all of its kinds in turn, or a comma separated list with
ranges such as `retro:0-3,hill_event:5,300-302`; the events are shown in order and repeat, resting 4 seconds
between them unless `-pause` says otherwise. Run `gluqlo -help` for the full list.
Terminal diagnostics use red for errors and yellow for warnings; redirected output stays plain.
Set `NO_COLOR` to a nonempty value to disable colors.

Press Space, click, or tap to open the menu. Browse effects and kinds, play a selection or an effect list,
return to normal scheduling, and adjust the clock, display, and playback settings. Select **Apply settings**
to apply edits without starting an effect; playing a selection also applies them. Space or Escape closes the
menu. `-show-info` starts with the running event and kind information visible; the menu or the **i** key
toggles it, and the **d** key toggles the kind descriptions.
On a touch screen, swipe vertically to scroll, tap the large buttons to change values, and tap a value
to enter it manually. **Apply** and **Close** stay at the top while scrolling.
Choose an effect and select **Play all kinds** to cycle through its kinds without typing a list.
Use the −/+ buttons or left/right arrows for pause, time, seed, scale, and resolution presets; select
the value or press Enter to type a custom one. Time **default** means each effect uses its normal
duration. Kind −10/+10 buttons (or Shift+left/right) browse faster. **Add kind to list** and
**Add all kinds to list** build a playlist without typing; **Use random seed** clears a fixed seed.
Event numbers are zero-based, in the order shown by `-effect list`.
With `-anykeyclose`, the menu is disabled and keys or mouse movement retain their screensaver exit behavior.

The date follows your system's `LC_TIME` locale, and its text is converted to UTF-8. When the bundled Audiowide
has a glyph for every character, the date is drawn with it directly, using the font's own kerning. Otherwise the
date goes to PangoCairo with Fontconfig fallback, so other scripts still render; install the Noto core and CJK
font packages for broad coverage.

- With a `C` or `POSIX` locale, the date uses the long English weekday-and-month format.
- If neither the bundled font nor a fontconfig fallback can draw a locale, the date uses the language-independent
  `YYYY · MM · DD` format instead of showing missing-glyph boxes.
- Set `GLUQLO_DATE_FONT=/path/to/font.ttf` to override the primary date font.

### Testing effects

Use `gluqlo -effect list` to see the effects and kind ranges. Examples:

    gluqlo -effect fractal:23 -seed 3       # the dendrite Julia set (fractal)
    gluqlo -effect life:26 -seed 3          # the Pulsar seed
    gluqlo -effect hill_event:300 -seed 3   # the stair walker
    gluqlo -effect life -time 2 -pause 0    # every Life kind, 2 seconds each
    gluqlo -effect life,fractal -shuffle    # every Life and fractal kind, in a new random order each pass
    gluqlo -effect retro:0-3 -noclock -nodate   # the four retro scenes, bare

Scene effects scale to both windowed and fullscreen views.
The Conway Life gallery includes a classic Gosper glider gun (`life:20`) and an
original three-by-three Gosper gun bank (`life:21`).

## Downloads

See the [releases page](https://github.com/tire-regroover/gluqlo/releases/).

Prebuilt packages are listed below and kept in the repository:
>>>>>>> origin/l-space

## Cutting a release

There is no Android job in `.github/workflows/release.yml` — that workflow builds only the desktop
packages and runs on `l-space`. An Android release is a merge, a local build and a hand upload. The
eight steps below are the whole process; the traps in it are things that have actually gone wrong.

<<<<<<< HEAD
### 1. See what is coming

Work from the Android codespace (`gh codespace create --repo tire-regroover/gluqlo --branch android`;
this branch carries its own `.devcontainer`). Always dry-run the merge before doing it, so the conflict
list is known up front:

    git fetch origin --tags
    git branch --show-current                                # must say android
    git log --oneline refs/heads/android..origin/l-space     # what would come in
    git diff --name-only refs/heads/android...origin/l-space
    git merge-tree --write-tree --name-only refs/heads/android origin/l-space   # dry run; exit 1 = conflicts

Spell the branch `refs/heads/android`, not `android`: the repository has an `android/` directory, so the
bare name is ambiguous and `git diff` refuses it.

### 2. Merge

    git merge --no-ff origin/l-space

Never rebase: `android` is pushed and has its own history. Conflicts are almost always the shared
documents, because both branches prepend to the same changelog heading:

- `GLUQLO.md` §15 — keep both sides, this branch's Android entries first, then the desktop block.
- `README.md` — keep ours. The `l-space` side is desktop prose (XScreenSaver, package lists) that does
  not belong here.
- `dev/memories/repo/android-port.md` — keep ours if it is further along than the desktop copy.
- `Makefile` — a modify/delete conflict (`android` deleted it). Take the deletion.

### 3. Prune the desktop-only files that rode in

`android` purges every desktop-only path, and a merge silently undoes that for whatever `l-space`
touched. Check the incoming list and remove what cannot work here — anything that runs `make`, any
release package, any capture sheet:

    git rm -q  Makefile
    git rm -qrf dev/captures/<the dirs that came in>
    git rm -qf  dev/tools/<the draw_*.sh and .cpp harnesses that came in>
    git ls-files downloads | head                # must be empty

Before pruning anything under `dev/`, check whether `src/` includes it. `src/retro_gallery.c`
`#include`s `../dev/tools/cine_font_5x7.inc`, so that file is source, not a tool, and must survive:

    grep -rn '#include "\.\./dev/' src/

### 4. Wire new sources and bump the version

**This is the step a merge cannot do for you.** `l-space` has no `CMakeLists.txt` — it builds from the
`Makefile` — so when `l-space` adds a file under `src/`, the merge brings the file in and leaves
`GLUQLO_SOURCES` stale. The link then fails on `render_*_gallery()` and friends. After every merge that
adds a source:

    comm -3 <(grep -oE '[A-Za-z_0-9]+\.(c|cpp)' CMakeLists.txt | sort -u) \
            <(ls src | grep -E '\.(c|cpp)$' | sort -u)

Anything it reports must either be added to `GLUQLO_SOURCES` or be Android-only and reached through
`target_sources` under `if(ANDROID)` (`src/date_android.cpp` is the latter). Then in
`android/app/build.gradle`, raise `versionCode` — `adb install -r` refuses to upgrade over the same
code — and set `versionName` to match the tag.

### 5. Build clean, and verify

Always delete `app/build` for a release artifact. Incremental packaging has produced an APK with 3.5 MB
of orphan bytes: 20 valid entries, `unzip -t` clean, installs and runs perfectly, and double the download
size. Nothing but the byte count reveals it.

    rm -rf android/app/build && dev/android/build_apk.sh
    dev/android/check_apk.sh

`check_apk.sh` is read-only and checks the orphan bytes, the version fields, that SDL3 is static, that no
gallery symbol is undefined, that `SDL_main` is exported, and that the fonts are in the APK while the
desktop captures are not. It exits non-zero, so it chains: `build_apk.sh && check_apk.sh`. It also refuses
to pass vacuously — if its symbol pattern matches nothing in the *defined* list it reports FAIL, because a
check that cannot fail is worse than no check. Then compare the size against the previous release's asset
by eye — a real change moves it by kilobytes, the orphan bug doubles it.

### 6. Document, push, tag

`GLUQLO.md` is the contract: update its sections and add a dated changelog entry for the release. Then
push the branch before tagging, and tag the commit whose tree the APK was built from (a docs-only commit
on top is fine, and means the changelog entry describing the release exists at the tag):

    git add -A && git commit -m "Android: <what> [skip ci]"
    git push origin android
    git tag -a v0.0.3 -m "v0.0.3 <name> Android" && git push origin v0.0.3

`[skip ci]` matters: without it the desktop workflow would run on an Android tag and re-ship the desktop
packages from `l-space`. Never push to `l-space` from this branch, and never move a published tag unless
the release is being replaced.

### 7. Create the release and upload the APK

`gh` is not installed in the codespace, and the release is created after the tag exists, so use the REST
API. The upload host is **uploads.github.com**, not api.github.com — the api host 404s on assets. Naming
follows the desktop releases: the release is `<tag> <desktop name> Android`, the asset is
`gluqlo-<tag>-android-arm64-v8a-debug.apk`.

    REL=$(curl -s -X POST -H "Authorization: Bearer $GITHUB_TOKEN" \
      -H "Content-Type: application/json" \
      --data-binary @/tmp/release.json \
      https://api.github.com/repos/tire-regroover/gluqlo/releases | python3 -c 'import json,sys; print(json.load(sys.stdin)["id"])')

    curl -s -X POST -H "Authorization: Bearer $GITHUB_TOKEN" \
      -H "Content-Type: application/vnd.android.package-archive" \
      --data-binary @android/app/build/outputs/apk/debug/app-debug.apk \
      "https://uploads.github.com/repos/tire-regroover/gluqlo/releases/$REL/assets?name=gluqlo-v0.0.3-android-arm64-v8a-debug.apk"

`/tmp/release.json` holds `tag_name`, `name`, `body`, `draft`, `prerelease` and `target_commitish:
"android"`. The codespace `$GITHUB_TOKEN` can create releases, upload and delete assets, so an asset swap
needs no web UI. Say plainly in the notes whether the build has been run on a device — most releases here
have been, and one that has not should not read as though it has.

### 8. Prove the published bytes are the built bytes

    curl -sL -o /tmp/dl.apk \
      https://github.com/tire-regroover/gluqlo/releases/download/v0.0.3/gluqlo-v0.0.3-android-arm64-v8a-debug.apk
    cmp /tmp/dl.apk android/app/build/outputs/apk/debug/app-debug.apk && echo IDENTICAL

The deeper notes, including the SDL and JNI citations behind every decision above, are in
`dev/android/README.md`; `dev/memories/repo/android-port.md` is the short-form list of traps.
=======
The macOS Intel packages still in [`downloads/l-space/`](https://github.com/tire-regroover/gluqlo/tree/l-space/downloads/l-space) are from an earlier build; Intel Macs are no longer built.
>>>>>>> origin/l-space

## Repository layout

- `src/` – the program, shared with the desktop branch. `src/date_android.cpp` and `src/date_android.h`
  are the Android-only JNI bridge for the localized date.
- `android/` – the Gradle project: manifest, launcher icons, `GluqloActivity`/`GluqloDate`, the vendored
  `org.libsdl.app` Java layer, and `app/jni/` which builds SDL3 and SDL3_ttf from source
- `assets/` – the fonts and their OFL licences, `gluqlo.ttf`, `gluqlo.png` (the desktop icon), and the
  `preview*.png` captures used above. The fonts are copied into the APK asset tree at build time by the
  `syncGluqloAssets` Gradle task rather than committed twice.
- `dev/android/` – the Android build scripts (`provision.sh`, `setup_toolchain.sh`, `setup_deps.sh`,
  `build_apk.sh`, `check_apk.sh`) and the port's working notes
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
