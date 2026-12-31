## Gluqlo L-Space: the complete guide

This is the single reference for L-Space. It covers what the program is, how to build and run it, how it is
organised, every effect and every kind, how releases are made, and the change history.

## Contents

1. [Overview](#1-overview)
2. [Building, installing and running](#2-building-installing-and-running)
3. [How it works](#3-how-it-works)
4. [Effect catalogue and scheduling](#4-effect-catalogue-and-scheduling)
<!-- COUNTS:START -->
5. [Demoscene (58 kinds) and fractals (56 kinds)](#5-demoscene)
6. [Conway's Game of Life (579 kinds)](#6-conways-game-of-life)
<!-- COUNTS:END -->
7. [Hill events and the stair walker](#7-hill-events-and-the-stair-walker)
8. [Rare sky events](#8-rare-sky-events)
9. [Battles and ships](#9-battles-and-ships)
10. [Atmosphere, foreground, long scene, world jump, alien weather and screen fade](#10-atmosphere-foreground-long-scene-world-jump-alien-weather-and-screen-fade)
11. [Season and weather](#11-season-and-weather)
12. [Typography and the clock](#12-typography-and-the-clock)
13. [Development](#13-development)
14. [Build, release and repository workflow](#14-build-release-and-repository-workflow)
15. [Change history](#15-change-history)
16. [Known issues and open items](#16-known-issues-and-open-items)

---

## 1. Overview

[Back to contents](#contents)

L-Space is a flip clock that sits inside a night landscape. Behind the clock, things happen.

L-Space is a fork of [Gluqlo](https://github.com/alexanderk23/gluqlo) by Alexander Kovalenko, an SDL remake of
the [Fliqlo screensaver](http://9031.com/goodies/#fliqlo). Gluqlo is based on
[noflipqlo](https://github.com/bhm/noflipqlo) by Jacek Kuźniarski. The flip cards and flip animation come from
those projects. Everything behind and around the cards is new in this branch. It is not affiliated with, or
endorsed by, the upstream project.

### How L-Space was built

L-Space is directed and reviewed by tire-regroover, who designs the scenes, judges every capture and decides
what ships. The code itself is written with AI coding agents working inside the editor: GitHub Copilot driving
Claude, Gemini, GPT, Kimi, DeepSeek, Qwen and Brave, each taking its turn at the keyboard. The workflow is the same
throughout — tire-regroover describes what a scene should look like, the agent writes and renders it offscreen,
and the captures are reviewed before anything is committed. The AI credits in [README.md](README.md#credits-and-licence)
carry the same list.

---

## 2. Building, installing and running

[Back to contents](#contents)

*Related:* [section 13](#13-development) · [section 14](#14-build-release-and-repository-workflow)

### Requirements

- SDL3 and SDL3_ttf (CI builds SDL 3.4.22 and SDL_ttf 3.2.2)
- Fontconfig
- PangoCairo, for script shaping and font fallback
- XScreenSaver, optional, for X11 screensaver use

### Build

    sudo apt-get install build-essential pkg-config libsdl3-dev libsdl3-ttf-dev \
        libfontconfig-dev libpango1.0-dev fonts-noto-core fonts-noto-cjk
    make

Install system-wide with `sudo make install`. Distribution notes (Arch, openSUSE) are in `README.md`.

### Run

    ./gluqlo -w 1024 -h 768                windowed (12-hour AM/PM clock is the default)
    ./gluqlo -24h                          24-hour clock instead
    ./gluqlo -root                         fullscreen (for XScreenSaver)
    ./gluqlo -effect list                  list effect names and kind ranges
                                           (for every kind's name, use -info NAME below)
    ./gluqlo retro:12                      the -effect flag is optional: a bare list works
                                           (gluqlo list lists the effects too)
    ./gluqlo -effect NAME:KIND             show one kind only, for its default duration with a
                                           4 s pause before it repeats
    ./gluqlo -effect NAME                  every kind of NAME in turn
    ./gluqlo -effect retro:0-3,hill_event:5,300-302
                                           a list: NAME[:KINDS] pieces, KINDS = N, A-B, A- or
                                           all; a piece starting with a digit adds kinds to the
                                           effect before it. Shown in order, then repeated
    ./gluqlo -effect LIST -pause SECONDS   rest SECONDS between events (default 4)
    ./gluqlo -effect LIST -time SECONDS    cut each event off after SECONDS
    ./gluqlo -effect LIST -shuffle         a new random order on every pass of the list
                                           (reproducible with -seed)
    ./gluqlo -noclock -nodate              hide the clock cards and the date
    ./gluqlo -show-info                    show running event and kind information,
                                           plus the next queued event and its countdown
    ./gluqlo -show-info -no-info-desc      ...without the kind descriptions
    ./gluqlo -show-info -no-info-next      ...without the next queued event
    ./gluqlo -info NAME[:KIND]             print an effect's kind names and descriptions,
                                           then exit (the menu's kind detail, on the terminal);
                                           without a kind, EVERY kind is listed — this is how
                                           you enumerate them, e.g. -info life (kinds 0-578)
    ./gluqlo -seed N                       reproducible start point (-seed random clears it)
    ./gluqlo -lang fr                      everything in French: UI text AND dates
                                           (default: the system locale)
    ./gluqlo -version                      print the version and exit (git builds show
                                           e.g. 1.2.8-11-g609009b between releases)
    ./gluqlo -help                         the version and every option

Other options: `-noflip`, `-leadingzero`, `-s SCALE`, `-r WxH` (the same as `-w` and `-h` together),
`-anykeyclose`, `-window-id ID`. Every menu setting also has a launch option, including the
positive/default forms: `-window`, `-flip`, `-ampm`, `-noleadingzero`, `-clock`, `-date`, `-hide-info`,
`-noshuffle`. `-pause`, `-time` and `-shuffle` are accepted without `-effect` (like the menu, they
stay inert until a sequence is played); `-time 0` means each effect's normal duration.
Bad options exit with status 1.

**Languages.** All UI text — menu, help, errors, info overlay and the retro scenes' narration — is
decoupled from the code into translation catalogues (`translations/*.po`, compiled to `.mo`).
English is built in as the fallback; French ships as the first translation (Montréal register:
*tu* in the narration, gritty Gotham, classy UI). The language follows the system locale
(`LC_ALL`, `LC_MESSAGES`, `LANGUAGE`, `LANG`, in that order); `-lang LANG` overrides the WHOLE
locale — the UI catalogue plus `LC_TIME`/`LC_CTYPE`, so every date line (the clock's date and the
retro bars' dates) switches language with the text. A bare code tries the common UTF-8 forms and
the language's home region (`fr` → `fr_FR.UTF-8`); if the host has no matching locale generated,
the UI still switches and a warning says the date keeps its previous language. `GLUQLO_LANG=fr`
overrides the catalogue only, leaving the system date locale alone. The `.mo` reader is built into the binary — no gettext
needed at runtime, and `make` works without gettext too (the compiled catalogues are committed;
install `gettext` only to rebuild a `.po` after editing it). Catalogues are searched in
`GLUQLO_LOCALEDIR`, the system install dirs, and `translations/` next to the executable or the
working directory; a requested language with no catalogue warns on stderr and falls back to
English. The retro scenes' 5×7 pixel font carries the French accents (26 added glyphs), and the
same face ships as a standalone TrueType font, `assets/LSpaceCine5x7.ttf` ("L-Space Cine 5x7"),
and the retro scenes render from it: the font bytes are EMBEDDED in the binary
(`src/cine_ttf_data.inc`, regenerated by `make` when the TTF changes), opened at 7 pt / an explicit
72 dpi with hinting off (one font pixel = one screen pixel), each glyph rasterized once and
thresholded back into row bytes. The original bitmap tables are the test oracle: `make test`
compares every glyph of the embedded font against them, so a drifted font fails the build. The clock's date
line follows the system's `LC_TIME` locale, which must be generated on the host (e.g. `fr_FR.UTF-8`
in `/etc/locale.gen` on Arch) — without it the date falls back to the numeric format with a warning.
Errors and warnings are colored on supported terminals, but not when stderr is redirected,
`TERM=dumb`, or `NO_COLOR` is set to a nonempty value.

What's-new flags (in `-help`, the man page, and tab completion like every other flag):

    ./gluqlo -unreleased                   play only the kinds added since the last release
                                           (rare_sky / hill_event / fish / retro kind ranges past
                                           the shipped counts); on a released copy with nothing
                                           new it exits with an error (status 1), never playback
    ./gluqlo -new                          play the scenes new AND updated since the last release:
                                           the -unreleased kind ranges plus CHANGED_KINDS_SINCE_RELEASE
                                           (src/gluqlo.h), both maintained as work lands and cleared
                                           when a release ships — derived from the release markers,
                                           not a hand-curated reel. Right after a release (nothing
                                           new/changed yet) it falls back to that release's novelties
                                           (the *_PREV_NEW_KINDS markers). Currently: life:97-126 new
                                           (the 30 curated Conway patterns)

Both accept the usual `-pause`, `-time`, `-shuffle` and `-seed` modifiers.

**Remote intruder alert (SIGUSR1 / SIGUSR2).** A running gluqlo switches to an intruder alert
within ~0.1 s of receiving either signal and **slams it on at full strength**: no fade-in, the
event queue is cleared and nothing else shows — no pause, no fade-out. The alert is **timed, in
three-minute stages**: a red alert (SIGUSR1) shows the red console for 3 minutes, then steps down
to the yellow alert for 3 more minutes, then returns to whatever was showing before the signal;
a yellow alert (SIGUSR2) shows yellow for 3 minutes and returns to the schedule directly.
Another signal during an alert restarts the whole sequence from t=0 (and can escalate yellow back
to red). A menu play or reset releases it early. The 50 s script loops inside each stage. The
signal also hides the info overlay (**i** brings it back); the clock cards stay
— the time ticking calmly over the alarm is the frightening part. **The alert kinds (5–8) are
never part of the normal schedule** — they fire only on a signal or an explicit menu play /
`-effect` item. Two severity levels, ready
to wire into a security system — motion at the fence = yellow, actual break-in = red:

    ssh you@clockbox 'pkill -USR1 -x gluqlo'    red alert    (retro:5, INTRUDERS DETECTED)
    ssh you@clockbox 'pkill -USR2 -x gluqlo'    yellow alert (retro:6, INTRUDER ALERT, lower level)

The handler only records which signal arrived; the clock timer forwards it to the main loop,
which starts the one-item sequence exactly like a menu Play. Works in normal scheduling and
during any `-effect` list; the menu, if open, closes. While any alert kind (5–8) shows, the
backdrop's orange sunset wash is suppressed — a security alert must not go warm and cosy — but
all other sky effects (rain, snow, stars, battles, rare sky events) keep running over it.

Space, a mouse click or a screen tap opens the menu. The header shows the app version beside the
GLUQLO title (the same string `-version` prints). Browse the effect and kind catalogue, edit an
effect list, and play a selection or return to normal scheduling. The menu also edits clock, display
and playback settings; choose **Apply settings** to apply them without starting an effect — the
Apply button flashes bright green for a moment so the press visibly landed. Space or
Escape closes the menu. `-show-info` starts the event information overlay, which can also be toggled
in the menu (**Info**) or with the **i** key at any time; the kind descriptions toggle in the menu
(**Info descriptions**) or with the **d** key (or start with `-no-info-desc`), and the
next-queued-event field toggles in the menu (**Info next event**) or with the **q** key
(or start with `-no-info-next`). The overlay's **Next** box names the next main scene the schedule
has already decided on — every slot's outcome is fixed by its slot number, so the next run and its
kind are known ahead of time — with a countdown; it is exactly the scene the Right arrow steps to.
Sky events and battles layer over a scene and never appear here. In a forced `-effect` list it names
the next item of the list.
**Esc** or **x** quits the application (**q** no longer quits). `-anykeyclose` disables the menu and
retains its key and mouse-motion exit behavior.

**Keyboard shortcuts.** Every menu toggle also has a direct key, shown as a `[key]` hint on its
row, and it applies immediately — no Apply needed. The same keys work on the clock with the menu
closed:

| Key | Setting | Key | Setting |
| --- | --- | --- | --- |
| **s** | Shuffle | **c** | Clock |
| **f** | Fullscreen | **t** | Date |
| **a** | AM/PM | **i** | Info overlay |
| **z** | Leading zero | **d** | Info descriptions |
| **l** | Flip animation | **q** | Info next event |

The **t** key also overrides the retro scenes' automatic date hiding: the framed game screens
hide the date line by default, but once you press **t** your choice wins — toggle it on and the
date shows even during a retro scene, toggle it off and it stays hidden everywhere.

Action keys work while the menu is open: **p** play selected kind, **k** play all kinds,
**e** play list, **n** normal scheduled mode, **b** previous scene, **g** next scene.
**Left** and **Right** on the clock (menu closed) step to the previous / next item in a forced
`-effect` list, preserving its shuffle order and wrapping across pass boundaries. Without a forced
list they step through the normal schedule. Each jump lands at the scene's start with its normal
fades, and stepping again continues from there. The tour never lands on an intruder alert (those
are signal-only) and never interrupts one. In the menu, Left/Right keep their value-editing role;
use the **Previous scene** / **Next scene** rows (or **b** / **g**) instead.

Effect metadata is generated from
these tables with `python3 dev/tools/gen_effect_info.py`; `--check` verifies it against the build.
On touch screens, swipe vertically to scroll, tap buttons to change values, or tap a value to enter it.
**Apply** and **Close** remain at the top while scrolling.
Select **Play all kinds** beneath the effect selector to cycle through the selected effect's kinds.
Pause, time, seed, scale and resolution have −/+ controls and left/right keyboard shortcuts;
click a value or press Enter to edit it precisely. Time **default** uses each effect's normal
duration. The **Custom time/pause** toggle (off by default) decides whether the Pause and Time
boxes are used at all: off, Apply and the Play buttons give every scene its own default length
with the standard 4 s pause, and the boxes show what will be used (**4** / **default**); on, your
numbers apply. Editing or stepping either box turns the toggle on automatically, and turning it
off leaves your typed values untouched for later. Launching with `-pause`/`-time` starts with it
on. The kind controls also have −10/+10 buttons and Shift+left/right shortcuts. Use
**Add kind to list** or **Add all kinds to list** to build a playlist, and **Use random seed**
to clear a fixed seed. The header's **Apply** button applies settings without scrolling.

Examples:

    ./gluqlo -effect fractal:23 -seed 3       the dendrite Julia set
    ./gluqlo -effect life:26 -seed 3           the Pulsar seed
    ./gluqlo -effect hill_event:300 -seed 3    the stair walker
    ./gluqlo -effect stair_walk -seed 3        the stair walker on its timed schedule

---

## 3. How it works

[Back to contents](#contents)

*Related:* [section 4](#4-effect-catalogue-and-scheduling) · [section 11](#11-season-and-weather) · [section 12](#12-typography-and-the-clock)

- The clock is two flip cards drawn with SDL3 and SDL_gfx. `render_digits` does the flip, `render_clock` drives
  each frame, and a minute change runs a 260 ms flip.
- `render_backdrop` builds a cached base (sky, nebula, clouds, and three ridge layers) and then draws the dynamic
  layers every frame.
- Draw order in `render_backdrop`:
  1. Season and weather tint.
  2. Atmosphere, demoscene, weather, alien weather and world jump.
  3. Sun, stars and birds. The birds are four background flocks of ten, flying left to right in formation (see below).
  4. Fleet battle, background battle, flyby, dogfight, rare sky, long scene, hill event and stair walk.
  5. Autumn leaves, cherry blossoms, rain, snow and the warm overlay.
- In `render_clock`, after the cards: card-local rain and snow, the foreground event and the screen fade.
- Background flocks (`render_backdrop` in `src/backdrop.c`): four flocks of ten birds each cross the sky from left to
  right, wrapping at the screen edge. Each flock is a V-shaped formation with its lead bird on the right, drifts up and
  down slightly, and flaps on its own rhythm. The flocks start at different points along the route, so they don't
  arrive together.

### Scheduled effects

Each scheduled effect is an `EffectSpec` in `src/scene_core.c`: name, cycle, gate, duration, fades, group,
priority and an optional `accept` predicate. Effects are pure functions of scene time (`scene_time()`, SDL ticks
plus a per-launch offset):

1. Pick a slot with `ticks / cycle`.
2. Hash the slot into a seed.
3. Gate on `seed % N`: a slot runs only when the result is 0, so a gate of N means about one slot in N.
   A gate of 0 means every slot runs.
4. Run the `accept` predicate if there is one.
5. Fade in and out over the window.

There is no state. Each launch starts at a different point in the season, weather and effect schedule
(`scene_offset`). `-seed N` makes that reproducible, and `-effect` starts at slot 0.

**Groups and priority.** Effects in the same group never overlap. A lower-priority effect skips its whole
slot if a higher-priority effect of the same group runs during it.

- `GROUP_TAKEOVER`: world jump and stair walk (priority 0), then alien weather (1), then long scene (2), then
  atmosphere, demoscene, life, retro and trees (3), then hill event (4). A lower number wins.
- `GROUP_SKY`: fleet battle, then background battle, then rare sky, then dogfight, then battle flyby.

**Accept predicates.** `rare_sky_accept`, `atmosphere_accept`, `demoscene_accept`, `life_accept` and
`retro_accept` and `trees_accept` make quiet slots genuinely empty, so they do not block other effects.
`retro_accept` also rejects the intruder-alert kinds (5–8) outright: they are signal-only and never scheduled.

---

## 4. Effect catalogue and scheduling

[Back to contents](#contents)

*Related:* [section 5](#5-demoscene) · [section 6](#6-conways-game-of-life) · [section 7](#7-hill-events-and-the-stair-walker) · [section 8](#8-rare-sky-events) · [section 9](#9-battles-and-ships) · [section 10](#10-atmosphere-foreground-long-scene-world-jump-alien-weather-and-screen-fade)

### Schedule of every effect

Times are in seconds. The duration is the base length; some effects add a random jitter on top, or run longer
(noted below).

| Effect | Cycle | Gate | Base duration | Group | Priority | Notes |
| --- | ---: | ---: | ---: | --- | ---: | --- |
| `alien_weather` | 300 | 1 in 4 | 52 | takeover | 1 | Alien particle weather |
| `world_jump` | 360 | 1 in 5 | 7.8 | takeover | 0 | Short scene transitions |
| `long_scene` | 210 | 1 in 5 | 72 | takeover | 2 | Six long scenes, plus the hill garden |
| `atmosphere` | 90 | every slot | 6.5 | takeover | 3 | Aurora, flash, eclipse, solar flare |
| `demoscene` | 90 | every slot | 6.5 | takeover | 3 | Runs 28–32 s, see [section 5](#5-demoscene) |
| `fractal` | 90 | every slot | 6.5 | takeover | 3 | Runs 28–32 s, see [section 5](#5-demoscene) |
| `life` | 90 | every slot | per kind | takeover | 3 | Seed patterns run 18–90 s (400 generations at their own speed, so slow oscillators complete their cycles); rule kinds and tiled copies keep 18–24 s. See [section 6](#6-conways-game-of-life) |
| `retro` | 300 | every slot | per kind | takeover | 3 | Scripted scenes with their own lengths; alert kinds 5–8 never scheduled, see [section 6a](#6a-retro-game-scenes) |
| `trees` | 300 | every slot | 60 | takeover | 3 | Ten whole-screen tree scenes, see [section 6b](#6b-tree-scenes) |
| `fish` | 300 | every slot | per kind | takeover | 3 | Twenty-five whole-screen sea scenes, see [section 6c](#6c-fish-scenes) |
| `moon` | 300 | every slot | per kind | takeover | 3 | Twelve whole-screen moon scenes, see [section 6d](#6d-moon-scenes) |
| `stair_walk` | 2400 (40 min) | every slot | 50 | takeover | 0 | Timed walker, see [section 7](#7-hill-events-and-the-stair-walker) |
| `hill_event` | 120 | 1 in 2 | 36 | takeover | 4 | Runs 30 s or more, see [section 7](#7-hill-events-and-the-stair-walker) |
| `fleet_battle` | 240 | 1 in 6 | 60 | sky | 0 | Six scenarios, see [section 9](#9-battles-and-ships) |
| `background_battle` | 90 | 1 in 9 | 32 | sky | 1 | Five scenarios, see [section 9](#9-battles-and-ships) |
| `rare_sky` | 48 | 1 in 3 | 4.2 | sky | 2 | Short sky events, see [section 8](#8-rare-sky-events) |
| `dogfight` | 75 | 1 in 4 | 18 | sky | 3 | Six scenarios, see [section 9](#9-battles-and-ships) |
| `battle_flyby` | 60 | 1 in 6 | 14 | sky | 4 | Six scenarios, see [section 9](#9-battles-and-ships) |
| `foreground` | 180 | 1 in 2 | 6.5 | none | 0 | Drifting particles over the clock |
| `screen_fade` | 300 | 1 in 4 | 12 | none | 0 | Fades the whole screen |

The rare-sky fractal torus runs 28–31 s instead of 4.2 s, and demoscene kinds run 28–32 s, through
`effect_base_duration()`. Retro kinds carry their own scripted lengths through `retro_kind_duration_ms()` —
40 s for the two reference scenes, 90 s for the later scenes — with no jitter on top.

### Family weights: big galleries don't swallow the clock

The main-scene slot picks a **family by weight first**, then a kind uniformly inside it
(`scheduled_visual_kind()` in `src/scene_core.c`, `VISUAL_WEIGHT_*`). A family's share of scenes is
its weight over the total — **independent of how many kinds it has**. Adding patterns to the Life
library (or scenes to any gallery) changes *which* of that family's scenes play, never *how often*
the family plays. Current weights and the shares they produce:

| Family | Weight | Share of main scenes |
| --- | ---: | ---: |
| atmosphere | 2 | ~2% |
| demoscene | 20 | ~24% |
| fractal | 19 | ~23% |
| life | 4 | ~5% |
| retro | 9 | ~11% |
| trees | 7 | ~8% |
| fish | 14 | ~17% |
| moon | 8 | ~10% |

**Life never plays twice in a row.** However the dice fall, a life roll that directly follows the
previous accepted life slot yields to the demoscene (`scheduled_visual_kind_slot()` in
`src/scene_core.c`). Rejected slots don't count — two life rolls separated by empty slots are not
back-to-back on screen. The rule is a pure function of the slot, so the Next box and the Left/Right
tour see the same answer. The automata stay seasoning, never a run of courses.

Life holds 579 of the 758 kinds (over a third of the kind space) but only ~5% of scenes — a rare
treat, not the meal. The automata are seasoning: as the pattern library grows, Life's share stays
put; only which pattern plays changes.
The Next box and the Left/Right tour derive their answers from the same function, so they stay
consistent automatically. Tune the weights in the one enum; nothing else needs to change.

### Effect counts (generated)

<!-- CATALOGUE:START -->
| Effect | Kinds |
| --- | ---: |
| `alien_weather` | 5 |
| `world_jump` | 4 |
| `long_scene` | 7 |
| `rare_sky` | 326 |
| `atmosphere` | 4 |
| `demoscene` | 58 |
| `fractal` | 56 |
| `life` | 579 |
| `retro` | 13 |
| `trees` | 10 |
| `fish` | 26 |
| `moon` | 12 |
| `foreground` | 4 |
| `screen_fade` | 1 |
| `battle_flyby` | 6 |
| `background_battle` | 5 |
| `fleet_battle` | 6 |
| `dogfight` | 6 |
| `hill_event` | 321 |
| `stair_walk` | 1 |
<!-- CATALOGUE:END -->

---

## 5. Demoscene
<!-- SEC5:START -->
_Demoscene: 58 kinds (0–57). Fractal effect: 56 kinds (0–55).
<!-- SEC5:END -->

[Back to contents](#contents)

*Related:* [section 4](#4-effect-catalogue-and-scheduling) · [section 6](#6-conways-game-of-life) · [section 13](#13-development)

Demoscene kinds are numbered in bands.

**Kind numbers are permanent.** A kind index, once assigned, is never renumbered, reordered or
removed. Improving an existing scene means replacing its drawing code *in place* at the same index;
new scenes are appended at the end of their band. This applies to every effect's kind list, not just
the demoscene — scripts, playlists, `-effect NAME:KIND` invocations and saved captures all rely on
the numbers staying stable.

### Classic effects
<!-- BAND_CLASSIC:START -->
_Kinds 0–31._
<!-- BAND_CLASSIC:END -->

| Kind | Effect | What it does |
| ---: | --- | --- |
| 0 | Plasma | Shifting colour plasma |
| 1 | Star tunnel | Stars rushing toward the viewer |
| 2 | Vector torus | A wireframe torus turning in space |
| 3 | Raster waves | Horizontal bands undulating like a raster bar |
| 4 | Perspective grid | A receding grid floor |
| 5 | Amber oscilloscope | An amber scope trace |
| 6 | Wireframe terrain | Rolling wireframe landscape |
| 7 | Cube tunnel | Cubes receding down a tunnel |
| 8 | Boing ball | The Amiga's red-and-white spiral ball, rotating as it bounces |
| 9 | Copper bars | Classic copper bars |
| 10 | Vectorball | A vector-shaded ball |
| 11 | Checkerboard floor | A moving checkerboard |
| 12 | Rotozoom | A rotating, zooming texture |
| 13 | Procedural fire | Fire rising from the bottom |
| 14 | Branching lightning | Lightning bolts that fork |
| 15 | Moiré rings | Interfering rings producing moiré |
| 16 | Double helix | Two intertwined helices |
| 17 | Particle starbursts | Bursts of particles |
| 18 | Kaleidoscope | Mirrored, rotating patterns |
| 19 | 3D fractal tree | A branching tree swaying in 3D |
| 20 | Icosahedron | A turning icosahedron |
| 21 | Dot tunnel | Dots flying down a tunnel |
| 22 | Particle swarm | A swarm of particles |
| 23 | Polar rose | A rose curve drawn with rotation |
| 24 | Glyph scroller | Waving "gluqlo" tiled across the whole screen |
| 25 | Lens flare | A lens flare with rings |
| 26 | Spectral grid | A grid with spectral colour |
| 27 | Curved-blade pinwheel | A pinwheel with curved blades |
| 28 | Vector city | A wireframe city |
| 29 | Power-morphing Mandelbulb | A 3D Mandelbulb whose power morphs between 6 and 10 |
| 30 | Sierpiński tetrahedron | A rotating recursive tetrahedron |
| 31 | Menger sponge | A rotating Menger sponge lattice |

### Line-art gallery
<!-- BAND_LINEART:START -->
_Kinds 32–57._
<!-- BAND_LINEART:END -->

| Kind | Scene | What it shows |
| ---: | --- | --- |
| 32 | Chromatic ribbon field | Five wavy ribbons of colour sweeping across the width. |
| 33 | Lissajous knot | A rotating Lissajous curve traced as a bright knot. |
| 34 | Three-orbit atom | Three ellipses with a glowing point orbiting each, like electron shells. |
| 35 | Petal rosette | Nine rotating petals around a centre, with concentric rings. |
| 36 | Hyperspace portal | Twelve concentric ellipses that expand and shrink, like a tunnel of light. |
| 37 | Sweep radar | Concentric range rings, a rotating sweep line and blinking blips. |
| 38 | Neon spectrum | Thirty-six tall bars that rise and fall, coloured across the rainbow. |
| 39 | Orbital rings | Eight elliptical orbits, each with a bright point circling it. |
| 40 | Copper twister | A rotating square column in flat copper-shaded faces, twisting up the screen while its axis sways like a copper-list wobble. |
| 41 | Rotating square mandala | Sixteen nested squares turning in alternating directions. |
| 42 | Spirograph knot | A rosette curve whose radius wobbles, drawn as a looping knot. |
| 43 | Twelve-ray compass | Twelve rotating ray petals around rings of graded brightness. |
| 44 | Elliptic pulse tunnel | Nine ellipses that pulse outward, like a tunnel receding. |
| 45 | Eighteen-ray bloom | Eighteen rays fanning out from a centre with eight rings. |
| 46 | Interference ribbons | Eight ribbons with faster waves, crossing as they interfere. |
| 47 | Hexagonal orbit field | Nine hexagons rotating at slightly different speeds. |
| 48 | Five-planet orbits | Five orbits with planets moving around a centre. |
| 49 | Rotating wireframe cube | A wireframe cube in perspective, turning slowly. |
| 50 | Segmented equaliser | Twenty-four segmented bars rising and falling in a travelling wave. |
| 51 | Standing-wave grid | Forty-two wavy lines that form a standing-wave grid. |
| 52 | Spiral galaxy | Three arms of points winding out from a centre that slowly turns. |
| 53 | Concentric wobble rings | Nine rings that breathe and turn in alternate directions. |
| 54 | Constellation web | Twenty-four drifting stars joined by lines when they come close. |
| 55 | Hexagon tunnel | Nested hexagons that rush inwards like a tunnel. |
| 56 | Noodle carpet | A bundle of cartoon noodles rippling like a flying carpet with a plain white mushroom resting on it. |
| 57 | The herbalist's hour | A seven-pointed leaf turns lazily while pale rings of smoke rise, widen and dissipate. |

---

### Fractal gallery
<!-- BAND_FRACTAL:START -->
_Kinds 0–55._
<!-- BAND_FRACTAL:END -->

Escape-time fractals drawn as a block grid with palette cycling. The fractal effect is scheduled on its own, separate from the demoscene.

| Kind | Fractal | What it shows |
| ---: | --- | --- |
| 0 | Julia lace | Julia set for c = −0.18 + 0.71i, with lacy filaments. |
| 1 | Burning Ship | Takes absolute values of both parts before squaring, so the plane folds into ship-like filaments. |
| 2 | Tricorn | Conjugates z before each squaring, giving three-cornered symmetry. |
| 3 | Celtic Mandelbrot | Squares with the absolute value of the real part, giving a bent, bulging outline. |
| 4 | Buffalo Mandelbrot | Uses absolute values of both parts, giving a blocky, flattened outline. |
| 5 | Perpendicular Mandelbrot | Folds the real part and mirrors the imaginary part, giving flat-topped arms. |
| 6 | Phoenix | Adds a fraction of the previous iterate, so the forms curl and feather. |
| 7 | Spider | Averages the parameter with z each step, giving spider-leg branches. |
| 8 | Cubic Nova | Relaxed Newton iteration for z³ − 1 (damping 0.72), coloured by iteration count. |
| 9 | Quartic Nova | Relaxed Newton iteration for z⁴ − 1 (damping 0.72), coloured by iteration count. |
| 10 | Magnet type II | Iterates a rational map from the magnet family, with bands around the attractors. |
| 11 | Cubic Multibrot | z³ + c over the plane, three-fold symmetric. |
| 12 | Quartic Multibrot | z⁴ + c over the plane, four-fold symmetric. |
| 13 | Quintic Multibrot | z⁵ + c over the plane, five-fold symmetric. |
| 14 | Burning Ship Julia | Burning Ship folding with c = −0.42 + 0.61i. |
| 15 | Celtic Julia | Celtic folding with c = 0.28 − 0.53i. |
| 16 | Newton basins, cubic | Newton's method for z³ − 1: three colour basins meeting at fractal edges. |
| 17 | Newton basins, quartic | Newton's method for z⁴ − 1: four colour basins meeting at fractal edges. |
| 18 | Complex logistic map | z ← c·z·(1 − z) with c swept across the plane, giving bright folds. |
| 19 | Orbit-trap Julia set | Julia set for c = −0.21 + 0.68i, coloured by how close each orbit comes to a circle of radius 0.7. |
| 20 | Dragon Julia set | Julia set for c = −0.70176 − 0.3842i, with dragon-like curls. |
| 21 | Lissajous morphing Julia set | Julia set whose c follows a Lissajous path, so the shape reforms as the scene plays. |
| 22 | Mandelbar cubic | conj(z)³ + c with c set by each pixel, a cubic with three-fold symmetry. |
| 23 | Dendrite Julia set | Julia set for c = −0.835 − 0.2321i, with tree-like branches. |
| 24 | Multibrot power 5 (z⁵ + c) | Five-fold Multibrot with a slowly turning, zooming view. |
| 25 | Lambda fractal (c·z·(1 − z)) | Starts z at 0.5 and sets c from each pixel, giving branching edges. |
| 26 | Newton basins for z⁵ − 1 | Newton's method for z⁵ − 1: five colour basins around the origin. |
| 27 | Rabbit Julia set | Julia set for c = −0.123 + 0.745i, the classic rabbit shape. |
| 28 | Spiral Julia set | Julia set for c = −0.391 − 0.587i, with spiralling arms. |
| 29 | Power-5 Julia set | Julia set for z⁵ + c with c = −0.4 + 0.6i. |
| 30 | Julia set, c = −0.8 + 0.156i | z ← z² + c, with z starting at each pixel. |
| 31 | Julia set, c = 0.285 + 0.01i | z ← z² + c, with z starting at each pixel. |
| 32 | Julia set, c = −0.727 + 0.189i | z ← z² + c, with z starting at each pixel. |
| 33 | Julia set, c = 0.37 + 0.1i | z ← z² + c, with z starting at each pixel. |
| 34 | Julia set, c = −0.54 + 0.54i | z ← z² + c, with z starting at each pixel. |
| 35 | Julia set, c = −1 | z ← z² + c, with z starting at each pixel. |
| 36 | Julia set, c = 0.45 + 0.143i | z ← z² + c, with z starting at each pixel. |
| 37 | Julia set, c = −0.1 + 0.651i | z ← z² + c, with z starting at each pixel. |
| 38 | Julia set, c = −0.75 + 0.11i | z ← z² + c, with z starting at each pixel. |
| 39 | Julia set, c = 0.355 + 0.355i | z ← z² + c, with z starting at each pixel. |
| 40 | Julia set, c = −0.4 + 0.1i | z ← z² + c, with z starting at each pixel. |
| 41 | Julia set, c = −0.2 + 0.75i | z ← z² + c, with z starting at each pixel. |
| 42 | Cubic Julia set, c = −0.55 + 0.55i | z ← z³ + c, with z starting at each pixel. |
| 43 | Quartic Julia set, c = 0.3 + 0.5i | z ← z⁴ + c, with z starting at each pixel. |
| 44 | Sextic Multibrot | z ← z⁶ + c, with c set by each pixel. |
| 45 | Septic Multibrot | z ← z⁷ + c, with c set by each pixel. |
| 46 | Cubic Burning Ship | Real and imaginary parts folded to their absolute values, then z ← z³ + c, with c set by each pixel. |
| 47 | Quartic Burning Ship | Real and imaginary parts folded to their absolute values, then z ← z⁴ + c, with c set by each pixel. |
| 48 | Cubic Tricorn | z is conjugated, then z ← z̄³ + c, with c set by each pixel. |
| 49 | Cubic with pixel offset | z ← z³ − z + p/2, where p is the pixel. |
| 50 | Newton iteration, z³ − 2z + 2 | Newton step for z³ − 2z + 2, shaded by the steps taken to converge. |
| 51 | Newton iteration, z³ + z − 1 | Newton step for z³ + z − 1, shaded by the steps taken to converge. |
| 52 | Newton iteration, z⁵ − z | Newton step for z⁵ − z, shaded by the steps taken to converge. |
| 53 | Cubic Julia set, c = 0.3 + 0.5i | z ← z³ + c with a fixed c, with z starting at each pixel. |
| 54 | Conjugate-square Julia set, c = −0.2 + 0.7i | z ← z̄² + c with a fixed c, with z starting at each pixel. |
| 55 | Magnet type I, c = 2 | z ← ((z² + c − 1) / (2z + c − 2))², with z starting at each pixel and c = 2. |

---

## 6. Conway's Game of Life
<!-- SEC6:START -->
_Life: 579 kinds (0–578)._
<!-- SEC6:END -->

[Back to contents](#contents)

*Related:* [section 4](#4-effect-catalogue-and-scheduling) · [section 5](#5-demoscene) · [section 13](#13-development)

Life kinds are numbered in eight bands. Kinds 0–19 are rule variations: a seeded grid evolves every 280 ms under a
Birth/Survive rule. Eleven of them start from a curated pattern, chosen by `dev/tools/life_rule_starts.py` because it
stays alive under that rule on a torus; the rest start from random soup, with a glider added. The table is in
`src/life_gallery.c` (`LIFE_RULE_STARTS`). Kinds 20–26 are seed patterns that run under Conway's rules with their own generation
interval. Kinds 27–36 are further rule variations, appended so earlier kind numbers stay stable. Kinds 37–38 are famous seeds, kinds 39–44 are seeds of the B2/S (Seeds) rule, kinds 45–60 are famous patterns from other rules, and kinds 61–85 are famous Conway-rule patterns from the `all.zip` collection, all under B3/S23.

### Rule variations, first set
<!-- BAND_RULE1:START -->
_Kinds 0–19._
<!-- BAND_RULE1:END -->

| Kind | Rule | Notation |
| ---: | --- | --- |
| 0 | Conway's Life | B3/S23 |
| 1 | HighLife | B36/S23 |
| 2 | Seeds | B2/S |
| 3 | Day & Night | B3678/S34678 |
| 4 | Life without Death | B3/S012345678 |
| 5 | Maze | B3/S12345 |
| 6 | 2×2 | B36/S125 |
| 7 | Replicator | B1357/S1357 |
| 8 | Anneal | B4678/S35678 |
| 9 | Diamoeba | B35678/S5678 |
| 10 | Long Life | B345/S5 |
| 11 | Morley | B368/S245 |
| 12 | Coral | B3/S45678 |
| 13 | Assimilation | B345/S4567 |
| 14 | Walled Cities | B45678/S2345 |
| 15 | Stains | B3678/S235678 |
| 16 | Gnarl | B1/S1 |
| 17 | Pseudo-Life | B357/S238 |
| 18 | Life 34 | B34/S34 |
| 19 | Fredkin | B1357/S02468 |

### Rule variations, appended
<!-- BAND_RULE2:START -->
_Kinds 27–36._
<!-- BAND_RULE2:END -->

| Kind | Rule | Notation | What it looks like |
| ---: | --- | --- | --- |
| 27 | Serviettes | B234/S | A dense, tangled orange web of short strands that never settles |
| 28 | Mazectric | B3/S1234 | Interlocking teal and green corridors, like a maze that keeps reshaping |
| 29 | Speckle | B1678/S0245 | Sparse olive-green speckle that drifts and flickers |
| 30 | Crowded green | B0367/S237 | Dense green clusters packed tight, with small gaps between them |
| 31 | Ameoba | B357/S1358 | Large, soft green blobs that merge and split |
| 32 | Sparse teal | B18/S0 | Scattered teal specks and short bars on a dark field |
| 33 | Teal noise | B2/S34 | Fine teal noise across the whole grid, busy but even |
| 34 | Blue mesh | B3/S0123 | A dense blue mesh with occasional purple sparks |
| 35 | Blue blobs | B0127/S78 | Big, slowly shifting blue masses with ragged edges |
| 36 | Violet sparks | B37/S1238 | Purple cells with red glimmers, a busy violet field |

The rules for kinds 29, 30, 32, 35 and 36 were found with `dev/tools/life_rule_search.py`, which keeps rules
that stay alive at moderate density. Earlier candidates that died out or stayed sparse were dropped.

### Seed patterns
<!-- BAND_SEED:START -->
_Kinds 20–26._
<!-- BAND_SEED:END -->

| Kind | Seed | Behaviour |
| ---: | --- | --- |
| 20 | Gosper glider gun | Fires a stream of gliders |
| 21 | Gosper gun bank | Three by three arrangement of guns |
| 22 | Pentadecathlon | Period 15 |
| 23 | Lightweight spaceship | Moves across the grid; period 192 |
| 24 | R-pentomino | Grows for hundreds of generations |
| 25 | Acorn | Grows for hundreds of generations |
| 26 | Pulsar | Period 3, 48 cells |

Seeds are drawn at about a third of the screen height and lifted toward white. Each seed takes its own hue,
spread by a golden-ratio step, so neighbouring kinds differ in colour.

Diehard, Toad, Beacon and Glider were tried and dropped: Diehard dies after about 130 generations, and the
others were too small to read on screen.

`dev/tools/life_check.py` simulates a candidate pattern on a torus and reports its period and population. Every
seed above was checked with it before it went in.

### Famous seeds
<!-- BAND_FAMOUS:START -->
_Kinds 37–38._
<!-- BAND_FAMOUS:END -->

| Kind | Seed | Size | Behaviour |
| ---: | --- | --- | --- |
| 37 | Sir Robin | 31 × 79, 282 cells | The first elementary knightship (Goucher, 2018); it travels across the grid. |
| 38 | Snark | 17 × 23, 57 cells | The fastest and smallest 90-degree stable glider reflector (Mike Playle, 2013). |

Both patterns come from [lifeworldjs](https://github.com/destbreso/lifeworldjs), where they are written
inline as RLE in `test/rle.test.ts` (the repo's fixture files are too large to use). Each was simulated on a torus with `dev/tools/life_check.py` for 400 generations, and neither dies out.
They are drawn with the same seed code as kinds 20–26, under Conway's rules.

### Seeds of the B2/S rule (kinds 39–44)
<!-- BAND_B2S:START -->
_Kinds 39–44._
<!-- BAND_B2S:END -->

These run under the B2/S (Seeds) rule, not Conway's: a dead cell with exactly two live neighbours is born,
and no live cell survives. Each was taken from Jason Summers' Seeds collection (`b2s.zip` at
entropymine.com/jason/life/alt/) and simulated under its own rule with `dev/tools/b2s_check.py`. Patterns
that exploded into thousands of cells under B2/S, or that were wider than the 140-cell limit for seeds, were
left out.

| Kind | Seed | Size | Behaviour |
| ---: | --- | --- | --- |
| 39 | Eaters | 33 × 63, 84 cells | Period 4. |
| 40 | Period-6 oscillator | 16 × 15, 38 cells | Period 6. |
| 41 | Period-4 oscillator | 108 × 98, 513 cells | Period 4. |
| 42 | Quasi-steady pattern c2p002 | 91 × 109, 832 cells | Not periodic within 240 generations; its population stays between 832 and 860. |
| 43 | Quasi-steady pattern c4d | 83 × 82, 348 cells | Not periodic within 240 generations; its population stays between 348 and 364. |
| 44 | Long-period pattern c1p001 | 23 × 3, 12 cells | Period 63. |

### Famous patterns under their own rules (kinds 45–60)
<!-- BAND_MIRROR:START -->
_Kinds 45–60._
<!-- BAND_MIRROR:END -->

These are famous patterns from the LifeWiki collection, taken from the `lifewiki-oca` folder of
[destbreso/life-patterns](https://github.com/destbreso/life-patterns). Each runs under its own rule, which the
table gives in B/S form. Each was simulated under that rule with `dev/tools/b2s_check.py`. Patterns that grow
without bound, and still lifes that never move, were left out, and so were patterns wider than the 140-cell
limit for seeds.

| Kind | Pattern | Rule | Size | What it does |
| ---: | --- | --- | --- | --- |
| 45 | 2x2 glider | B36/S125 | 5 × 4, 6 cells | A diagonal c/8 glider in the 2x2 rule (125/36). Not periodic within 240 generations; peak 11 cells, 6 at generation 240. |
| 46 | 2x2 block oscillators | B36/S125 | 26 × 2, 40 cells | Block oscillators in the 2x2 rule (125/36). Period 42. |
| 47 | 2x2 period 2 oscillators | B36/S125 | 51 × 16, 132 cells | A collection of period 2 oscillators in the 2x2 rule (125/36), by Lewis Patterson. Period 2. |
| 48 | 2x2 line puffer | B36/S125 | 5 × 9, 9 cells | The first known pattern to exhibit infinite growth in 2x2 (B36/S125), by Nathaniel Johnston. On screen it wraps at the edges. Not periodic within 240 generations; peak 43 cells, 39 at generation 240. |
| 49 | B3578/S238 replicator | B3578/S238 | 7 × 7, 16 cells | A replicator in the B3578/S238 rule, by heyitsguay. Period 2. |
| 50 | Bomber predecessor | B36/S23 | 10 × 6, 9 cells | A predecessor of the bomber spaceship in HighLife (B36/S23), by Nathan Thompson. Not periodic within 240 generations; peak 65 cells, 22 at generation 240. |
| 51 | Day & Night fireball | B3678/S34678 | 11 × 51, 225 cells | A pattern in Day & Night (B3678/S34678). Not periodic within 240 generations; peak 240 cells, 225 at generation 240. |
| 52 | Golden head | B37/S23 | 10 × 13, 34 cells | A pattern in Dry Life (B37/S23), named after the Copperhead page it cites. Not periodic within 240 generations; peak 36 cells, 34 at generation 240. |
| 53 | HighLife replicator oscillator | B36/S23 | 35 × 19, 24 cells | A replicator-based period 96 oscillator in HighLife (B36/S23). Period 96. |
| 54 | Jason's bow | B368/S245 | 92 × 42, 330 cells | A period 404 double-barrelled gun in the Move rule (B368/S245), by Jason Summers, based on Safalra's bow. Not periodic within 240 generations; peak 428 cells, 249 at generation 240. |
| 55 | Jellyfish | B368/S245 | 4 × 4, 5 cells | A c/7 period 7 diagonal spaceship in the Move rule (S245/B368). Not periodic within 240 generations; peak 11 cells, 9 at generation 240. |
| 56 | Move puffer | B368/S245 | 2 × 6, 6 cells | A common puffer in the Move rule (S245/B368). Not periodic within 240 generations; peak 76 cells, 50 at generation 240. |
| 57 | Maze period 2 | B3/S12345 | 28 × 5, 48 cells | Small period 2 oscillators in the Maze rule (S12345/B3). Period 2. |
| 58 | Pedestrian Life oblique spaceship | B38/S23 | 40 × 28, 39 cells | A (5,2)c/190 oblique spaceship in Pedestrian Life (B38/S23). Not periodic within 240 generations; peak 130 cells, 95 at generation 240. |
| 59 | Pedestrian Life period 106 gun | B38/S23 | 8 × 6, 14 cells | A statorless rotating period 106 glider gun in Pedestrian Life (B38/S23). Not periodic within 240 generations; peak 96 cells, 42 at generation 240. |
| 60 | Replicator predecessor | B36/S23 | 4 × 4, 6 cells | A three-generation predecessor of the HighLife replicator, by Nathan Thompson. Not periodic within 240 generations; peak 240 cells, 48 at generation 240. |

### Famous Conway-rule patterns (kinds 61–85)
<!-- BAND_LIB:START -->
_Kinds 61–85._
<!-- BAND_LIB:END -->

These are famous patterns from the `all.zip` Life collection (the `.rle` file of each), with their rule, size and
behaviour. Each was checked with `dev/tools/b2s_check.py`: its header matches its parsed cells, and it stays bounded
under B3/S23 for 240 generations. Duplicate `.cells` files and patterns that grow without limit were left out.

| Kind | Pattern | Rule | Size | What it does |
| ---: | --- | --- | --- | --- |
| 61 | Acorn | B3/S23 | 7 × 3 | A methuselah that runs for about 5200 generations. The same start pattern as kind 25. |
| 62 | 2-engine Cordership | B3/S23 | 41 × 49 | The smallest known Cordership, a long diagonal spaceship. Not periodic on the grid within 240 generations. |
| 63 | 4-engine Cordership | B3/S23 | 77 × 74 | A diagonal spaceship with period 96 that moves at c/12. Not periodic on the grid within 240 generations. |
| 64 | B-52 bomber | B3/S23 | 39 × 21 | A period 104 double-barrelled glider gun that uses a B-heptomino. |
| 65 | Half middleweight volcano | B3/S23 | 14 × 15 | Period 5 volcano oscillator. |
| 66 | Period 7 sparker 120 | B3/S23 | 25 × 25 | Period 7 sparker that fires sparks. |
| 67 | Period 7 sparker 60 | B3/S23 | 22 × 14 | A smaller period 7 sparker. |
| 68 | Period 8 sparker 50 | B3/S23 | 12 × 17 | Period 8 sparker. |
| 69 | Period 8 sparker 58 | B3/S23 | 27 × 14 | Period 8 sparker, a little larger. |
| 70 | Period 9 domino sparker | B3/S23 | 14 × 14 | Period 9 sparker built from dominoes. |
| 71 | Air force | B3/S23 | 14 × 15 | Period 7 oscillator whose rotor is two copies of one shape. |
| 72 | Four boats | B3/S23 | 8 × 8 | Period 2 oscillator made of four boats. |
| 73 | Beacon | B3/S23 | 7 × 7 | Period 2 oscillator, one of the most common. Tried as a seed and dropped (see above). |
| 74 | Two fumaroles and a blinker | B3/S23 | 15 × 12 | Period 10 oscillator built from two fumaroles and a blinker. |
| 75 | Twin bees shuttle | B3/S23 | 29 × 11 | Period 46 shuttle made of three blocks. |
| 76 | Pentadecathlon on a period 7 pattern | B3/S23 | 26 × 11 | Period 105 pattern built on a pentadecathlon. |
| 77 | Pre-pulsar shuttle | B3/S23 | 37 × 37 | Period 26 pre-pulsar shuttle. |
| 78 | Honey farm hassler | B3/S23 | 48 × 46 | Period 28 hassler, supported by a period 7 pattern. |
| 79 | Lobster | B3/S23 | 26 × 26 | The lobster spaceship (83P7H1V1). Not periodic on the grid within 240 generations. |
| 80 | Two weekenders with a tagalong | B3/S23 | 37 × 24 | Two weekender spaceships with a tagalong. Not periodic on the grid within 240 generations. |
| 81 | Queen bee shuttle | B3/S23 | 22 × 7 | Period 30 shuttle. |
| 82 | Heavyweight volcano | B3/S23 | 24 × 17 | Period 5 oscillator. |
| 83 | Merzenich's p31 | B3/S23 | 38 × 24 | Period 217 pattern built on Merzenich's p31. |
| 84 | Herschel pair climber | B3/S23 | 61 × 58 | A reaction in which Herschels climb parallel chains of blocks. Not periodic within 240 generations. |
| 85 | Kills a beehive | B3/S23 | 23 × 16 | A 37P4H1V0 that destroys a beehive. Not periodic within 240 generations. |

### Tiled copies of curated rule kinds (kinds 86–96)

Eleven rule kinds with a curated start also appear as tiled copies, appended after kind 85 so no existing kind number
changes. A tiled copy runs the same rule and the same start as its source kind. The start is copied across the grid
with a gap between copies, where the source kind stretches one copy to fill the screen.

| Kind | Source kind | Layout |
| ---: | ---: | --- |
| 86 | 0 | Tiled |
| 87 | 1 | Tiled |
| 88 | 3 | Tiled |
| 89 | 6 | Tiled |
| 90 | 10 | Tiled |
| 91 | 13 | Tiled |
| 92 | 14 | Tiled |
| 93 | 15 | Tiled |
| 94 | 17 | Tiled |
| 95 | 30 | Tiled |
| 96 | 31 | Tiled |

### More Conway patterns from the library (kinds 97–126)

<!-- BAND_LIB2:START -->
_Kinds 97–126._
<!-- BAND_LIB2:END -->

Thirty more patterns from `dev/LIFE/all.zip`, appended after the tiled block so no kind number moves. Curated by
`dev/tools/curate_life30.py`: B3/S23, bounded (at most 60 × 60 and 400 cells), and verified alive at generation 300 on a
torus — die-outs and still lifes rejected. The family weight keeps Life a rare treat (~5% of scenes) no matter how big
the library grows.

| Kind | Pattern | Rule | Size | Behaviour |
| ---: | --- | --- | --- | --- |
| 97 | max127 | B3/S23 | 27 × 23 | Active at generation 300 (moves or evolves; not periodic within the check). |
| 98 | p52piheptominohassler | B3/S23 | 46 × 43 | Oscillator, period 52. |
| 99 | doublebulldozertagalong | B3/S23 | 42 × 41 | Active at generation 300 (moves or evolves; not periodic within the check). |
| 100 | brainperturbingglider | B3/S23 | 22 × 14 | Active at generation 300 (moves or evolves; not periodic within the check). |
| 101 | lumpsofmuckhitsblock | B3/S23 | 9 × 3 | Oscillator, period 2. |
| 102 | p29prepulsarshuttleeater4 | B3/S23 | 52 × 25 | Oscillator, period 29. |
| 103 | wasp | B3/S23 | 22 × 9 | Active at generation 300 (moves or evolves; not periodic within the check). |
| 104 | p92piheptominohassler | B3/S23 | 59 × 46 | Oscillator, period 92. |
| 105 | p82lomhassler | B3/S23 | 30 × 29 | Oscillator, period 82. |
| 106 | p62honeyfarmhassler | B3/S23 | 55 × 60 | Oscillator, period 62. |
| 107 | 66p42 | B3/S23 | 29 × 23 | Oscillator, period 42. |
| 108 | p50lumpsofmuckhassler7 | B3/S23 | 46 × 52 | Oscillator, period 50. |
| 109 | 38p4h1v1.1 | B3/S23 | 17 × 17 | Active at generation 300 (moves or evolves; not periodic within the check). |
| 110 | hivenudgerwithfourlwss | B3/S23 | 13 × 13 | Active at generation 300 (moves or evolves; not periodic within the check). |
| 111 | beehivestopper | B3/S23 | 48 × 48 | Active at generation 300 (moves or evolves; not periodic within the check). |
| 112 | 54p12h6v0 | B3/S23 | 25 × 9 | Active at generation 300 (moves or evolves; not periodic within the check). |
| 113 | twirlingttetsons2stable | B3/S23 | 40 × 40 | Oscillator, period 60. |
| 114 | tetraplets | B3/S23 | 54 × 31 | Oscillator, period 2. |
| 115 | loafflipper2 | B3/S23 | 59 × 55 | Oscillator, period 240. |
| 116 | cl48cloop | B3/S23 | 40 × 40 | Oscillator, period 192. |
| 117 | boatstretcher1 | B3/S23 | 21 × 21 | Active at generation 300 (moves or evolves; not periodic within the check). |
| 118 | p58piheptominohassler3 | B3/S23 | 45 × 26 | Oscillator, period 58. |
| 119 | p9honeyfarmhassler5 | B3/S23 | 33 × 32 | Oscillator, period 9. |
| 120 | omnibuspredecessor | B3/S23 | 14 × 3 | Active at generation 300 (moves or evolves; not periodic within the check). |
| 121 | p20lumpsofmuckhassler2 | B3/S23 | 36 × 45 | Oscillator, period 20. |
| 122 | ccsemicenark | B3/S23 | 35 × 35 | Active at generation 300 (moves or evolves; not periodic within the check). |
| 123 | p822hdreflector | B3/S23 | 19 × 20 | Active at generation 300 (moves or evolves; not periodic within the check). |
| 124 | p84bfactory | B3/S23 | 51 × 52 | Oscillator, period 84. |
| 125 | moldon41p7.2 | B3/S23 | 15 × 14 | Oscillator, period 28. |
| 126 | 58cellchampagneglass | B3/S23 | 15 × 17 | Oscillator, period 22. |

### Tiled copies of the new library patterns (kinds 127–140)

<!-- BAND_TILED2:START -->
_Kinds 127–140._
<!-- BAND_TILED2:END -->

Fourteen of the thirty lib2 patterns also appear tiled: the ones verified tile-safe by
`dev/tools/life_tiled_check.py` (tiled with the renderer's 4-cell gap, every copy stays bounded and alive for 300
generations). Spaceships and growers are excluded — they would march into their neighbours. A tiled copy repeats the
pattern across a fine grid instead of stretching one copy.

| Kind | Source kind | Layout |
| ---: | ---: | --- |
| 127 | 98 | Tiled |
| 128 | 102 | Tiled |
| 129 | 104 | Tiled |
| 130 | 107 | Tiled |
| 131 | 108 | Tiled |
| 132 | 113 | Tiled |
| 133 | 115 | Tiled |
| 134 | 116 | Tiled |
| 135 | 118 | Tiled |
| 136 | 119 | Tiled |
| 137 | 121 | Tiled |
| 138 | 124 | Tiled |
| 139 | 125 | Tiled |
| 140 | 126 | Tiled |

### The big library: 300 more Conway patterns (kinds 141–440)

<!-- BAND_LIB3:START -->
_Kinds 141–440._
<!-- BAND_LIB3:END -->

Three hundred more patterns from `dev/LIFE/all.zip`, curated by `dev/tools/curate_life300.py`: B3/S23, bounded (at most
60 × 60 and 400 cells), verified alive at generation 300 on a torus — die-outs and still lifes rejected. The collection
holds ~9,000 patterns; these are a verified, varied slice. The family weight keeps Life at ~5% of scenes regardless.

| Kind | Pattern | Rule | Size | Behaviour |
| ---: | --- | --- | --- | --- |
| 141 | centinal | B3/S23 | 52 × 17 | Oscillator, period 100. |
| 142 | p6dominofountain2 | B3/S23 | 26 × 13 | Oscillator, period 6. |
| 143 | p105piheptominohassler | B3/S23 | 42 × 28 | Oscillator, period 105. |
| 144 | hbkreaction | B3/S23 | 59 × 53 | Active at generation 300 (moves or evolves). |
| 145 | p39honeyfarmhassler | B3/S23 | 48 × 37 | Oscillator, period 39. |
| 146 | p94piheptominohassler | B3/S23 | 30 × 25 | Oscillator, period 94. |
| 147 | p48centuryhassler | B3/S23 | 51 × 28 | Oscillator, period 48. |
| 148 | hwssonhwss1 | B3/S23 | 7 × 9 | Active at generation 300 (moves or evolves). |
| 149 | robsp16 | B3/S23 | 8 × 9 | Oscillator, period 16. |
| 150 | negentropy | B3/S23 | 11 × 12 | Oscillator, period 2. |
| 151 | caterer_synth | B3/S23 | 19 × 20 | Oscillator, period 3. |
| 152 | 168p6h1v0.1 | B3/S23 | 17 × 40 | Active at generation 300 (moves or evolves). |
| 153 | unixon74p127 | B3/S23 | 42 × 39 | Active at generation 300 (moves or evolves). |
| 154 | pentadecathlonon56p27 | B3/S23 | 35 × 30 | Oscillator, period 135. |
| 155 | p39c4piheptominohassler | B3/S23 | 57 × 57 | Oscillator, period 39. |
| 156 | washingmachine | B3/S23 | 7 × 7 | Oscillator, period 2. |
| 157 | lwsson7wssonlwss1 | B3/S23 | 8 × 16 | Active at generation 300 (moves or evolves). |
| 158 | p118centuryhassler | B3/S23 | 41 × 48 | Oscillator, period 118. |
| 159 | gourmet2 | B3/S23 | 20 × 20 | Oscillator, period 32. |
| 160 | 72p119 | B3/S23 | 51 × 32 | Oscillator, period 119. |
| 161 | p4bumper | B3/S23 | 60 × 53 | Active at generation 300 (moves or evolves). |
| 162 | p48toadhassler | B3/S23 | 36 × 54 | Oscillator, period 48. |
| 163 | glidereflectedangel | B3/S23 | 5 × 4 | Oscillator, period 2. |
| 164 | 60p128 | B3/S23 | 40 × 21 | Oscillator, period 128. |
| 165 | period48glidergun2021 | B3/S23 | 35 × 16 | Active at generation 300 (moves or evolves). |
| 166 | gosperguninlineinverter | B3/S23 | 36 × 20 | Active at generation 300 (moves or evolves). |
| 167 | p5pipsquirter | B3/S23 | 15 × 13 | Oscillator, period 5. |
| 168 | 2ttetrominoes | B3/S23 | 8 × 7 | Oscillator, period 2. |
| 169 | bosswithgriddles | B3/S23 | 11 × 14 | Oscillator, period 4. |
| 170 | p56lumpsofmuckhassler | B3/S23 | 37 × 47 | Oscillator, period 56. |
| 171 | l200 | B3/S23 | 42 × 54 | Active at generation 300 (moves or evolves). |
| 172 | lx84 | B3/S23 | 25 × 53 | Active at generation 300 (moves or evolves). |
| 173 | griddleandbeehive | B3/S23 | 6 × 8 | Oscillator, period 2. |
| 174 | fx119fast | B3/S23 | 25 × 34 | Active at generation 300 (moves or evolves). |
| 175 | bracketquasar | B3/S23 | 35 × 35 | Oscillator, period 3. |
| 176 | p5reflector | B3/S23 | 29 × 24 | Oscillator, period 5. |
| 177 | 34p7onmerzenichsp31 | B3/S23 | 38 × 24 | Oscillator, period 217. |
| 178 | p120honeyfarmhassler | B3/S23 | 52 × 43 | Oscillator, period 120. |
| 179 | p42piheptominohassler4 | B3/S23 | 35 × 41 | Oscillator, period 42. |
| 180 | p29honeyfarmhassler2 | B3/S23 | 28 × 28 | Oscillator, period 29. |
| 181 | confusedeaters | B3/S23 | 11 × 11 | Oscillator, period 4. |
| 182 | f166 | B3/S23 | 56 × 31 | Active at generation 300 (moves or evolves). |
| 183 | hwsssynthesis | B3/S23 | 11 × 9 | Active at generation 300 (moves or evolves). |
| 184 | heptapole | B3/S23 | 10 × 10 | Oscillator, period 2. |
| 185 | rturnerwithoutfirstblinker | B3/S23 | 4 × 6 | Active at generation 300 (moves or evolves). |
| 186 | p45piheptominohassler6 | B3/S23 | 48 × 32 | Oscillator, period 45. |
| 187 | rattlesnakeon32p21 | B3/S23 | 22 × 27 | Oscillator, period 231. |
| 188 | p52rpentominohassler | B3/S23 | 33 × 36 | Oscillator, period 52. |
| 189 | 47575m | B3/S23 | 16 × 16 | Active at generation 300 (moves or evolves). |
| 190 | prepulsarshuttle35 | B3/S23 | 29 × 53 | Oscillator, period 35. |
| 191 | mangotesttubebaby | B3/S23 | 14 × 7 | Oscillator, period 2. |
| 192 | weekenderp21addremovepuffer | B3/S23 | 38 × 29 | Active at generation 300 (moves or evolves). |
| 193 | roteightorextension | B3/S23 | 32 × 32 | Oscillator, period 8. |
| 194 | phoenixwithcavity | B3/S23 | 9 × 8 | Oscillator, period 2. |
| 195 | sixls | B3/S23 | 7 × 8 | Oscillator, period 3. |
| 196 | quasar2 | B3/S23 | 45 × 45 | Oscillator, period 3. |
| 197 | p32piheptominohassler7 | B3/S23 | 40 × 46 | Oscillator, period 32. |
| 198 | gabrielsp138 | B3/S23 | 21 × 21 | Oscillator, period 138. |
| 199 | 30p3h1v0 | B3/S23 | 19 × 8 | Active at generation 300 (moves or evolves). |
| 200 | househungrygsparkcoil | B3/S23 | 10 × 7 | Oscillator, period 2. |
| 201 | commonsmallmethuselahmakesprocrastinatorandbeehive | B3/S23 | 5 × 3 | Active at generation 300 (moves or evolves). |
| 202 | mwssonmwss4 | B3/S23 | 7 × 10 | Active at generation 300 (moves or evolves). |
| 203 | hlx69r | B3/S23 | 19 × 19 | Active at generation 300 (moves or evolves). |
| 204 | p96winghassler | B3/S23 | 50 × 34 | Oscillator, period 96. |
| 205 | p44piheptominohasslereater2s | B3/S23 | 33 × 40 | Oscillator, period 44. |
| 206 | caposcillator | B3/S23 | 14 × 6 | Oscillator, period 3. |
| 207 | queenbeeturningreaction1 | B3/S23 | 10 × 11 | Oscillator, period 2. |
| 208 | p32honeyfarmrotator | B3/S23 | 30 × 30 | Oscillator, period 32. |
| 209 | p12blonktiehassler | B3/S23 | 42 × 39 | Oscillator, period 12. |
| 210 | p39piheptominohassler | B3/S23 | 35 × 32 | Oscillator, period 39. |
| 211 | p66rpentominodiagonalflipper | B3/S23 | 50 × 50 | Oscillator, period 66. |
| 212 | p45singlelumpsofmuckhassler2 | B3/S23 | 39 × 40 | Oscillator, period 45. |
| 213 | paperclipatpaperclipp2 | B3/S23 | 10 × 10 | Oscillator, period 2. |
| 214 | glidersbythedozenoriginal | B3/S23 | 9 × 5 | Active at generation 300 (moves or evolves). |
| 215 | p43piheptominohassler | B3/S23 | 51 × 27 | Oscillator, period 43. |
| 216 | boattesttubebaby | B3/S23 | 10 × 6 | Oscillator, period 2. |
| 217 | 24p10 | B3/S23 | 13 × 9 | Oscillator, period 10. |
| 218 | squaredancestabilization | B3/S23 | 40 × 40 | Oscillator, period 2. |
| 219 | endemicp146 | B3/S23 | 32 × 24 | Oscillator, period 146. |
| 220 | p33rlomhassler | B3/S23 | 42 × 25 | Oscillator, period 33. |
| 221 | lwsshammeredintomwss | B3/S23 | 20 × 6 | Active at generation 300 (moves or evolves). |
| 222 | 92p156 | B3/S23 | 42 × 42 | Oscillator, period 156. |
| 223 | p6piheptominohassler | B3/S23 | 39 × 39 | Oscillator, period 6. |
| 224 | flyon60p3h1v0dot3 | B3/S23 | 34 × 33 | Active at generation 300 (moves or evolves). |
| 225 | p45honeyfarmhassler2 | B3/S23 | 49 × 47 | Oscillator, period 45. |
| 226 | p60rpentominohassler2 | B3/S23 | 43 × 23 | Oscillator, period 60. |
| 227 | brain | B3/S23 | 17 × 11 | Active at generation 300 (moves or evolves). |
| 228 | p70rpentominohassler | B3/S23 | 48 × 43 | Oscillator, period 70. |
| 229 | p16piheptominohassler4 | B3/S23 | 19 × 25 | Oscillator, period 16. |
| 230 | 36p3h1v0.2 | B3/S23 | 13 × 12 | Active at generation 300 (moves or evolves). |
| 231 | p40piheptominohassler2 | B3/S23 | 32 × 47 | Oscillator, period 40. |
| 232 | p14biblockhassleroverclocked | B3/S23 | 26 × 38 | Oscillator, period 14. |
| 233 | 255p132 | B3/S23 | 46 × 46 | Oscillator, period 132. |
| 234 | p128centuryhassler | B3/S23 | 58 × 47 | Oscillator, period 128. |
| 235 | 55p10variant | B3/S23 | 23 × 10 | Oscillator, period 10. |
| 236 | 66p10h4v0 | B3/S23 | 15 × 20 | Active at generation 300 (moves or evolves). |
| 237 | cousins | B3/S23 | 13 × 7 | Oscillator, period 3. |
| 238 | uninterestingp24 | B3/S23 | 26 × 15 | Oscillator, period 24. |
| 239 | fx119suppressed | B3/S23 | 27 × 38 | Active at generation 300 (moves or evolves). |
| 240 | 2fumaroles | B3/S23 | 15 × 12 | Oscillator, period 10. |
| 241 | dove | B3/S23 | 5 × 4 | Oscillator, period 2. |
| 242 | prepulsarshuttle22 | B3/S23 | 24 × 19 | Oscillator, period 22. |
| 243 | cislightweightemulator | B3/S23 | 14 × 6 | Oscillator, period 4. |
| 244 | figureeighton30p25 | B3/S23 | 29 × 20 | Oscillator, period 200. |
| 245 | p30honeyfarmhassler11 | B3/S23 | 27 × 17 | Oscillator, period 30. |
| 246 | octominoiiash | B3/S23 | 13 × 13 | Oscillator, period 2. |
| 247 | hrx74b | B3/S23 | 14 × 24 | Active at generation 300 (moves or evolves). |
| 248 | unixonmerzenichsp31 | B3/S23 | 24 × 28 | Oscillator, period 186. |
| 249 | cyclic_synth | B3/S23 | 60 × 42 | Oscillator, period 2. |
| 250 | turtle | B3/S23 | 12 × 10 | Active at generation 300 (moves or evolves). |
| 251 | p68lumpsofmuckhassler | B3/S23 | 41 × 37 | Oscillator, period 68. |
| 252 | p82rpentominohassler | B3/S23 | 49 × 32 | Oscillator, period 82. |
| 253 | simkinglidergun_synth | B3/S23 | 39 × 33 | Active at generation 300 (moves or evolves). |
| 254 | bheptomino | B3/S23 | 4 × 3 | Active at generation 300 (moves or evolves). |
| 255 | gardenofeden5x45 | B3/S23 | 45 × 5 | Active at generation 300 (moves or evolves). |
| 256 | p42rpentominohassler2 | B3/S23 | 47 × 29 | Oscillator, period 42. |
| 257 | nw31periodquadrupler | B3/S23 | 44 × 29 | Active at generation 300 (moves or evolves). |
| 258 | moldon86p118 | B3/S23 | 45 × 48 | Oscillator, period 236. |
| 259 | champagneglass | B3/S23 | 15 × 12 | Oscillator, period 22. |
| 260 | americandream | B3/S23 | 26 × 13 | Active at generation 300 (moves or evolves). |
| 261 | tarantula | B3/S23 | 25 × 9 | Active at generation 300 (moves or evolves). |
| 262 | undecapole | B3/S23 | 14 × 14 | Oscillator, period 2. |
| 263 | 70p2h1v0.1 | B3/S23 | 12 × 21 | Active at generation 300 (moves or evolves). |
| 264 | p60piheptominohassler | B3/S23 | 52 × 29 | Oscillator, period 60. |
| 265 | p45piheptominohassler2 | B3/S23 | 25 × 29 | Oscillator, period 45. |
| 266 | 39p3h1v0.3 | B3/S23 | 25 × 11 | Active at generation 300 (moves or evolves). |
| 267 | oddtesttubebaby_synth | B3/S23 | 45 × 22 | Oscillator, period 2. |
| 268 | tnosedp4on48p31 | B3/S23 | 24 × 30 | Oscillator, period 124. |
| 269 | p56honeyfarmhassler | B3/S23 | 46 × 46 | Oscillator, period 56. |
| 270 | p24piheptominohassler | B3/S23 | 33 × 26 | Oscillator, period 24. |
| 271 | bouncerr1 | B3/S23 | 27 × 46 | Active at generation 300 (moves or evolves). |
| 272 | p48rpentominohassler2 | B3/S23 | 37 × 23 | Oscillator, period 48. |
| 273 | p12cloverleafhassler | B3/S23 | 49 × 49 | Oscillator, period 12. |
| 274 | interchange | B3/S23 | 14 × 7 | Oscillator, period 2. |
| 275 | p64rpentominohassler3 | B3/S23 | 46 × 34 | Oscillator, period 64. |
| 276 | p48piheptominohassler11 | B3/S23 | 44 × 32 | Oscillator, period 48. |
| 277 | p26twopondandtwoblockreaction | B3/S23 | 32 × 40 | Oscillator, period 26. |
| 278 | 21p4.1 | B3/S23 | 12 × 7 | Oscillator, period 4. |
| 279 | p6shuttle | B3/S23 | 14 × 14 | Oscillator, period 6. |
| 280 | p10sandwichhasslerandhalfmiddleweightsparker | B3/S23 | 40 × 31 | Oscillator, period 10. |
| 281 | beacononlongbookendisomers | B3/S23 | 16 × 19 | Oscillator, period 2. |
| 282 | cisboatuponcandlefrobra | B3/S23 | 5 × 11 | Oscillator, period 3. |
| 283 | bulletheptomino | B3/S23 | 3 × 3 | Oscillator, period 2. |
| 284 | perkinsgtoh | B3/S23 | 24 × 14 | Active at generation 300 (moves or evolves). |
| 285 | simkinsp60withmazings | B3/S23 | 33 × 35 | Oscillator, period 60. |
| 286 | 387p132pattern | B3/S23 | 50 × 50 | Oscillator, period 132. |
| 287 | gabrielsp138variant | B3/S23 | 29 × 29 | Oscillator, period 138. |
| 288 | cisbeacononanvil | B3/S23 | 7 × 9 | Oscillator, period 2. |
| 289 | p18biblockhassler | B3/S23 | 15 × 20 | Oscillator, period 18. |
| 290 | 34p14shuttleon44p38 | B3/S23 | 29 × 40 | Oscillator, period 266. |
| 291 | p25honeyfarmhassler4 | B3/S23 | 28 × 38 | Oscillator, period 25. |
| 292 | threequarterstrafficlightcatalyst | B3/S23 | 9 × 12 | Oscillator, period 2. |
| 293 | p21honeyfarmhassler3 | B3/S23 | 40 × 26 | Oscillator, period 14. |
| 294 | p32lumpsofmuckhassler4 | B3/S23 | 57 × 39 | Oscillator, period 32. |
| 295 | p84lumpsofmuckhassler | B3/S23 | 53 × 49 | Oscillator, period 84. |
| 296 | mwssonmwss2 | B3/S23 | 8 × 9 | Active at generation 300 (moves or evolves). |
| 297 | heavyweightvolcanohickerson | B3/S23 | 36 × 19 | Oscillator, period 5. |
| 298 | 35p12h6v0 | B3/S23 | 19 × 8 | Active at generation 300 (moves or evolves). |
| 299 | 65p13.1 | B3/S23 | 25 × 15 | Oscillator, period 13. |
| 300 | caterer | B3/S23 | 8 × 6 | Oscillator, period 3. |
| 301 | doubleskewbracketpulsar1 | B3/S23 | 17 × 17 | Oscillator, period 3. |
| 302 | griddleandblock | B3/S23 | 6 × 7 | Oscillator, period 2. |
| 303 | p127rpentominohassler | B3/S23 | 55 × 45 | Oscillator, period 127. |
| 304 | chemist13x13 | B3/S23 | 13 × 13 | Oscillator, period 5. |
| 305 | p44piheptominohassler4 | B3/S23 | 39 × 40 | Oscillator, period 44. |
| 306 | loaflipflop | B3/S23 | 34 × 34 | Oscillator, period 15. |
| 307 | p40honeyfarmshuttle | B3/S23 | 34 × 26 | Oscillator, period 40. |
| 308 | transblockoncuphook | B3/S23 | 8 × 9 | Oscillator, period 3. |
| 309 | p47lumpsofmuckhassler2 | B3/S23 | 43 × 30 | Oscillator, period 47. |
| 310 | eureka | B3/S23 | 18 × 11 | Oscillator, period 30. |
| 311 | overweightemulator | B3/S23 | 17 × 9 | Oscillator, period 4. |
| 312 | scrubber_with_blocks | B3/S23 | 11 × 11 | Active at generation 300 (moves or evolves). |
| 313 | transqueenbeeshuttle | B3/S23 | 22 × 7 | Oscillator, period 30. |
| 314 | p45pihassleron30p25 | B3/S23 | 25 × 41 | Oscillator, period 225. |
| 315 | goban | B3/S23 | 33 × 32 | Oscillator, period 19. |
| 316 | mathematician | B3/S23 | 9 × 11 | Oscillator, period 5. |
| 317 | p18lumpsofmuckhassler2 | B3/S23 | 37 × 18 | Oscillator, period 18. |
| 318 | pedestle | B3/S23 | 11 × 17 | Oscillator, period 5. |
| 319 | 30p6.1 | B3/S23 | 13 × 13 | Oscillator, period 6. |
| 320 | p14lumpsofmuckhassler | B3/S23 | 41 × 36 | Oscillator, period 14. |
| 321 | 90p7h1v0 | B3/S23 | 29 × 25 | Active at generation 300 (moves or evolves). |
| 322 | jasonsp22on30p25 | B3/S23 | 20 × 42 | Active at generation 300 (moves or evolves). |
| 323 | burloaferimeter | B3/S23 | 10 × 11 | Oscillator, period 7. |
| 324 | rf48h | B3/S23 | 28 × 9 | Active at generation 300 (moves or evolves). |
| 325 | greatonoffpredecessor | B3/S23 | 12 × 12 | Oscillator, period 2. |
| 326 | p55prepulsarshuttle | B3/S23 | 29 × 37 | Oscillator, period 55. |
| 327 | rauccisp102 | B3/S23 | 41 × 27 | Oscillator, period 102. |
| 328 | l156 | B3/S23 | 29 × 47 | Active at generation 300 (moves or evolves). |
| 329 | silversp5 | B3/S23 | 11 × 7 | Oscillator, period 5. |
| 330 | tumbleronrichsp16 | B3/S23 | 18 × 13 | Oscillator, period 112. |
| 331 | p23rpentominohassler | B3/S23 | 30 × 31 | Oscillator, period 23. |
| 332 | p14piheptominohassler | B3/S23 | 57 × 46 | Oscillator, period 14. |
| 333 | boattoqueenbee | B3/S23 | 13 × 8 | Oscillator, period 2. |
| 334 | charitysp16 | B3/S23 | 12 × 12 | Oscillator, period 16. |
| 335 | 83p7h1v1 | B3/S23 | 26 × 26 | Active at generation 300 (moves or evolves). |
| 336 | p46edgeshooter | B3/S23 | 42 × 32 | Active at generation 300 (moves or evolves). |
| 337 | jasonsp11 | B3/S23 | 25 × 25 | Oscillator, period 11. |
| 338 | bunnies9 | B3/S23 | 8 × 7 | Active at generation 300 (moves or evolves). |
| 339 | p104gun | B3/S23 | 39 × 21 | Active at generation 300 (moves or evolves). |
| 340 | blockkeeper1 | B3/S23 | 47 × 36 | Active at generation 300 (moves or evolves). |
| 341 | p70piheptominohassler | B3/S23 | 53 × 56 | Oscillator, period 70. |
| 342 | p30honeyfarmhassler1 | B3/S23 | 29 × 22 | Oscillator, period 30. |
| 343 | newf176 | B3/S23 | 50 × 32 | Active at generation 300 (moves or evolves). |
| 344 | foxandclockcatalystexamples | B3/S23 | 33 × 33 | Oscillator, period 2. |
| 345 | 34p7onjasonsp22 | B3/S23 | 40 × 15 | Oscillator, period 154. |
| 346 | lwsslwssbounce | B3/S23 | 55 × 4 | Active at generation 300 (moves or evolves). |
| 347 | brainperturbsglider | B3/S23 | 22 × 14 | Active at generation 300 (moves or evolves). |
| 348 | symmetricalsynapsepredecessor | B3/S23 | 29 × 7 | Active at generation 300 (moves or evolves). |
| 349 | rephaser | B3/S23 | 20 × 13 | Active at generation 300 (moves or evolves). |
| 350 | octagon2onp68centuryhassler | B3/S23 | 31 × 24 | Active at generation 300 (moves or evolves). |
| 351 | p48longbunhassler | B3/S23 | 22 × 25 | Oscillator, period 48. |
| 352 | cisheavyweightemulator | B3/S23 | 16 × 7 | Oscillator, period 4. |
| 353 | angel_synth | B3/S23 | 46 × 15 | Oscillator, period 2. |
| 354 | p5bouncer | B3/S23 | 46 × 48 | Active at generation 300 (moves or evolves). |
| 355 | flybydeletiontub | B3/S23 | 33 × 16 | Active at generation 300 (moves or evolves). |
| 356 | p44picenturyhassler | B3/S23 | 45 × 45 | Oscillator, period 44. |
| 357 | p246glidergunrelative | B3/S23 | 42 × 39 | Oscillator, period 246. |
| 358 | unixon41p7.2 | B3/S23 | 18 × 18 | Oscillator, period 42. |
| 359 | p6thumbonbeluchenkosp13 | B3/S23 | 25 × 17 | Oscillator, period 78. |
| 360 | p76piheptominohassler4 | B3/S23 | 47 × 43 | Oscillator, period 76. |
| 361 | p144lumpsofmuckhassler | B3/S23 | 41 × 44 | Oscillator, period 144. |
| 362 | max155 | B3/S23 | 25 × 23 | Active at generation 300 (moves or evolves). |
| 363 | twinbeesshuttleon22p4.3 | B3/S23 | 41 × 14 | Oscillator, period 92. |
| 364 | p48piheptominohassler5 | B3/S23 | 54 × 41 | Oscillator, period 48. |
| 365 | fourblinkersaroundfourblocks | B3/S23 | 10 × 10 | Oscillator, period 6. |
| 366 | p48glidergunwithboatbit | B3/S23 | 31 × 20 | Oscillator, period 96. |
| 367 | unixoncharitysp16 | B3/S23 | 24 × 16 | Oscillator, period 48. |
| 368 | tripole | B3/S23 | 6 × 6 | Oscillator, period 2. |
| 369 | max151 | B3/S23 | 27 × 23 | Active at generation 300 (moves or evolves). |
| 370 | mwssandhwssdraggingblock | B3/S23 | 10 × 14 | Active at generation 300 (moves or evolves). |
| 371 | justyna_synth | B3/S23 | 55 × 41 | Active at generation 300 (moves or evolves). |
| 372 | xp2_6a88baiczx32 | B3/S23 | 8 × 7 | Oscillator, period 2. |
| 373 | 34p64 | B3/S23 | 21 × 21 | Oscillator, period 64. |
| 374 | coeship | B3/S23 | 10 × 9 | Active at generation 300 (moves or evolves). |
| 375 | moldonfirespitting | B3/S23 | 15 × 8 | Oscillator, period 12. |
| 376 | smallerp28gun | B3/S23 | 31 × 23 | Active at generation 300 (moves or evolves). |
| 377 | p246glidershuttle | B3/S23 | 60 × 50 | Oscillator, period 246. |
| 378 | pressurecooker | B3/S23 | 11 × 12 | Oscillator, period 3. |
| 379 | p160piheptominohassler | B3/S23 | 35 × 35 | Oscillator, period 160. |
| 380 | catereron36p22 | B3/S23 | 33 × 13 | Oscillator, period 66. |
| 381 | p20honeyfarmhassler7 | B3/S23 | 31 × 31 | Oscillator, period 20. |
| 382 | 180p8 | B3/S23 | 35 × 20 | Oscillator, period 8. |
| 383 | diehard30273 | B3/S23 | 32 × 32 | Active at generation 300 (moves or evolves). |
| 384 | p6shuttlewithblocks | B3/S23 | 17 × 17 | Oscillator, period 6. |
| 385 | p78lumhassler | B3/S23 | 53 × 52 | Oscillator, period 78. |
| 386 | p111rpentominohassler | B3/S23 | 49 × 49 | Oscillator, period 111. |
| 387 | p36trafficjam | B3/S23 | 36 × 21 | Oscillator, period 36. |
| 388 | p48toadsucker | B3/S23 | 37 × 54 | Oscillator, period 48. |
| 389 | eve | B3/S23 | 16 × 10 | Active at generation 300 (moves or evolves). |
| 390 | 34p14shuttleon34p20 | B3/S23 | 20 × 28 | Oscillator, period 140. |
| 391 | grandfatherproblemsolved | B3/S23 | 24 × 23 | Active at generation 300 (moves or evolves). |
| 392 | p21honeyfarmhassler120p7 | B3/S23 | 53 × 43 | Oscillator, period 21. |
| 393 | 54p94 | B3/S23 | 37 × 28 | Oscillator, period 94. |
| 394 | 54p3h1v0 | B3/S23 | 13 × 13 | Active at generation 300 (moves or evolves). |
| 395 | p38blinkerhassler | B3/S23 | 42 × 31 | Oscillator, period 38. |
| 396 | p15biblockhassler | B3/S23 | 19 × 24 | Oscillator, period 15. |
| 397 | 26p40 | B3/S23 | 17 × 14 | Oscillator, period 40. |
| 398 | longpiston | B3/S23 | 14 × 5 | Oscillator, period 2. |
| 399 | 104p32 | B3/S23 | 49 × 17 | Oscillator, period 32. |
| 400 | 44p10 | B3/S23 | 14 × 14 | Oscillator, period 10. |
| 401 | p44trafficlighthassler | B3/S23 | 36 × 53 | Oscillator, period 44. |
| 402 | pufferfish_synth | B3/S23 | 59 × 51 | Active at generation 300 (moves or evolves). |
| 403 | 258p3 | B3/S23 | 28 × 25 | Oscillator, period 3. |
| 404 | pipsquirter3 | B3/S23 | 15 × 13 | Oscillator, period 5. |
| 405 | catereron42p7.1 | B3/S23 | 17 × 14 | Oscillator, period 21. |
| 406 | prepulsarshuttle29v2 | B3/S23 | 27 × 18 | Oscillator, period 29. |
| 407 | transbeaconuponlongbookend | B3/S23 | 6 × 8 | Oscillator, period 2. |
| 408 | 138p7sparker | B3/S23 | 29 × 19 | Oscillator, period 7. |
| 409 | moldon34p14shuttle | B3/S23 | 15 × 19 | Oscillator, period 28. |
| 410 | p80honeyfarmhassler2 | B3/S23 | 59 × 27 | Oscillator, period 80. |
| 411 | p28twopondandtwoblockreaction | B3/S23 | 42 × 22 | Oscillator, period 28. |
| 412 | p7pipsquirterreflector | B3/S23 | 21 × 25 | Active at generation 300 (moves or evolves). |
| 413 | period45glidergun2 | B3/S23 | 33 × 21 | Active at generation 300 (moves or evolves). |
| 414 | x66_half | B3/S23 | 9 × 11 | Active at generation 300 (moves or evolves). |
| 415 | p36honeyfarmhassler2 | B3/S23 | 49 × 31 | Oscillator, period 36. |
| 416 | p12honeyfarmhassler | B3/S23 | 32 × 24 | Oscillator, period 12. |
| 417 | p20honeyfarmhassler4 | B3/S23 | 27 × 29 | Oscillator, period 20. |
| 418 | 86p5h1v1 | B3/S23 | 23 × 23 | Active at generation 300 (moves or evolves). |
| 419 | twoprelhasslers | B3/S23 | 24 × 16 | Oscillator, period 16. |
| 420 | p23piheptominohassler202304 | B3/S23 | 32 × 23 | Oscillator, period 23. |
| 421 | p104lumpsofmuckshuttle | B3/S23 | 54 × 41 | Oscillator, period 104. |
| 422 | xwsstagalong | B3/S23 | 25 × 19 | Active at generation 300 (moves or evolves). |
| 423 | 87p26 | B3/S23 | 17 × 16 | Oscillator, period 26. |
| 424 | p30lumpsofmuckhassler3 | B3/S23 | 35 × 29 | Oscillator, period 30. |
| 425 | p79picenturyhassler | B3/S23 | 50 × 53 | Oscillator, period 79. |
| 426 | 3c10piwave | B3/S23 | 45 × 29 | Active at generation 300 (moves or evolves). |
| 427 | barbershopreaction | B3/S23 | 20 × 16 | Oscillator, period 2. |
| 428 | cappedp42glidergun | B3/S23 | 32 × 23 | Oscillator, period 42. |
| 429 | p49bumperloop | B3/S23 | 40 × 40 | Oscillator, period 49. |
| 430 | p91piheptominohassler | B3/S23 | 44 × 42 | Oscillator, period 91. |
| 431 | tubeater1 | B3/S23 | 29 × 23 | Active at generation 300 (moves or evolves). |
| 432 | frutterfly | B3/S23 | 12 × 5 | Oscillator, period 4. |
| 433 | p5reflectorwithgliders | B3/S23 | 29 × 25 | Active at generation 300 (moves or evolves). |
| 434 | piportraitor | B3/S23 | 24 × 24 | Oscillator, period 32. |
| 435 | p25singlelumpsofmuckhassler | B3/S23 | 47 × 32 | Oscillator, period 25. |
| 436 | foxclockcatalystexamples | B3/S23 | 33 × 33 | Oscillator, period 2. |
| 437 | queenbeeturningreaction | B3/S23 | 10 × 11 | Oscillator, period 2. |
| 438 | backrake1puffer2phase | B3/S23 | 27 × 15 | Active at generation 300 (moves or evolves). |
| 439 | cribbage | B3/S23 | 32 × 21 | Oscillator, period 19. |
| 440 | p140uturnerloop | B3/S23 | 53 × 53 | Oscillator, period 140. |

### Tiled copies of the big library (kinds 441–578)

<!-- BAND_TILED3:START -->
_Kinds 441–578._
<!-- BAND_TILED3:END -->

The 138 tile-safe patterns of the big library, repeated across a fine grid — the high-resolution treatment, verified
bounded by the same tiled check.

| Kind | Source kind | Layout |
| ---: | ---: | --- |
| 441 | 141 | Tiled |
| 442 | 142 | Tiled |
| 443 | 145 | Tiled |
| 444 | 146 | Tiled |
| 445 | 150 | Tiled |
| 446 | 151 | Tiled |
| 447 | 155 | Tiled |
| 448 | 156 | Tiled |
| 449 | 158 | Tiled |
| 450 | 159 | Tiled |
| 451 | 160 | Tiled |
| 452 | 167 | Tiled |
| 453 | 169 | Tiled |
| 454 | 173 | Tiled |
| 455 | 175 | Tiled |
| 456 | 176 | Tiled |
| 457 | 177 | Tiled |
| 458 | 179 | Tiled |
| 459 | 181 | Tiled |
| 460 | 184 | Tiled |
| 461 | 187 | Tiled |
| 462 | 188 | Tiled |
| 463 | 190 | Tiled |
| 464 | 191 | Tiled |
| 465 | 193 | Tiled |
| 466 | 194 | Tiled |
| 467 | 195 | Tiled |
| 468 | 200 | Tiled |
| 469 | 205 | Tiled |
| 470 | 206 | Tiled |
| 471 | 208 | Tiled |
| 472 | 209 | Tiled |
| 473 | 210 | Tiled |
| 474 | 211 | Tiled |
| 475 | 213 | Tiled |
| 476 | 215 | Tiled |
| 477 | 216 | Tiled |
| 478 | 218 | Tiled |
| 479 | 222 | Tiled |
| 480 | 223 | Tiled |
| 481 | 233 | Tiled |
| 482 | 234 | Tiled |
| 483 | 235 | Tiled |
| 484 | 237 | Tiled |
| 485 | 238 | Tiled |
| 486 | 240 | Tiled |
| 487 | 242 | Tiled |
| 488 | 243 | Tiled |
| 489 | 244 | Tiled |
| 490 | 246 | Tiled |
| 491 | 252 | Tiled |
| 492 | 256 | Tiled |
| 493 | 258 | Tiled |
| 494 | 259 | Tiled |
| 495 | 262 | Tiled |
| 496 | 264 | Tiled |
| 497 | 272 | Tiled |
| 498 | 273 | Tiled |
| 499 | 276 | Tiled |
| 500 | 277 | Tiled |
| 501 | 278 | Tiled |
| 502 | 279 | Tiled |
| 503 | 280 | Tiled |
| 504 | 281 | Tiled |
| 505 | 282 | Tiled |
| 506 | 285 | Tiled |
| 507 | 286 | Tiled |
| 508 | 288 | Tiled |
| 509 | 291 | Tiled |
| 510 | 295 | Tiled |
| 511 | 297 | Tiled |
| 512 | 299 | Tiled |
| 513 | 301 | Tiled |
| 514 | 302 | Tiled |
| 515 | 303 | Tiled |
| 516 | 304 | Tiled |
| 517 | 307 | Tiled |
| 518 | 308 | Tiled |
| 519 | 309 | Tiled |
| 520 | 313 | Tiled |
| 521 | 315 | Tiled |
| 522 | 316 | Tiled |
| 523 | 317 | Tiled |
| 524 | 318 | Tiled |
| 525 | 319 | Tiled |
| 526 | 322 | Tiled |
| 527 | 323 | Tiled |
| 528 | 326 | Tiled |
| 529 | 327 | Tiled |
| 530 | 329 | Tiled |
| 531 | 331 | Tiled |
| 532 | 332 | Tiled |
| 533 | 337 | Tiled |
| 534 | 342 | Tiled |
| 535 | 344 | Tiled |
| 536 | 350 | Tiled |
| 537 | 352 | Tiled |
| 538 | 353 | Tiled |
| 539 | 356 | Tiled |
| 540 | 357 | Tiled |
| 541 | 358 | Tiled |
| 542 | 359 | Tiled |
| 543 | 360 | Tiled |
| 544 | 364 | Tiled |
| 545 | 366 | Tiled |
| 546 | 368 | Tiled |
| 547 | 372 | Tiled |
| 548 | 373 | Tiled |
| 549 | 375 | Tiled |
| 550 | 378 | Tiled |
| 551 | 379 | Tiled |
| 552 | 381 | Tiled |
| 553 | 382 | Tiled |
| 554 | 385 | Tiled |
| 555 | 386 | Tiled |
| 556 | 387 | Tiled |
| 557 | 393 | Tiled |
| 558 | 398 | Tiled |
| 559 | 400 | Tiled |
| 560 | 401 | Tiled |
| 561 | 404 | Tiled |
| 562 | 405 | Tiled |
| 563 | 406 | Tiled |
| 564 | 407 | Tiled |
| 565 | 408 | Tiled |
| 566 | 410 | Tiled |
| 567 | 411 | Tiled |
| 568 | 415 | Tiled |
| 569 | 416 | Tiled |
| 570 | 417 | Tiled |
| 571 | 420 | Tiled |
| 572 | 425 | Tiled |
| 573 | 429 | Tiled |
| 574 | 430 | Tiled |
| 575 | 434 | Tiled |
| 576 | 435 | Tiled |
| 577 | 436 | Tiled |
| 578 | 439 | Tiled |

---

## 6b. Tree scenes

_Trees: 10 kinds (0–9)._

[Back to contents](#contents)

*Related:* [section 4](#4-effect-catalogue-and-scheduling) · [section 6a](#6a-retro-game-scenes) · [section 13](#13-development)

Whole-screen tree scenes on a 300 s cycle, 60 s each (`trees_kind_duration_ms()`), drawn behind the flip cards with the
date line kept. The bird flocks are hidden while one is showing. Each scene is a pure function of (kind, phase,
scale, fade, seed), so the offscreen harness and `-effect trees:N` work unchanged. Kinds 0–4 are 2D scenes
(`src/trees_2d.c`); kinds 5–9 are 3D scenes (`src/trees_3d.c`), drawn by a small software 3D pipeline in that file
(perspective camera, z-buffered shaded cylinders and triangles, depth-sorted foliage sprites, ray-cast ground, fog)
into a buffer of at most 720 px on the long side that is uploaded as one texture. `src/trees_gallery.c` dispatches.

| Kind | Scene |
| ---: | --- |
| 0 | Moonlit oak: a swaying oak under a big moon, with drifting clouds, mist, falling leaves and fireflies |
| 1 | Sakura pond: a cherry tree leaning over a still pond, with reflections, ripples, petals and rising lanterns |
| 2 | Autumn day to dusk: a maple turns colour and sheds its leaves while the sky slides from gold to dusk |
| 3 | Aurora pine forest: snowy pines in parallax under a per-pixel aurora, with a cabin, chimney smoke and snow |
| 4 | Spirit tree: a bioluminescent tree with glowing roots, pulsing veins, hanging vines and fireflies |
| 5 | Moonlit oak in 3D: the camera orbits a 3D oak on a hill, with fireflies |
| 7 | Ancient hollow tree: the camera climbs the trunk past a lantern-lit hollow into the crown |
| 6 | Pine forest fly-through: fog, falling snow and shafts of moonlight |
| 8 | Cherry-blossom pond in 3D: a grove with a mirrored pond, lanterns and falling petals |
| 9 | Growth time-lapse: a sapling grows branch by branch under an aurora, then the sun rises |

---

## 6c. Fish scenes

_Fish: 26 kinds (0–25)._

[Back to contents](#contents)

*Related:* [section 4](#4-effect-catalogue-and-scheduling) · [section 6b](#6b-tree-scenes) · [section 13](#13-development)

Whole-screen underwater scenes on a 300 s cycle, drawn behind the flip cards with the date line kept — each a
little deep-sea documentary: a focal animal with real behaviour, supporting life, undulating terrain and a
looping narrative beat. Every kind runs 60 s (`fish_kind_duration_ms()`) — the Megapina hunt and the
cucumber feeding loop inside that minute like every other scene's beat. While one is showing the whole sky stands down: bird flocks hide, and weather
(rain, snow, fog, lightning, aurora), the sun, stars, falling leaves and petals, sky battles, rare sky events
and the foreground particles all dim with the scene's own fade (`fish_event_fade()`), easing back as the water
fades out. Each scene is a pure function of (kind, phase, scale, fade, seed). `src/fish_gallery.c`
dispatches the gallery; the bounded-resolution, per-pixel material renderer in `src/fish_photo.c` —
implicit antialiased surfaces shaded per pixel, seeded materials (`-seed` changes cobbles, spots,
grain and flora), a small cache of streaming textures — covers kinds 0–2, 5, 6, 8, 9, 11, 13–15, 19,
20 and 23/24, with the vector renderer as a fallback on texture-allocation failure. Kinds 3, 4, 7,
10, 12, 16, 17, 18 and 21 keep their painted vector art by request, as does the whimsical 22.
Shared helpers include a smooth
vertex-gradient water column, soft-edged god rays, marine snow, gradient
depth fog, a wavering surface line with light pooling beneath it, dancing caustic nets on sunlit floors
(`caustic_net`), undulating floors (`floor_h`/`floor_undulate`), lumpy boulders, soft light pools
(`soft_glow`), swaying kelp ribbons, and shaded fish that rotate as one body — their torsos are single
smooth quad-strips with true gradient countershading (dark back ramping through flank to pale belly),
a dorsal rim light and a shoulder specular, forked beating tail rooted inside the body, fins, gill line,
eye. Fish swim in burst-and-coast rhythms (`swim_effort`/`swim_distance`/
`swim_beat`), hover with small hesitations (`hover_dart`), turn edge-on instead of mirroring in place
(`turn_face`), and jet like real squid and jellies (`squid_jet`). Moving animals always enter and leave off
the screen edges — nothing teleports or vanishes in view. The water is cold and real — hunting packs, the
abyssal dark, a whale fall. (Kind 22 is the one exception: it is deliberately whimsical.)

| Kind | Scene |
| ---: | --- |
| 0 | Kelp forest: a kelp bass patrols its territory in bursts while two depth layers of silver fish thread the stalks; rockfish hold by the holdfasts; every ~32 s a shadow passes and the forest freezes |
| 1 | Sardine run: a vast bait ball churning in sheared lanes — inner fish wheel faster than the rim, each on its own lazy glide clock; every ~30 s a tuna cuts the lower edge, the ball flash-expands and a vacuole opens around it, then re-forms; a far ball wheels the other way |
| 2 | Barracuda pack: cuda holding station over a rocky reef edge watching nervous fry; one drops below, hangs, lunges through them — the fry flash outward — then brakes, turns edge-on and glides back to its station, never leaving the frame |
| 3 | Reef at night: moonlit brain-coral domes, staghorn, a sea fan, cleaner shrimp; a moray emerges from her crevice on a 36 s clock, strikes a cardinalfish, swallows, retreats |
| 4 | Jellyfish drift: moon jellies pulse-jetting up through violet dusk — squeeze, surge, sink, refill; a big focal jelly carries three juvenile jacks under its bell; a comb jelly glimmers far off |
| 5 | The anglerfish: a female Melanocetus hovering over the abyssal plain, her illicium arcing forward with a glowing esca that lights her own face; a curious lanternfish approaches in stages and is taken |
| 6 | Shark pass: a blue shark cruising in ease-glide rhythm, pilot fish escorting, remoras riding — one detaches, swims a circle, reattaches; a second shark crosses far below |
| 7 | Tide pool: a whole shallow world — bowl of sand with a living caustic net (a connected web of light ridges, not scribbles), rock walls with mussels and barnacles, surf grass, anemones, a sculpin that flicks and settles, shrimp, a hermit crab, a blenny in a hole. Every 24 s a surge washes through as a VISIBLE soft band crossing left to right: the grass bends as the front passes, the sculpin braces low with pectorals spread, the blenny ducks into its hole, and the shrimp are carried and lifted by the wash before settling back |
| 8 | Salmon run: close, procedurally shaded Atlantic salmon with subtle scale/spot materials and rear-body swimming; a female on her redd, a male beside her, a station-holding run, and an upstream leaper over an irregular river-cobble bed |
| 9 | Whale fall: the deep floor under a breathing submersible light — rostrum skull, vertebrae, curved ribs, bacterial mat, osedax; hagfish tie knots and slide them along their bodies; far bone piles, rattail silhouettes |
| 10 | Octopus den: a 32 s loop — breathing, a translucent web skirt sagging between her arms, one arm reaches out to touch a boulder and recoils, a dark flush travels down her skin, she jets a short move, then crawls back to the den |
| 11 | Reef squid: two Caribbean reef squid over a sunlit rubble bed, with per-pixel mantle/chromatophore shading, undulating lateral fins, eight curved arms and two feeding tentacles; slow arms-first hovering reverses into mantle-first jets, reef fish scatter, and one squid startles and inks |
| 12 | Hydrothermal vents: black smokers with heat shimmer, bacterial mats, tube worms that retract; every ~18 s a vent gusts and the pale crab hunkers, then scuttles and picks again |
| 13 | Sargasso: chained weed rafts with stems and berries, deep weed shadows with a shark threading through; a frogfish grips a raft, lure waving, and snaps at a shrimp — and misses; a camouflaged crab rides along |
| 14 | The wreck: a canted trawler in dirty water — green-grey murk, drifting silt banks, visibility falling off at the edges — curved five-strake hull, rust streaks, barnacles, two-tone deckhouse and mullioned wheelhouse, funnel, broken mast with derrick and net, torn stern with fish inside, three portholes (one still green), a wanderer inspecting the bow |
| 15 | Plankton bloom: blue fire over a reef silhouette — a fish patrols a figure-of-eight in bursts, turning edge-on; every flick detonates light and the wake hangs glowing; plankton remember where it has been |
| 16 | Turtle crossing: a leatherback in stroke-synced surge — two powerful sweeps then a long glide, flippers holding raised; a remora rides motionless; jellyfish drift ahead |
| 17 | Eel garden: sixty eels rise from undulating sand; every ~22 s a ray's winged shadow sweeps the floor and the eels duck in a travelling wave, re-emerging slowly; wrasse patrol and eels flinch locally |
| 18 | Ice dive: a jagged ice ceiling with three bright leads, a brinicle, ice keels; icefish hover and dart; a seal undulates across, hesitates under the middle lead to breathe, then cruises off |
| 19 | The trench: hadal dark over noduled sediment; a snailfish patrols terrain-following, rippling, turning edge-on, dipping to peck a bait fall that boils with amphipods; a second snailfish hangs far above |
| 20 | Megapina: the bigfin squid hunting in the bathyal dark — the water sinks toward black with depth and a vignette closes the edges in; all ten identical arms hold the elbow (outer ones wide and angular, inner ones drooping, as in the ROV footage), a prey fish drifts into the curtain, the arms part and two whips close on it tip-first over a slow multi-second coil, the prey is drawn up into the flushing mantle, then stillness returns; a far animal barely shows in the distance |
| 21 | Megapina: ROV view: the same hunt through a rover's camera — lamp-lit animal, snow blowing past, navigation display overlaid: depth, heading, temperature, compass tape, crosshair, REC dot and timecode |
| 22 | Bancho, David and Duff: a whimsical Blue Hole day trip — Dave, a big jolly diver, paddles the reef with his harpoon; Bancho, wiry and buff in his chef whites and red bandana, rises out of a giant sushi roll slicing as he drifts; Duff the gun mechanic — same heavy build, orange jumpsuit, wrench in hand — loops around them both; bubbles, sparkles, a paper boat, sushi rain |
| 23 | California sea cucumber: Apostichopus californicus, camera-close on a cold sediment plain — a large warty red-orange holothurian creeping on a slow peristaltic wave, tube feet working the sole, a crown of peltate tentacles sweeping sand to the mouth; kelp fronds sway in the green-gold light, a rockfish holds station for scale, a hermit crab crosses the foreground |
| 24 | Black sea cucumber: Holothuria atra on a bright tropical sand flat — a long smooth charcoal cylinder dusted with a fine film of sand, low sparse knobs, tentacles dabbing the sediment; coral rubble and a lit coral head, small damselfish flicking in the shallow water above. The still centre of a busy reef |
| 25 | The anglerfish, painted: the original line-art lure scene kept as its own kind by request — a female Melanocetus rim-lit over the abyssal plain, illicium arcing forward with a glowing esca, a lanternfish approaching in stages over ~32 s and taken; the painted companion to the photographic kind 5 |

---

## 6d. Moon scenes

_Moon: 12 kinds (0–11)._

[Back to contents](#contents)

*Related:* [section 4](#4-effect-catalogue-and-scheduling) · [section 6c](#6c-fish-scenes) · [section 13](#13-development)

Whole-screen night scenes on a 300 s cycle, the moon as subject — each a small honest study of one lunar
mood. Most kinds run 60 s; the phase cycle and the eclipse run 150 s so the whole event plays out
(`moon_kind_duration_ms()`). While one is showing the sky stands down exactly as it does for the fish
water: bird flocks hide, weather, the sun, stars, leaves and petals, sky battles, rare sky events and the
foreground particles dim with the scene's own fade (`moon_event_fade()`). Each scene is a pure function of
(kind, phase, scale, fade, seed) in `src/moon_gallery.c`, built from shared helpers: a banded night-sky
gradient, a seeded star field that dims inside the moon's glare, soft halos, drifting cloud banks, ridge
silhouettes, and a still sea with a broken moon path. The moon itself is phase-correct: the terminator is a
true ellipse (`cos(2π·phase)` across each row), the maria sit roughly where the real near side puts them,
craters catch a lit rim on the limb-facing edge, Tycho throws faint rays, the limb darkens toward the edge,
a slow libration wobble slides the face, and earthshine keeps the dark side readable. Moving things enter
and leave off the screen edges — nothing teleports.

| Kind | Scene |
| ---: | --- |
| 0 | Full moon over a still sea: a high silver disc, a broken path of light on the water, two headlands; a slow cloud bank dims the path as it crosses the moon's column |
| 1 | The phase cycle (150 s): one synodic month in 120 s — new to crescent to quarter to gibbous to full and back, the terminator a true ellipse; earthshine keeps the dark side visible through the new moon |
| 2 | Harvest moon: a huge amber disc rising out of a wheat field, heat-haze at the horizon, drifting chaff, a combine parked at the field edge |
| 3 | Moon through cloud: a bright disc behind a fast procession of torn banks; silver linings flare where a bank's edge crosses the disc |
| 4 | Earthshine: the old moon in the new moon's arms — a thin waxing crescent, the dark disc glowing blue-grey from Earth-light, Venus bright beside it, one thin path on the sea |
| 5 | Supermoon: a perigee full moon a third again larger than usual over a city skyline, lit windows, a plane's blinking nav lights crossing high |
| 6 | Wolf moon: a cold January full moon over snow fields and black pines; a wolf on the near ridge lifts its head and howls on a 26 s clock, snow drifting through the moonlight |
| 7 | Lunar eclipse (150 s): a 90 s clock — the umbra's curved edge bites across the disc, totality turns it copper-red with a turquoise ozone fringe, the stars come out as the moon dims, then the light returns |
| 8 | Moonrise time-lapse: a whole night in 100 s — the moon climbs from behind the far ridge, amber and huge at the horizon, cooling and shrinking as it rises, its path stretching across the sea |
| 9 | Tidal moon: a low gibbous moon over a mudflat estuary; the tide answers it on a 60 s clock — the water line climbs and falls, the moon path stretches, a moored boat rises and settles |
| 10 | Bats' moon: a big low moon behind a ruined abbey's broken pointed arch; bats cross the disc in loose streams on their own clocks, ivy stirs on the stone |
| 11 | Cold moon walk: a high small moon drifting over a frozen lake; ice cracks catch its light in long seams, a fox's track line crosses the foreground, mist creeps along the far shore |

---

## 6a. Retro game scenes

_Retro: 13 kinds (0–12)._

[Back to contents](#contents)

*Related:* [section 4](#4-effect-catalogue-and-scheduling) · [section 5](#5-demoscene) · [section 13](#13-development)

Whole-screen homages to classic games, one scene per kind, drawn in `src/retro_gallery.c`. Each kind carries its
own scripted length (`retro_kind_duration_ms()`), so a kind runs exactly as long as its script needs; kinds
without an entry get the retro type length of 90 s. New scenes are appended at the end so existing kind numbers
never move. Kinds 5–8 are the intruder-alert family: they are **never picked by the normal schedule** — they
fire only on SIGUSR1/SIGUSR2 or an explicit menu play / `-effect` item (see **Remote intruder alert** in
section 2).

Kinds 0 and 1 are reference scenes in the older Amiga EHB-palette style, kept as a base to build from and likely
to be removed eventually. Kind 2 begins the going-forward style, drawn the way an Amiga game actually drew its
screen: a CPU-side 320×200 framebuffer of indexed palette colours (a 64-entry palette matched to the real game's
screenshots — vivid speckled green, cream thatch, red tile and grey slate roofs, stone grey, parchment tan),
uploaded each frame and stretched to the window with nearest-neighbour scaling. Shading is 2×2 dithering between
two palette entries — no gradients, no anti-aliasing — and sprites are small front-view pixel maps with thick dark
outlines. The road is a straight vertical band of grey cobbles lined with stone curbs that the camera tracks in
depth, so the world streams toward the viewer. Props come in three varieties each — round, fir and elm trees;
thatch cottages, red-roofed townhouses and grey stone buildings — and the verges are dressed with rocks, shrubs,
stumps, mud patches, wildflowers, daisies, tall weeds, grass tufts and a bee, with a creek crossed on a plank
bridge, a cobbled lane
branching through the village, and a felled-log barricade blocking the north road after the goblins take the
bridge. The sky carries a sun by day and a half moon at night, a black cat sits outside one of the first
houses, and a worm wiggles up from a hole in the grass. Props appear fully formed right on the horizon, with no fade or dissolve;
buildings reach a row or two higher than trees. The horizon is softened by a dithered haze band and a pale shore
strip. The bottom bar is laid out like the reference screens: a parchment text panel (with the stat line
Brv/Lck/Knd/Vit/Wlth), a two-column grid of blue and green verb buttons, and the current date drawn straight on
the dark stone at the right, in the same format as the main date line but without the year ("Thursday," /
"17 December" on two centred lines). The narration speaks to the player as
"you". Everything in the bar — the message, the verb buttons and the stat and date lines — is set in the
original hand-placed 5×7 bitmap font (kept verbatim in `dev/tools/cine_font_5x7.inc`, quirks and all, with a
descender tail drawn below the `g` in the message; letters are spaced by their inked width plus 1 px (spaces 4 px) so they never touch, and the message wraps by pixel width); no
typeface is loaded, so the app and the offscreen harnesses render identically. While a framed cinematic
(kind 2 or 3) is on screen the clock cards stay but the date line hides and the bird flocks stay off screen —
those scenes are framed game screens; the open-world reference kinds keep both. Pressing **t** (the date
toggle) overrides the automatic hiding: once you have toggled the date yourself, your on/off choice is
respected even during the cinematics.

| Kind | Scene | Length | What it shows |
| ---: | --- | ---: | --- |
| 0 | The Faery Tale Adventure | 40 s | A top-down island in the Amiga's 32-colour palette: grass, forest, mountains and water from value noise, a village of red-roofed houses, and the hero walking a loop between village, forest and mountains. A day/night cycle shifts the palette, clouds drift over the world, and a compass rose sits in the corner. |
| 1 | The Twilight Approach to Tambry | 40 s | An oblique diamond-tile field filling the whole screen, with the hero wandering a slow figure-eight across the coastal plain toward Tambry — thatched cottages with top-down roofs and side-on walls, trees casting semi-transparent shadows, and the deep blue coast with animated ripples and bubbles. The sun sets over the scene: the sky turns orange, the greens darken, and night starts to fall. |
| 2 | The Hero Arrives at Tambry at Dusk | 90 s | A scripted cinematic matched to the real game's screenshots, narrated to the player as "you", one continuous shot down a straight grey-cobble road in six beats: you start in your crowded home village of Tambry — split-rail fences, a well, a cart and haystacks among the houses — follow the old stone road north over a plank bridge across a scenic creek (where a duck floats by) and a cobbled village lane, past smoking cottages, firs, elms, rocks, stumps, mud, wildflowers, daisies and weeds with a bee buzzing past (one tree carries a single apple, and a worm wiggles from a hole in the grass), then stop to chat on the road just left of centre, standing close to a waving villager who has come out of his house ("The road to the castle is closed. The goblins have taken the bridge."), hear the reply ("Then you must find another way north."), walk on toward a goblin-held bridge over a dark moat, felled logs and two goblins across the deck, while a big ominous castle with crenellated towers and rippling flags grows nearer on the horizon — a solid colour that matches the sky while it is far off and turns pale grey stone as he approaches — and the buildings thin out to none along the final stretch, as the sky deepens to indigo, the windows glow and stars come out ("Somewhere to the north, past the dark water, the goblins wait."). A sun rides the sky by day and a half moon by night, and a black cat sits outside one of the first houses. Buildings and trees appear fully formed right on the horizon, never overlap, and slide off behind the bar; the creek and the moat carry a still outer shore that does not move with the water. The hero wears a black belt and carries a sword; the whole bar — message, verb buttons, stat line and the current date without the year drawn centred on the dark stone — is set in the original 5×7 bitmap font (`dev/tools/cine_font_5x7.inc`), with a descender tail drawn below the `g`. The scene eases in and out by blending over the backdrop at the scheduler's fade rather than fading through black, and while it shows the clock cards stay but the date line and bird flocks hide. Lighting is a palette swap, not per-pixel interpolation. |
| 3 | The Crossroads Outside Elvenwood | 90 s | The same framebuffer, palette, 5×7 UI bar and village props as kind 2, but turned sideways: a rain-soaked evening at a crossroads where the road lies ACROSS the screen as a band of fixed rows of trodden mud, cart ruts, stone edging and puddles that hold the grey sky, so the camera pans along it in world x and the world streams past from the side. Six scripted beats narrated to the player as "you": a hooded bandit on foot stops ten paces off and asks, very quietly, if a woman in a mud-stained cloak — seated on an overturned cart wheel with her back against a dead birch, a spilled satchel and a cracked pocket watch at her feet — has anything worth taking; you come in from the right and draw your sword (the same hero sprite, now with the blade raised overhead); he flinches and runs off into the treeline in three strides, kicking spray out of the puddles; she does not thank you, just holds out the watch ("It is broken. I cannot fix it and I cannot throw it away. Take it."), its hands showing the current local time; then she tucks the letter away and walks up the right-hand lane toward the lamp-lit roofs of Elvenwood while the camera pans with her and you follow at a distance. Two lanes branch off the junction, a fir wall lines the far bank at half parallax, a leaning finger post names the crossroads, and a single lantern throws the only warm light. The whole scene is built from dithered palette bands: a low cloud deck with a dying amber break, two-layer rain (dim behind the cast, bright in front) on a fixed wind angle, and a wet sheen over the road. A horse snorts in the treeline after he is gone. It eases in and out over the backdrop at the scheduler's fade like kind 2, and hides the date line and birds while it shows. |
| 4 | Joker Money | 90 s | The parade scene from Batman, pixel art on the same 320×200 framebuffer but with its OWN UI, modelled on Ocean's Batman: The Movie (Amiga, 1989): a black panel with a double cyan frame, the BATMAN wordmark, a yellow SCORE readout that climbs with the money in the air, three Joker-head lives icons, a B/G/M gadget selector and the date in dim cyan — NOT the Faery Tale parchment bar. Gotham at night: three depth bands of flat-roofed towers with lit windows, water tanks and masts, stars, two searchlights sweeping dithered beams. A loudspeaker promises money for everyone — then it rains money: 110 banknotes in three depth layers flutter down on fixed sway-and-flip paths, turning edge-on as they fall, and EVERY bill carries the Joker's grinning face (green hair, white face, red grin — his fake money, not real currency). The Bat-Signal switches on as the rain begins: a dithered beam from a rooftop projector to a flickering disc on the clouds with the bat silhouette inside. The Dark Knight himself watches from a rooftop ledge at the left — grey suit, black cape rippling in the wind, cowl with ears, gold belt, the bat on his chest — and steps off the ledge for the last beat. The crowd along the bottom bobs and throws its arms up grabbing, the street papers over with landed notes, and in the fourth beat the parade float rolls in from the right: a purple-and-gold trailer with chasing marquee bulbs, the Joker's face ten feet tall on the billboard, and the man himself in purple suit and orange shirt waving arms-wide beside it. Five narrated beats typed in white inside the panel, ending on a very quiet ticking. Loops over 90 s and blends over the backdrop at the scheduler's fade like kinds 2–3. |
| 5 | Intruders Detected | 180 s | The red alert, dead serious — a real security console, no gags. Pixel art on the same 320×200 framebuffer with its OWN red-framed console UI — SECURITY wordmark, a THREAT bar that fills as the contacts close, three P/S/C status lamps that light one by one, a LOCKDOWN countdown in the alert's bright red that flashes white in its last five seconds, and the message INTRUDERS DETECTED typed in bright red with a blinking cursor (no narration). Everything moves or flashes: two klaxon domes with rotating hot spots and tight dithered glows (no theatrical beams — this is a real alarm, not a premiere), the whole screen pulses red (faster and jittering on the final beat), red-and-black hazard tape crawls above the console, and a radar sweeps with a dithered afterglow trail over three intruder blips that flare white and bracket when painted, closing on the bright red core. Every pixel of the red alert is red — the reds are zero-green crimson (224,0,16 / 255,24,40) so even a warm-shifting display cannot read them orange, and the old amber accents (WARNING, countdown, radar core) now use the alert colour. Five beats: WARNING spin-up, the big 2× INTRUDERS DETECTED headline hard-flashing with a chasing underline, CONTACTS/RANGE tracking, the lockdown countdown with ALL HANDS TO DEFENCE STATIONS blinking, and the final six seconds at full tempo. Fires remotely on SIGUSR1, which slams it on at full strength (no fades; info overlay hides, clock cards stay) for a timed 3-minute red stage, then steps down to the yellow alert (kind 6) for 3 more minutes before the schedule returns; another signal restarts the sequence, a menu play or reset releases it early. The 50 s script loops inside each stage. Never picked by the normal schedule — signal or explicit play only; a played run lasts 3 minutes. Hides the date line and birds; the orange sunset wash is suppressed while it shows, but all other sky effects keep running over it. |
| 6 | Intruder Alert (yellow) | 180 s | The lower-level alert: the same security console in YELLOW instead of red — yellow klaxon glows, hazard tape, radar sweep, blips, frame and THREAT bar, and its own yellow-tinted room (background, grid, panel, steel) so the whole scene reads yellow, never orange — with the headline and console message reading INTRUDER ALERT. The klaxon tempo is slower (0.65×): urgent, not yet critical. Same five beats, same 50 s script, same sunset suppression with the other sky effects running. Fires remotely on SIGUSR2, at full strength for a timed 3 minutes and then straight back to the schedule (info overlay hides, clock stays); a SIGUSR1 red alert also steps down to this yellow stage for its final 3 minutes. Never picked by the normal schedule — signal or explicit play only; a played run lasts 3 minutes. The two-level trigger for wiring into a security system (motion at the fence = yellow, actual break-in = red). |
| 7 | Intruder Alert (yellow, offset) | 180 s | The same yellow lower-level alert as kind 6, but running half a sweep out of phase (t + 1.9 s): two screens side by side never flash in lockstep, so a multi-display installation reads as independent klaxons rather than one mirrored image. Identical UI, tempo, beats and 50 s script looping inside the 3-minute window. Like the whole alert family (kinds 5–8) it is never picked by the normal schedule — only an explicit menu play or -effect item shows it. |
| 8 | Intruder Alert (critical) | 180 s | The maximum-severity red alert: the same console as kind 5 but reading INTRUDER ALERT, at 1.5× klaxon tempo — faster beacon rotation, faster pulse, faster headline strobe, harder jitter on the final beat. For when they are definitely inside. Same 50 s script looping inside the 3-minute window, same sunset suppression with the other sky effects running. Reachable from the menu or -effect retro:8 (the signals fire kinds 5 and 6); like the whole alert family it is never picked by the normal schedule. |
| 9 | Bozo's Night Out | 90 s | An original C64-style night out in the spirit of the 1984 Taskset game — our hero is Reg, not Bozo. True VIC-II palette on the shared 320×200 framebuffer, with the game's signature beer-mug meter up top (PLAYER 1, a pint count fixed within each beat that only ever climbs as he gets drunker — 5 at the pub, 17 on the street, 28 in the park, 40 at the collision, and only the hospital resets it to 2 — with four rows of mugs that fill to match). Five narrated beats typed in the bottom bar: Reg at the pub bar with the winking fruit machine, then the stagger home past Gibbo's Joint (lit windows, the sign, pedestrians passing the other way on their own paving row), then the park where a pink elephant falls into step beside him (only Reg sees it — and at the end of the beat it walks off the right edge, it does not vanish), then the collision with a pedestrian (both tip and drop into their down positions across a second — no pose-snap) and the circling stars, and finally the hospital bed under a GET WELL SOON banner with the drip beeping and the pint meter reset to 2. Sprites never overlap — boots move with the legs, lanes stay apart, the stars circle above the fallen. The narration is dry and fond — "He has seen worse on a number 38 bus." The bottom bar carries the typed narration with the local date at bottom right, like the other retro scenes. Loops over 90 s and blends over the backdrop at the scheduler's fade. Preview: `dev/captures/bozo-beats/shot2-stagger.gif`. |
| 10 | Bozo's Night Out: The Taxi Home | 150 s | The sequel, a cinematic in two movements. Movement one (0–90 s): a YELLOW cab heads north up a straight road, shot like the retro:2 cinematic — the camera tracks the road in depth, tarmac and verge stream toward the viewer, lamp posts pop over the horizon and slide past. Reg is in the back; the cabbie talks; the pink elephant rides the roof rack (only Reg sees it, and the cabbie charges two pounds for it). The elephant leaves by moving: it hops off the roof beside the cab and ambles out of frame before the camera switches — nothing flashes out of existence. Movement two (90–150 s): the cab pulls up outside home and the camera SWITCHES to the street — Reg, fed on chicken and kimchi and at peace with the world, deals the damage in a scrap (the bloke walks in from off-screen, tips and drops across two seconds, and LIES on the pavement to the end), and the dazed BIRDS fly in from the right edge and circle the OTHER guy's head (the dazed-one rule; this time Reg is the dealer), then freeze at their exact circling positions, wings still. Reg walks to the door, stands in the lit doorway, and goes in — the door light dies with him and the top window goes off. FARE meter header (fixed per beat), dry narration in the bottom bar with the local date at bottom right like the other retro scenes, VIC-II palette, 320×200 framebuffer, nothing overlaps. The narration is specific and human — "the elephant, a captive audience, says nothing, which is the correct review." Loops over 150 s. Preview: `dev/captures/bozo-taxi/all-beats.png`. |
| 11 | Pelham 1-2-3 | 90 s | A mashup of Factorio rail logistics and The Taking of Pelham 1 2 3 (1974), drawn against the reference shots in `dev/captures/pelham/` (muted olive grassland, desert sand, a teal pond, a maroon locomotive with a red cab, grey-brown wagons, tan catenary wire). A closed rail loop with one dead-end spur carries a consist that is ONE rigid body: every car is sampled from the same arc-length parameterisation at a fixed spacing behind the head, so cars can never separate, overlap or come apart. Six beats: the train waits at the PELHAM 1-2-3 stop and runs the loop; a monochrome 1974-film cab cut (Mr Blue in bowler, round glasses, bow tie and houndstooth coat levelling a gun at the capped motorman beside a "73" board, with film grain and a scratch); a desert stretch with catenary poles and a purple inserter junction; a hostage wagon sitting on the dead-end spur under a red NO PATH; a second cab cut where Mr Blue sneezes and the dead man's handle does exactly what it was built to do; then the run home, where a runner crossing the line is struck, comes apart, reassembles and tips his cap — the only permitted disassembly in the scene. The bottom bar is split: a Factorio stop panel on the left (stop name, WAIT countdown, cargo chips, signal lamps) and an MTA dispatch board on the right (train ID, occupied-block strip, the $1M T-minus clock, the local date). Loops over 90 s and blends over the backdrop at the scheduler's fade. |
| 12 | Pipe Dream | 90 s | The Assembly Line / Lucas Arts puzzle (1989), played to a win on the shared 320×200 framebuffer in an Amiga blue-grey palette: a 10×7 grid, an amber start tap at the west edge, a red drain at the east, and a Workbench-grey side panel with the five-piece NEXT queue, score, level and a green flow meter. A player's white corner-bracket cursor lays sixteen pieces — straights and elbows, flanged steel tubes with lit edges — always four cells ahead of the toxic green ooze, which flows from the tap through every placed piece to the drain. The route is scripted and verified connected: every piece joins the chain, nothing ever leaks (the no-glitch rule). Six beats, no narration - the game speaks for itself: the empty board and the cold tap; the first pieces land as the tap starts to drip; the ooze flows while the player builds ahead; a near-miss where the queue offers a wrong piece, the cursor pulls back, discards it and the right one lands; the home stretch with the drain in sight; then the drain fills green and a LEVEL COMPLETE requester tallies the bonus while the cursor rests. There is no bottom bar at all - the game fills the screen to the bottom edge, the side panel running full height. Loops over 90 s and blends over the backdrop at the scheduler's fade. |

---

## 7. Hill events and the stair walker

[Back to contents](#contents)

*Related:* [section 4](#4-effect-catalogue-and-scheduling) · [section 10](#10-atmosphere-foreground-long-scene-world-jump-alien-weather-and-screen-fade) · [section 11](#11-season-and-weather)

- `hill_event` has 321 kinds, described in the generated table in [section 7a](#7a-hill-event-kinds-generated). Kind 300 is the stair walker.
  The random hill pool deals the other 320 kinds uniformly; kind 300 keeps its own timed appointment below
  (it still plays on demand with `-effect hill_event:300` or the menu).
- The walker is a charcoal figure in one of 20 hat designs, chosen once per occurrence. The hat is all black,
  has no band, and is tilted 14 degrees. About one figure in five carries a brown walking cane.
- The feet alternate, each planted on alternate treads and hovering above them, so the walk never touches the
  stairs. The walker starts standing on the top step, holds through the 4-second fade-in and about one more
  second, then walks down.
- Stairs are orange (most often), mustard, blue or green, chosen once per occurrence, and darken as the sun sets.
  Pink is not used. The sun crosses the sky slowly, with a steady halo of six discs, 32 spikes, 16 rays,
  expanding rings, a ring of 24 dots and a shaded disc. Nothing pulses or flickers.
- `stair_walk` is a separate timed effect: one run per 40-minute slot, starting at a random point in the slot,
  lasting 50 seconds, at top priority so nothing blocks it. This is the walker's only scheduled appearance —
  the random hill pool no longer deals kind 300 — so it keeps about one appointment every 40 minutes.

### 7a. Hill event kinds (generated)

<!-- HILL:START -->
Kinds 0-320, in the order of `hill_event_kinds[]` (`src/hill_events_02.c`). Kind 300 is the stair walker. Total: 321 kinds.

| Kind | Name | What it shows |
| ---: | --- | --- |
| 0 | Village | A village of small houses: windows light up one by one, chimneys smoke, and a church tower stands in the middle. |
| 1 | Caravan | A line of travellers with lanterns walks along the ridge. |
| 2 | Turbines | Wind turbines rise on the ridge and begin to turn, with red lights blinking on top. |
| 3 | Lanterns | Paper lanterns float up from the hills, swaying as they climb and fading near the top. |
| 4 | Campfire | A tent and a campfire at the edge of the screen; two figures sit by the fire and sparks and smoke rise from it. |
| 5 | Bloom | Glowing plants along the ridge: waves of light pass through them, with a few that are much bigger than the rest. |
| 6 | Herd | A herd of four-legged animals walks along the ridge, a calf at the back. |
| 7 | Volcano | A volcano on the middle ridge at one edge of the screen. It grows, its crater begins to glow, and it erupts: lava is thrown in arcs, lava runs down the cone and an ash cloud rises and drifts. |
| 8 | Beacons | A chain of signal towers on the ridge lights up one after another, each sending a searchlight beam into the sky that sweeps slowly from side to side. |
| 9 | Fireflies | Fireflies drift over the ridge and blink on and off at their own pace. |
| 10 | Kites | Kites on strings: small figures stand on the ridge and let kites climb, sway and trail ribbons. |
| 11 | Fireworks | Fireworks: shells climb from the ridge, burst into rings of sparks that fall and fade. |
| 12 | Train | A train with lit windows follows the ridge, its engine puffing smoke and shining a headlight ahead. |
| 13 | Rocket | A rocket on a gantry vents steam, ignites and climbs out of the top of the screen on a column of smoke. |
| 14 | Abduction | A flying saucer glides in, hovers and beams up a cow, then leaves. |
| 15 | Geysers | Geysers erupt one after another: a water column, arcing drops and steam. |
| 16 | Stones | A circle of standing stones: runes wake up on them one by one, then a pillar of light rises from the middle with motes spiralling up it. |
| 17 | Ferris | A lit Ferris wheel rises on the ridge and turns, its gondolas and rim lights blinking. |
| 18 | Observatory | A small observatory: the dome slit opens and a laser guide star beam climbs into the sky. |
| 19 | Windmills | Old windmills grow on the ridge and their lattice sails start to turn. |
| 20 | Lighttree | Two bare trees at the sides of the screen grow branch by branch and then light up with coloured lamps. |
| 21 | Meteorite | Three meteorites crash into the ridge one after another. |
| 22 | Dustdevils | Dust devils: whirling funnels of sand wander along the ridge. |
| 23 | Lasers | A laser show: emitters along the ridge sweep fans of coloured beams across the sky. |
| 24 | Tesla | Tesla towers charge up and throw lightning between their spheres and down to the ground. |
| 25 | Balloons | Hot air balloons are inflated on the ridge, their burners roar and they lift off one by one. |
| 26 | Giant | A giant walking figure strides slowly along the middle ridge, its eye and chest glowing. |
| 27 | Clocktower | A clock tower rises and its lit face spins fast; every few seconds the bell sends out rings. |
| 28 | Drones | A swarm of drone lights lifts off the ridge and forms a ring, a star, a heart and a wave. |
| 29 | Bats | A cave mouth in a mound: a stream of bats pours out and fans over the sky. |
| 30 | Gate | A stone gate wakes: the arch fills with a swirling light and travellers step out of it. |
| 31 | Lighthouse | A striped lighthouse rises on the ridge; its lamp turns, sweeping two beams across the sky. |
| 32 | Cherry | A cherry tree grows and comes into blossom, then lets its petals fall in a slow drift. |
| 33 | Wolf | A wolf on a rock howls at a rising moon; rings of sound spread from its muzzle. |
| 34 | Pumpkins | A pumpkin patch: round pumpkins swell out of the ground and their carved faces light up. |
| 35 | Castle | A small castle with crenellated towers, lit windows, flickering gate torches and waving flags. |
| 36 | Spaceelevator | A space elevator: a thin cable climbs from a base station to the top of the sky, with lit climbers running along it. |
| 37 | Airstrip | A small airstrip: runway lights come on in a row and a little plane lands, taxis and lifts off again. |
| 38 | Hotsprings | Hot springs: pools of glowing water on the ridge breathe slow clouds of steam. |
| 39 | Market | A night market: stalls under striped awnings, strings of bulbs between poles, and a few shoppers. |
| 40 | Lotus | A pond of floating lotus lights: little flames drift across dark water and ripples spread around them. |
| 41 | Bonfire | A bonfire festival: a big fire in the middle, a ring of dancers circling it, sparks rising. |
| 42 | Waterfall | A waterfall spills down the near ridge, with mist at the bottom and a pale stream running away. |
| 43 | Scarecrows | Scarecrows stand in a field; crows land on them, flap off, and settle again. |
| 44 | Pagoda | A tiered pagoda rises on the ridge, floor by floor, its eaves hung with swaying lanterns. |
| 45 | Skaters | A frozen pond: figures glide in loops, leaving pale curved tracks on the ice. |
| 46 | Shepherd | A flock of sheep is walked along the ridge by a shepherd with a lantern and a small dog. |
| 47 | Bridge | An arched stone bridge over a stream; a lantern-carrying traveller crosses and the water glints beneath. |
| 48 | Totems | Carved totem poles stand in a row; their eyes open one after another and glow. |
| 49 | Snowmen | Snowmen build themselves ball by ball, then wave their twig arms as snow drifts down around them. |
| 50 | Sunflowers | A row of sunflowers grows up and every head slowly turns to follow the sun across the sky. |
| 51 | Crystals | Crystals push up out of the hillside, glowing in slow shifting colours, and sparkle at their tips. |
| 52 | Mushrooms | Giant glowing mushrooms bloom on the hill and puff drifting spores into the air. |
| 53 | Tents | Three tents pitch themselves around a camp; each lights up from inside and a plume of smoke rises between them. |
| 54 | Fountain | A tiered fountain on the hill throws jets of water in slow shifting colours that fall back into the basin. |
| 55 | Harvester | A harvester crawls along the ridge in the dark, its headlights lighting the crop and dust trailing behind. |
| 56 | Cairns | Small stone cairns stack themselves stone by stone; the top one of each lights up when it is done. |
| 57 | Watermill | A little watermill beside a stream: the wheel turns, its paddles drip, and the window is lit. |
| 58 | Marsh | A reedy pond: cattails sway, ripples spread from rising fish, and two frog eyes glint at the edge. |
| 59 | Stargazers | Three stargazers lie on the hill beside a telescope while shooting stars streak across the sky above them. |
| 60 | Carousel | A lit carousel turns slowly, its painted horses rising and falling and its rim bulbs chasing round. |
| 61 | Trebuchet | A trebuchet hurls glowing stones in high arcs that burst into sparks where they land. |
| 62 | Orchard | An orchard: apple trees fill with fruit and a few apples fall with a little glint. |
| 63 | Radiomast | A tall radio mast blinks its red lights and sends rings of signal rippling up into the sky. |
| 64 | Greenhouse | A glass greenhouse glows from within, its plants swaying and a little steam venting from the roof. |
| 65 | Swings | A swing set: two swings sway out of step, a child's silhouette on one of them. |
| 66 | Beehives | Beehives in a flowery meadow: glowing bees weave figure-eights around the boxes. |
| 67 | Cableway | A cableway: two pylons hold a long cable and lit gondolas glide up and down it past each other. |
| 68 | Ruins | Old stone ruins: pillars light up with runes one after another and a few fragments float above them. |
| 69 | Geodome | A geodesic dome whose panels light up in drifting patterns of colour. |
| 70 | Cabin | A log cabin: its windows light up one by one and smoke curls from the chimney. |
| 71 | Windchimes | Wind chimes hang from three poles; the tubes swing and a faint ring spreads when they strike. |
| 72 | Picnic | A picnic blanket with a basket and two friends; a lantern at the middle lights their faces. |
| 73 | Wishtree | A wishing tree: ribbons and glowing paper tags hang from its branches and flutter in a breeze. |
| 74 | Mine | A mine mouth in the hillside: loaded ore carts roll out of the dark, their lamps sweeping the rails. |
| 75 | Eggs | Large glowing eggs lie in a nest; they crack in turn and small bright wyrmlings climb out and flutter up. |
| 76 | Hammock | Two trees hold a hammock that sways gently, a sleeper in it and a lantern glowing on a branch. |
| 77 | Telegraph | A line of telegraph poles runs along the ridge; pulses of light race down the wires between them. |
| 78 | Hamlet | A chimney-lit village of tiny houses on a hillside: windows blink on at random, and a church bell swings. |
| 79 | Stepstones | A row of glowing stepping stones lights up across a dark pond, one after another, as a traveller hops along them. |
| 80 | Seesaw | A seesaw rocks on the hill with two small figures; a gentle ripple of dust puffs at each landing. |
| 81 | Laundry | A line of laundry strung between two poles: sheets and shirts billow in the wind and a lantern glows beneath. |
| 82 | Well | A gentle wooden water-wheel pump by a well: a bucket rises on a rope, tips, and a silver trickle runs off down the hill. |
| 83 | Kiln | A kiln on the hillside glows hot; potters carry glowing pots out one by one and set them in a row to cool. |
| 84 | Ropebridge | A rope bridge sags between two rises; lanterns hang along it and sway as a traveller crosses. |
| 85 | Belltower | A pottery-wheel-sized bell tower chimes: bells of different sizes swing in turn and each ring sends a pulse of light. |
| 86 | Maze | A hedge maze of dark walls; a tiny lantern wanders its paths and, at the end, the centre blooms with light. |
| 87 | Fisher | A fisherman sits on a rock beside a dark pool, casting a line; a fish rises, rings spread and the float bobs. |
| 88 | Lanterntree | A lone cactus-like crystal tree blooms with tiny lanterns, each one lighting up and floating gently away. |
| 89 | Forge | A blacksmith's forge: the anvil rings, a hammer rises and falls, and a fan of orange sparks leaps from each strike. |
| 90 | Seedtree | A great bonsai-like tree on a rock holds a nest of glowing fireflies-free "star seeds" that drift up one by one into the sky. |
| 91 | Stonecircle | A stone circle on the hilltop: each standing stone takes a turn glowing with a vertical beam, then all pulse together. |
| 92 | Sandcastle | A sandcastle by a tide pool: turrets rise grain by grain, a tiny flag waves, and a wave washes in and trims one tower. |
| 93 | Musicbox | A music box on a stump opens: a tiny dancer turns on its lid and notes float up from it in glowing wisps. |
| 94 | Lightstairs | A tall spiral staircase of light winds up from a hilltop dais into the sky, steps lighting one after another. |
| 95 | Armillary | A hilltop brass armillary sphere: three tilted concentric rings spin around a glowing sun-core while tiny planet beads orbit along the ecliptic. |
| 96 | Monolith | 2001 / Lovecraftian cyclopean monolith: an impossibly sharp, pitch-black slab rises silently from the ridge; subtle geometric fractures pulse with cold lunar cyan while nearby dust motes drift upward in defiance of gravity. |
| 97 | Abyssal reach | Lovecraftian abyssal horizon: vast, silent tendrils rise slowly from behind the ridge like the silhouette of something submerged in deep fog, with faint cold-phosphorescent eyes opening and closing near the crest. |
| 98 | Shrikes tree | "Hyperion" (Dan Simmons): the Tree of Thorns rises in dark chrome silhouette on the ridge, its metallic branches glinting with cold crimson sparks while faint time-tide motes drift around its canopy. |
| 99 | Pale lighthouse | "Annihilation" (Jeff VanderMeer): a weathered, pale coastal watchtower stands on the ridge; instead of a normal lantern, a strange spiral of living bioluminescent script winds slowly up its walls and breathes out into the night air. |
| 100 | Derelict galleon | Weird maritime horror (Hodgson / Mieville): the dark, tilted hulk of an ancient stranded galleon rests high on the ridge, its broken masts draped in tattered rigging while cold St. Elmo's fire flickers at the yardarms. |
| 101 | Threshold arch | Weird fiction threshold (Blackwood / Machen): an ancient, crooked stone archway stands alone on the ridge; inside its frame, a different, deeper starfield of pale violet-blue stars gleams where the hill should be. |
| 102 | Glass forest | "The Crystal World" (J.G. Ballard): a grove of petrified, vitrified trees crystallizes along the ridge, catching starlight in sharp prismatic facets of pale ice-cyan and amber-rose. |
| 103 | Tidal bell | A sunken tidal bell tower rises from the ridge mist, its bronze bell swinging in slow arcs and sending golden acoustic shock-rings outward. |
| 104 | Canal skiff | "The Martian Chronicles" (Ray Bradbury): a slender sand-skiff with a translucent brass-ribbed sail glides silently along the ridge crest, trailed by pale dust motes and a warm prow lantern. |
| 105 | Prism observatory | Star-crystal observatory: a stepped basalt dome on the ridge opens its brass shutter to project a soft indigo-cyan starlight beam upward, with motes drifting inside the beam. |
| 106 | Aurora turbine | Aurora windmill: a tall, slender ridge-top collector tower with three bioluminescent emerald-tipped blades that trace faint glowing arcs as they turn. |
| 107 | Solar mirror | Solar mirror array: three ridge-mounted heliostat dishes that track slowly together and bounce faint golden starlight beams to a central receiver spire. |
| 108 | Ether fountain | Ether fountain: a tiered stone basin on the ridge sending up twin arcs of softly glowing lavender-blue luminous droplets. |
| 109 | Signal pyre | Signal pyre: a tall stone brazier on the ridge crest flaring with warm amber flames and rising wind-blown embers. |
| 110 | Tide lantern | Tide-lantern pier: a dark wooden jetty jutting along the ridge hollow with three hanging sea-green glass lanterns swaying gently in the night breeze. |
| 111 | Frost obelisk | Frost obelisk: a slender tapered ice-stone spire on the ridge crest with pale glacial runes pulsing softly up its spine. |
| 112 | Wind harp | Wind harp: twin curved wooden posts on the ridge strung with vertical silver chords that shimmer in waves when the wind passes through them. |
| 113 | Lantern bridge | Lantern bridge: an arched stone footbridge spanning a dip on the ridge with warm amber lanterns perched along its parapet. |
| 114 | Sun dial | Sundial gnomon: a tall angled stone pointer on the ridge crest with a faint starlight glint travelling along its tip. |
| 115 | Glacier arch | Glacier arch: a jagged translucent ice arch on the ridge glowing softly with pale cyan internal light. |
| 116 | Beacon windmill | Beacon windmill: a silhouette ridge windmill whose slowly turning sails carry warm amber marker lamps at their tips. |
| 117 | Star basin | Star basin: a shallow stone reflecting pool on the ridge crest with twinkling pale-blue starlight ripples across its surface. |
| 118 | Signal semaphores | Signal semaphores: twin tall ridge masts with slowly rotating mechanical arms tipped with alternating ruby and cyan signal lamps. |
| 119 | Crystal geode | Crystal geode: a split dark basalt outcrop on the ridge revealing a softly glowing cluster of amethyst crystal shards inside. |
| 120 | Hanging gardens | Hanging gardens: tiered dark stone terraces on the ridge with trailing luminescent emerald-gold vines swaying in the night air. |
| 121 | Echo spire | Echo spire: a slender obsidian spire on the ridge emitting rising concentric pale-cyan acoustic rings. |
| 122 | Amber kiln | Amber kiln: a domed brick kiln on the ridge glowing warmly from its arched mouth with rising sparks. |
| 123 | Starlight mill | Starlight mill: a tall mill tower on the ridge with a glowing blue crystal wheel turning slowly. |
| 124 | Reed beacons | Reed beacons: a cluster of slender marsh reeds along the ridge hollow tipped with gently swaying golden-green wisps. |
| 125 | Stargate pylon | Star-gate pylon: a tall split-ring stone arch on the ridge with a faint shimmering violet-blue portal haze inside. |
| 126 | Tide chimes | Tide chimes: a row of five slender bronze chimes hanging from a ridge beam that swing gently and glint with pale aqua highlights. |
| 127 | Ember cairn | Ember cairn: a stacked stone cairn on the ridge with warm orange-gold ember light glowing between its upper stones. |
| 128 | Mist crane | Mist crane: a tall silhouette crane perched on the ridge crest, slowly dipping its beak toward a small pale-silver pool. |
| 129 | Moon dome | Moonlit observatory dome: a rounded silhouette dome on the ridge with a slit opening and a faint cyan-white telescope beam pointing skyward. |
| 130 | Lantern arch | Star-lantern archway: a tall timber torii-like gate on the ridge with a single bright crimson-gold paper lantern swinging from its crossbeam. |
| 131 | Bio grove | Bioluminescent grove: three slender dark willow silhouettes along the ridge with softly glowing aqua-green drooping leaf tips. |
| 132 | Beacon mast | Beacon buoy: a tall skeletal mast on the ridge crest with a rhythmic amber-white warning strobe flashing at its summit. |
| 133 | Tide clock | Tide clock: a slender stone gauge tower on the ridge with a glowing aqua level column rising and falling slowly inside its window. |
| 134 | Fire wheel | Fire wheel: a festival Catherine wheel mounted on a ridge post, spinning slowly with warm amber sparks around its rim. |
| 135 | Rune pillar | Rune pillar: a weathered standing monolith on the ridge with four emerald runes pulsing sequentially up its face. |
| 136 | Star antenna | Star antenna: a parabolic dish mounted on the ridge nodding slowly toward the zenith with a faint cyan receiver glint. |
| 137 | Lantern pergola | Lantern pergola: a low dark-wood ridge pergola hung with three swaying warm coral-gold paper lanterns. |
| 138 | Star well | Star-well: a circular stone well curb on the ridge with a faint rising column of pale silver-blue starlight motes. |
| 139 | Bell arch | Bell arch: a slender stone belfry arch on the ridge with a gently swinging bronze bell glinting in the moonlight. |
| 140 | Aurora reeds | Aurora reeds: a row of crystalline spire-reeds along the ridge that shimmer in sequence with pale green-violet aurora light. |
| 141 | Twin monoliths | Star-gate obelisk: twin angled stone monoliths on the ridge with a shimmering pale-gold energy arc sparking between their tips. |
| 142 | Paper boats | Paper boat stream: three tiny lit paper boats gliding slowly along the ridge hollow with warm candle-amber reflections. |
| 143 | Glow cave | Glow-worm cave: a dark stone archway tucked into the ridge with clusters of pale-blue bioluminescent dots twinkling inside. |
| 144 | Pendulum | Starlight pendulum: a tall gallows-frame on the ridge with a glowing silver-blue bob swinging in a slow hypnotic arc. |
| 145 | Falcon stoop | Peregrine falcon stoop: dives steeply from high sky onto the ridge and pulls up sharply with faint wind-shear streaks. |
| 146 | Owl glide | Silent barn owl gliding low over the ridge contour, dipping into hollows. |
| 147 | Roost flight | Roost flight: a flock of ravens lifts off from a ridge sentinel tree and arcs away into the night sky. |
| 148 | Heron stalk | Night heron: tall slender silhouette on the ridge that launches into slow, majestic wingbeats. |
| 149 | Swallow skim | Swallow skim: agile swallows darting in sweeping arcs just above the ridge. |
| 150 | Eagle soar | Eagle soar: broad-winged eagle circling lazily on thermal updrafts above the hill crest. |
| 151 | Crane dance | Crane dance: two tall cranes silhouetted on the ridge crest, bowing and leaping with moonlit wings. |
| 152 | Nightjar hawk | Nightjar hawk: buoyant erratic banked turns over the ridge dusk. |
| 153 | Raven spire | Raven spire: three ravens wheeling around a craggy stone pinnacle. |
| 154 | Kingfisher dive | Kingfisher dart: sleek bird with faint cyan-blue sheen hovering briefly above a hollow before darting across. |
| 155 | Vulture kettle | Vulture kettle: five broad-winged raptors spiraling steadily upward from the far ridge. |
| 156 | Loon skitter | Loon skitter: a pair of night birds skimming fast and low across the ridge saddle, leaving subtle pale wake ripples behind. |
| 157 | Starling wave | Starling wave: an undulating murmuration ribbon of 24 small birds sweeping over the hill line like living smoke. |
| 158 | Phoenix crest | Phoenix crest: an ember-tipped raptor sweeping low over the ridge, shedding a brief trail of cooling golden sparks. |
| 159 | Gull ridge | Gull ridge: coastal gulls riding the ridge updraft in a steady hover, banking slightly against the wind. |
| 160 | Signal tower | Signal tower: a tall wooden watchtower with a rotating amber searchlight. |
| 161 | Moon garden | Moon garden: pale silver blossoms opening along the ridge crest. |
| 162 | Windmill row | Windmill row: three slender modern turbines turning together on the slope. |
| 163 | Shrine torii | Shrine torii: a vermilion-tinted gate with two warm stone lanterns. |
| 164 | Starry tent | Starry tent: a glowing amber canvas tent beside a crackling campfire. |
| 165 | Ice spire | Ice spire: a faceted frost pillar catching faint cyan starlight. |
| 166 | Lantern procession | Lantern procession: five small walkers carrying warm lanterns across the hill. |
| 167 | Observatory dome | Observatory dome: a silver dome opening its slit toward the zenith. |
| 168 | Weather vane | Weather vane: a tall iron mast with spinning anemometer cups and arrow. |
| 169 | Geyser vent | Geyser vent: steam building and erupting in a tall pale plume. |
| 170 | Bonsai pine | Bonsai pine: a windswept cliff pine silhouetted against a soft lantern. |
| 171 | Brazier tripod | Brazier tripod: an iron tripod bowl burning with steady orange flame. |
| 172 | Flagpole | Flagpole: a tall mast with a pennant snapping briskly in the ridge wind. |
| 173 | Glowworm arch | Glowworm arch: a natural stone arch draped in faint blue-green glowworms. |
| 174 | Haystacks | Haystacks: three rounded harvest stacks under drifting firefly-like chaff. |
| 175 | Standing stones | Standing stones: a pair of weathered megaliths with a carved glowing rune. |
| 176 | Kite festival | Kite festival: three colorful diamond kites tugging on lines from the hill. |
| 177 | Firepot row | Firepot row: five clay firepots lining the ridge path with warm embers. |
| 178 | Clockwork bird | Clockwork bird: a brass mechanical bird flapping steadily on a tall perch. |
| 179 | Mirage pool | Mirage pool: a still reflective basin mirroring two faint star points. |
| 180 | Signal mirror | Signal mirror: flashes of reflected moonlight blinking in slow Morse pulses. |
| 181 | Cairn lantern | Cairn lantern: a stacked stone cairn crowned with a blue-white trail lamp. |
| 182 | Reed boat | Reed boat: a curved crescent skiff resting on the dark ridge swell. |
| 183 | Wind chimes row | Wind chimes row: three wooden frames with swaying silver tubes. |
| 184 | Sundial plinth | Sundial plinth: a stone column casting a rotating shadow needle. |
| 185 | Star map table | Star map table: an illuminated circular chart glowing softly on a pedestal. |
| 186 | Lantern gate | Lantern gate: a wooden archway hung with a swaying paper lantern. |
| 187 | Dew web | Dew web: a silver orb-weaver web glistening between two tall grass stalks. |
| 188 | Ember tree | Ember tree: a leafless dark tree whose tips glow like cooling coals. |
| 189 | Ice lantern | Ice lantern: a carved hollow ice block lit from within by a warm candle. |
| 190 | Bell buoy | Bell buoy: a grounded coastal bell frame rocking gently as if on waves. |
| 191 | Frost ferns | Frost ferns: delicate silver-blue fern fronds unfurling along the ridge. |
| 192 | Paper lanterns | Paper lanterns: a low string of warm glowing festival lanterns between posts. |
| 193 | Crystal cluster | Crystal cluster: five translucent amethyst crystals catching moonlight. |
| 194 | Smoke signals | Smoke signals: rhythmic puffs of pale smoke rising from a ridge fire. |
| 195 | Shepherd hut | Shepherd hut: a small wheeled wooden hut with one warm window. |
| 196 | Moonstone ring | Moonstone ring: seven low pale stones arranged in an arc on the hill. |
| 197 | Weather balloon | Weather balloon: a silver sounding balloon tethered and bobbing above. |
| 198 | Water wheel | Water wheel: a wooden mill wheel turning beside a dark sluice trough. |
| 199 | Starry campfire | Starry campfire: a bright hearth with drifting golden sparks rising high. |
| 200 | Beacon arch | Beacon arch: a stone gateway crowned with a steady blue-green beacon. |
| 201 | Night heron | Night heron: a tall wading silhouette pacing slowly along the ridge. |
| 202 | Firefly bush | Firefly bush: a dark shrub pulsing with a dozen tiny chartreuse lights. |
| 203 | Tethered kite | Tethered kite: a single glowing diamond-kite bobbing high above a small stake. |
| 204 | Stone well | Stone well: a mossy circular well with a small pitched shingle roof. |
| 205 | Aurora spire | Aurora spire: a slim crystal obelisk pulsing with pale emerald light. |
| 206 | Lantern boat | Lantern boat: a small glowing paper boat perched on a ridge puddle. |
| 207 | Camp lantern | Camp lantern: a single brass hurricane lamp hanging from a crooked staff. |
| 208 | Wind sock | Wind sock: an illuminated striped cone streaming from a ridge pole. |
| 209 | Moon gate | Moon gate: a circular stone portal framing a soft glow of mist. |
| 210 | Starry trellis | Starry trellis: a garden arch covered in tiny twinkling white blossoms. |
| 211 | Radio beacon | Radio beacon: a tall radio tower with a rhythmic crimson warning strobe. |
| 212 | Owl perch | Owl perch: a perched barn owl rotating its head slowly on a crooked post. |
| 213 | Snowdrift tree | Snowdrift tree: a frost-laden evergreen shimmering in the night breeze. |
| 214 | Glow mushrooms | Glow mushrooms: a cluster of bioluminescent toadstools pulsing softly. |
| 215 | Lantern bridge two | Lantern bridge: a low arched footbridge with two warm corner lamps. |
| 216 | Starry obelisk | Starry obelisk: a tall dark monolith etched with rising golden light. |
| 217 | Crane roost | Crane roost: two slender cranes standing motionless on one leg. |
| 218 | Wind harp two | Wind harp: a tall stringed frame humming with shimmering silver waves. |
| 219 | Beacon dome | Beacon dome: a geodesic glass dome glowing warmly from inside. |
| 220 | Fire wheel two | Fire wheel: a spinning spark-wheel mounted on a wooden ridge post. |
| 221 | Dew flowers | Dew flowers: tall pale blossoms swaying gently in the night breeze. |
| 222 | Star lantern | Star lantern: a hanging brass-framed lantern swaying from a crooked ridge post. |
| 223 | Frost chimes | Frost chimes: icy crystal rods suspended from a horizontal ridge bar. |
| 224 | Ember braziers | Ember braziers: three low iron bowls glowing with pulsing orange coals. |
| 225 | Stone arch | Stone arch: a weathered megalithic arch framing a small flickering hearth. |
| 226 | Lantern post row | Lantern post row: four slender ridge posts lighting up in sequence. |
| 227 | Reed lanterns | Reed lanterns: swaying tall reeds tipped with soft amber-green bulbs. |
| 228 | Star sundial | Star sundial: a stone dial whose gnomon projects a rotating beam of starlight. |
| 229 | Windmill beacon | Windmill beacon: a small ridge windmill with a warm lantern at the hub. |
| 230 | Ice crystals | Ice crystals: three translucent blue-white spires catching starlight on the ridge. |
| 231 | Lantern arch two | Lantern arch two: a wooden moon-arch hung with five warm glowing paper globes. |
| 232 | Fire totem | Fire totem: a carved wooden pillar crowned with a flickering amber flame. |
| 233 | Star flowerbed | Star flowerbed: five glowing silver-blue blossoms opening along the ridge. |
| 234 | Clockwork owl | Clockwork owl: a brass owl perched on a post with blinking amber eyes. |
| 235 | Ether windmill | Ether windmill: a slender tower with six glowing cyan-white sails turning slowly. |
| 236 | Crystal obelisk | Crystal obelisk: a tall amethyst spire pulsing gently against the night sky. |
| 237 | Sky mirror | Sky mirror: a tilted silver dish on the ridge reflecting a faint beam upward. |
| 238 | Bell post | Bell post: a small bronze bell swinging gently beneath a wooden crossbeam. |
| 239 | Fire pit | Fire pit: a stone-ringed fire pit sending up faint drifting embers. |
| 240 | Moon pond | Moon pond: a shallow ridge pool reflecting a shimmering silver crescent. |
| 241 | Lantern fence | Lantern fence: a low wooden ridge fence hung with three warm paper lanterns. |
| 242 | Star telescope | Star telescope: a brass tripod telescope scanning the night sky. |
| 243 | Glowing moss | Glowing moss: patches of bioluminescent teal moss pulsing along the ridge. |
| 244 | Frost arch | Frost arch: a crystalline ice arch sparkling softly on the ridge. |
| 245 | Torch circle | Torch circle: four wooden torches arranged in a shallow arc on the ridge. |
| 246 | Reed wind | Reed wind: a cluster of tall silver-tipped reeds bending together in gusts. |
| 247 | Beacon cairn | Beacon cairn: a stacked stone cairn topped with a pulsing blue-white crystal. |
| 248 | Star pavilion | Star pavilion: a small pointed-roof ridge pavilion lit by a warm central lamp. |
| 249 | Star arch | Star arch: two slender stone pillars topped with a glowing silver-gold arc. |
| 250 | Star pergola | Star pergola: hillside pergola draped with glowing cyan-gold starlight vines. |
| 251 | Moonlit gazebo | Moonlit gazebo: a domed hillside shelter with a warm hanging lantern. |
| 252 | Lantern belfry | Lantern belfry: a slender timber frame holding a swaying amber bell-lantern. |
| 253 | Aurora cairn | Aurora cairn: stacked hillside stones topped with a pulsing emerald-cyan orb. |
| 254 | Signal lantern post | Signal lantern post: a tall iron post with twin blinking harbor-style lamps. |
| 255 | Starry obelisk pair | Starry obelisk pair: two matching dark monoliths linked by a faint starlight arc. |
| 256 | Glowing reed bed | Glowing reed bed: swaying hillside reeds tipped with pale lime-gold buds. |
| 257 | Ember shrine | Ember shrine: a small stepped stone altar holding a warm flickering flame. |
| 258 | Wind chime arch | Wind chime arch: a curved hillside frame hung with swaying silver chimes. |
| 259 | Lunar sundial | Lunar sundial: a stone pedestal with a glowing silver gnomon sweeping slowly. |
| 260 | Beacon tripod | Beacon tripod: three iron legs supporting a pulsing warm-amber lantern. |
| 261 | Tidepool glow | Tidepool glow: a shallow hillside basin with bioluminescent cyan ripples. |
| 262 | Starry pavilion two | Starry pavilion two: a peaked wooden roof over two glowing porch lanterns. |
| 263 | Crystal lantern | Crystal lantern: a faceted blue-violet crystal perched on a stone plinth. |
| 264 | Lantern boat two | Lantern boat two: a small crescent hull gliding along a misty hill crest. |
| 265 | Beacon windmill two | Beacon windmill two: a hillside windmill with a glowing cyan hub and spinning sails. |
| 266 | Dew lantern row | Dew lantern row: four low curved stems holding glowing pale-aqua dew drops. |
| 267 | Firefly gate | Firefly gate: two wooden posts with drifting yellow-green fireflies between them. |
| 268 | Observatory spire | Observatory spire: a slender dome-topped tower with a scanning starlight beam. |
| 269 | Ember brazier row | Ember brazier row: three iron tripods holding flickering orange coals. |
| 270 | Frost lantern | Frost lantern: a pale-blue crystalline lamp hanging from a curved iron crook. |
| 271 | Reed pergola | Reed pergola: a woven arch of slender reeds with glowing emerald firefly buds. |
| 272 | Lantern cairn row | Lantern cairn row: three low stone mounds each crowned with a warm paper lamp. |
| 273 | Skywatch mast | Skywatch mast: a tall hillside mast with a rotating anemometer and beacon tip. |
| 274 | Moonstone arch | Moonstone arch: a pale stone ring-gate glowing with cool silver-blue light. |
| 275 | Tidebell post | Tidebell post: a coastal timber post with a swaying brass bell. |
| 276 | Starry windmill three | Starry windmill three: a slender mill with glowing gold-tipped blades. |
| 277 | Glowing fern | Glowing fern: unfurling emerald fronds tipped with tiny cyan spores. |
| 278 | Beacon well | Beacon well: a low stone well emitting a gentle upward column of cyan motes. |
| 279 | Starlight trellis | Starlight trellis: a crossed wooden lattice dotted with pale-gold blossoms. |
| 280 | Bell lantern | Bell lantern: a small arched hillside frame holding a glowing brass bell-lamp. |
| 281 | Ember lantern row | Ember lantern row: four low wooden stakes topped with warm coral-gold lamps. |
| 282 | Windwheel tower | Windwheel tower: a slim lattice mast with a spinning golden pinwheel. |
| 283 | Starlight pond | Starlight pond: a quiet hillside pool reflecting three twinkling star points. |
| 284 | Lantern arbor | Lantern arbor: a curved wooden arch draped with three small glowing lanterns. |
| 285 | Frost crystal arch | Frost crystal arch: twin angled ice spires leaning toward a glowing center. |
| 286 | Moonlit cairn | Moonlit cairn: a balanced stone stack topped with a soft silver-blue crescent. |
| 287 | Signal brazier | Signal brazier: a tall iron bowl on a hillside post burning with bright gold sparks. |
| 288 | Lantern well | Lantern well: a small stone well with a crossbeam and a warm hanging lamp. |
| 289 | Beacon gate | Beacon gate: two stone pillars with a glowing cyan lintel stone. |
| 290 | Firefly reed row | Firefly reed row: five tall reeds with bobbing lime-yellow fireflies. |
| 291 | Starry mast | Starry mast: a tall hillside pole with three glowing crossarm beacons. |
| 292 | Dew arbor | Dew arbor: a leafy hillside arch dripping with shimmering aqua dew beads. |
| 293 | Lantern bridge three | Lantern bridge three: a low arched footbridge with warm glowing handrail posts. |
| 294 | Ember chime | Ember chime: a slender hillside rod suspending three glowing coral-gold chimes. |
| 295 | Frost beacon | Frost beacon: a crystalline hillside spire pulsing with icy blue light. |
| 296 | Reed lantern arch | Reed lantern arch: a slender reed arch with a single warm hanging paper lamp. |
| 297 | Moonlit gazebo two | Moonlit gazebo two: a slender domed pavilion with a cool cyan-silver center lamp. |
| 298 | Starlight well two | Starlight well two: a low stone basin with rising pale-gold motes. |
| 299 | Celestial archway | Celestial archway: twin stone pillars supporting a glowing gold-and-cyan star arc. |
| 300 | Stair walker | A charcoal figure in one of 20 hats walks down a stairway; see [section 7](#7-hill-events-and-the-stair-walker). |
| 301 | Moonlit orchard | A little moonlit orchard comes alive with fireflies and fruiting branches. |
| 302 | Tidepool | A tucked-away tidepool catches starlight in layered blue pools and tiny waves. |
| 303 | Star observatory | A tiny observatory opens its copper dome and sweeps a telescope across the stars. |
| 304 | Snow fox | A fox trots along the ridge below an arch of pale, dancing northern lights. |
| 305 | Lantern flotilla | Four lantern boats drift across a hillside pond, their reflections trembling below. |
| 306 | Moonfall | A stepped waterfall tumbles into a flower-ringed pool, lit by cool moonlight. |
| 307 | Firefly theater | A circular stone theater hosts a slow dance of warm fireflies. |
| 308 | Moth lantern | A pair of giant moths circle a flower lantern suspended from a bent branch. |
| 309 | Marsh heron | A silver heron fishes at the edge of a reed-fringed, moonlit marsh. |
| 310 | Tea pavilion | A tiny tea pavilion glows beside its winding path, with steam curling from a pot. |
| 311 | Mezmor | Mezmor the Magician performs on the ridge: a small velvet-draped stage, the top-hatted conjurer bowing, and a slow spiral of golden stars rising from his wand while a dove of light circles the act. |
| 312 | Glassblower | A glassblower's hut on the ridge: the furnace mouth breathes orange, a gather of molten glass glows on the pipe, and the blowpipe turns slowly as the piece swells and cools from amber to sea-green. |
| 313 | Apiary | A night apiary: three straw skeps on a low bench, each entrance lamp-warm, with slow arcs of tiny bees tracing figure-eights between the hives and a drift of pollen-gold motes above. |
| 314 | Star picnic | A quiet observatory picnic: a small blanket on the ridge, a telescope on a tripod aimed at the zenith, a shuttered lantern, and a chart weighted with a stone while a faint star-glint travels the telescope tube. |
| 315 | Bakery | A night bakery: a low stone oven breathing warm light, a baker sliding a peel of loaves in and out, and a row of finished bread cooling on a rack. |
| 316 | Lantern carousel | A ridge-top carousel of lanterns: a small canopy on a centre pole turning slowly, four paper lantern-horses rising and falling on brass rods. |
| 317 | Orchard watch | A hedgehog orchard watch: a tiny lantern on a crook among three round fruit trees, windfalls dropping now and then with a soft bounce. |
| 318 | Lantern regatta | A paper-lantern regatta on a ridge pool: five tiny candle-boats drifting in a slow circle, their flames doubled in the dark water below. |
| 319 | Sleeping giant | A sleeping stone giant: a mossy boulder figure curled on the ridge, its chest rising and falling slowly, one rune on its shoulder glowing faintly brighter with each breath. |
| 320 | Planted house | We could plant a house, we could build a tree: a gardener sets a tiny house seed in the soil, and a cottage grows up a leafy trunk — walls budding from branches, a roof of overlapping leaves, windows glowing like ripe fruit. |
<!-- HILL:END -->

---

## 8. Rare sky events

[Back to contents](#contents)

*Related:* [section 4](#4-effect-catalogue-and-scheduling) · [section 11](#11-season-and-weather)

Kinds 0–22 each draw one of three classic rare-sky visuals. Kinds 23–310 are individual events, listed in the table below.

### 8a. Rare sky kinds (generated)

<!-- SKY:START -->
Kinds 0-22: three classic rare-sky visuals, shared by 23 kinds. Kinds 23-325: the 303 events in `sky_event_kinds[]` (`src/sky_events_02.c`). Total: 326 kinds.

| Kind | Name | What it shows |
| ---: | --- | --- |
| 0-22 | Classic | Three classic visuals, shared between the kinds |
| 23 | Ground glow | A pulsing light rises from a ridge, with a soft glow over the horizon. |
| 24 | Folding shape | A shape unfolds and folds along its creases, drawn as filled triangles and lines. |
| 25 | Bicycle | A bicycle with spinning wheels rides along the ridge, crank and seat in place. |
| 26 | Creature school | A group of five creatures swims in a wave pattern above a fish band. |
| 27 | Rotating cubes | Four rotating wireframe cubes drift across the sky. |
| 28 | Falling cards | Three cards tilt and flip while a coin turns above them. |
| 29 | Lightning bolt | A dark red wash fills the sky while a jagged lightning bolt forks down to the ridge. |
| 30 | Steaming cups | Three cups with steam rising from them sit in a row. |
| 31 | Sprigs | Five sprigs of leaves sway in the wind, each with its own stem and leaves. |
| 32 | Lights | Eighteen lights glow in a row, each pulsing softly in its own colour. |
| 33 | Burner smoke | A burner at the base throws up curling smoke columns. |
| 34 | Smoke wisps | Seven wisps of smoke rise and drift sideways. |
| 35 | Temple rays | A stepped temple stands on the horizon, with light rays fanning out from above it. |
| 36 | Eye and tendrils | A large eye with tendrils reaching out from it, over a dim violet wash. |
| 37 | Mirror | A mirror stands in the landscape, with a rippling reflection below it. |
| 38 | Water glints | A wavy water line crosses the sky, with glints moving across the surface. |
| 39 | Orbiting satellite | A satellite circles a centre on an elliptical orbit. |
| 40 | Plane | A small plane with a nose and tail flies across, bobbing gently. |
| 41 | Planet with panels | A planet with a satellite and solar panels, orbiting in place. |
| 42 | Blimp | A segmented blimp drifts across the sky, bobbing as it goes. |
| 43 | Event 43 | Three hot air balloons drift by, bobbing, their burners flaring now and then. |
| 44 | Event 44 | A V of geese flaps past. |
| 45 | Event 45 | A small meteor shower: streaks cross the sky one after another. |
| 46 | Event 46 | Three lights in a triangle hang in the sky, turn slowly and dart sideways. |
| 47 | Event 47 | A small plane writes a loop in the sky with a white trail. |
| 48 | Event 48 | A huge whale made of faint dusk colours glides through the sky, its belly dotted with lights. |
| 49 | Event 49 | A distant storm cell: a dark anvil cloud with rain below and sudden lightning bolts. |
| 50 | Event 50 | A total solar eclipse: a dark moon slides over the sun, a corona blooms at totality and a bright glint flares on the edge as it ends. |
| 51 | Event 51 | A long jade dragon undulates across the sky, with a mane of fins and whiskers streaming behind its snout. |
| 52 | Event 52 | A small drift of jellyfish pulses through the sky, their tentacles trailing. |
| 53 | Event 53 | A train of satellites crosses the sky in a line, glints running along it. |
| 54 | Event 54 | A star explodes: it flares with spikes, then a coloured shock shell expands and thins out. |
| 55 | Event 55 | Dandelion seeds drift past on their little parachutes. |
| 56 | Event 56 | A double rainbow sweeps in across the sky and fades. |
| 57 | Event 57 | A sun halo: a pale ring with two bright sundogs on either side and a faint light pillar. |
| 58 | Event 58 | A small plane flies over and skydivers drop out, free-fall and open their canopies. |
| 59 | Event 59 | A flying carpet glides by with a turbaned rider and a trail of golden sparkles. |
| 60 | Event 60 | A glowing double helix of DNA turns as it flies across the sky. |
| 61 | Event 61 | A single huge snowflake spins slowly as it sails down across the sky. |
| 62 | Event 62 | A pulsar: a small star whose twin beams sweep round like a lighthouse, with pulse rings. |
| 63 | Event 63 | A swirling portal opens in the sky, throws sparks and shoots out a bright streak before it closes. |
| 64 | Event 64 | A ghostly sailing ship, half transparent, crosses the sky with its mist wake and a green lantern. |
| 65 | Event 65 | Paper airplanes glide across the sky in a loose group, banking as they go. |
| 66 | Event 66 | Soap bubbles drift by: thin iridescent rings, each with a bright glint. |
| 67 | Event 67 | A big banded ringed planet slides slowly across the sky. |
| 68 | Event 68 | A constellation draws itself: stars light up and thin lines join them one by one. |
| 69 | Event 69 | A flock of folded paper cranes flaps slowly across the sky. |
| 70 | Event 70 | A string of glowing sky lanterns rises and drifts, each pulsing softly. |
| 71 | Event 71 | A big owl glides silently across the moonless sky, wings spread wide. |
| 72 | Event 72 | A gust lifts a swirl of leaves that spiral across the sky and settle. |
| 73 | Event 73 | A murmuration: a dense cloud of small birds twists and swells as it moves. |
| 74 | Event 74 | A single bright aurora curtain unfurls, hangs rippling and folds away. |
| 75 | Event 75 | A great comet with a bright head and a two-part tail: a straight blue ion tail and a curved golden dust tail. |
| 76 | Event 76 | A small flock of pterosaurs with long head crests glides past on wide, slow wing beats. |
| 77 | Event 77 | A swarm of luminous butterflies flutters across the sky in a loose, wandering cloud. |
| 78 | Event 78 | A zeppelin cruises by sweeping a searchlight beam below it, its fins and gondola lit. |
| 79 | Event 79 | Five small saucers hold a V formation, wheel together and wink their rim lights. |
| 80 | Event 80 | A ball of plasma drifts across the sky throwing crackling arcs of violet light. |
| 81 | Event 81 | Red sprites: faint crimson jellyfish-shaped flashes blink high above a distant storm. |
| 82 | Event 82 | A modular space station crosses the sky: truss, habitat tubes, big solar wings catching the light. |
| 83 | Event 83 | A binary star: two suns, one gold and one blue, orbit each other and pass in front of one another. |
| 84 | Event 84 | A hawk circles on still wings, then folds them and stoops in a steep dive. |
| 85 | Event 85 | A bunch of escaped party balloons floats up and away on their trailing strings. |
| 86 | Event 86 | A golden haze of pollen drifts through the sky, each grain glinting as it turns. |
| 87 | Event 87 | A serpent of pale mist winds across the sky, thickening in the middle, with two faint glowing eyes. |
| 88 | Event 88 | Two small sky-galleons with billowing sails sail past, lanterns glowing at their sterns. |
| 89 | Event 89 | A pale jellyfish drifts through the air, its bell pulsing and its tentacles trailing behind. |
| 90 | Event 90 | Two manta rays glide past, wingtips rippling, one a little behind and below the other. |
| 91 | Event 91 | Perfect smoke rings roll across the sky, each one spreading and thinning as it goes. |
| 92 | Event 92 | Three hang gliders in coloured wings drift down in a loose line, banking on the air. |
| 93 | Event 93 | A flurry of maple seeds spins down through the sky, each a single whirling wing. |
| 94 | Event 94 | Three koi swim through the air in lazy S-curves, their tails fanning behind them. |
| 95 | Event 95 | A flock of bright pinwheels spins across the sky on the wind. |
| 96 | Event 96 | Two jets cross the sky on opposite diagonals, each drawing a long white contrail that slowly spreads and fades. |
| 97 | Event 97 | A long ribbon of changing colour twists through the sky as if held by an invisible dancer. |
| 98 | Event 98 | A giant moth with eye-spotted wings beats slowly across the sky, glowing softly. |
| 99 | Event 99 | A phoenix of living flame crosses the sky, wings beating, shedding sparks that drift down behind it. |
| 100 | Event 100 | A drift of diamond dust: tiny ice crystals that flash into four-point glints one after another. |
| 101 | Event 101 | A solar sailer glides by: a big bright square sail on a thin mast catching sunlight in bands, a tiny hull below. |
| 102 | Event 102 | A small gas giant with three moons that circle it while the whole system drifts across the sky. |
| 103 | Event 103 | Four dragonflies zip and hover across the sky, their wings shimmering. |
| 104 | Event 104 | A swirl of pink petals is lifted up and whirls across the sky, turning as it goes. |
| 105 | Event 105 | A great ring of twelve glowing signs turns slowly across the sky inside a thinner counter-turning ring. |
| 106 | Event 106 | A small spiral galaxy turns as it drifts, its arms made of thousands of faint stars around a warm core. |
| 107 | Event 107 | A hummingbird darts through the sky, hovering and shooting forward in bursts, its wings a blur. |
| 108 | Event 108 | A bunch of coloured umbrellas floats down through the sky, each rocking on the air. |
| 109 | Event 109 | Two swans fly low in perfect step, necks stretched, wings beating in unison. |
| 110 | Event 110 | A school of silver flying fish leaps in long arcs across the sky, one after another. |
| 111 | Event 111 | A small floating island with a tree, a lamp-lit hut and a thin waterfall that falls away into the dark. |
| 112 | Event 112 | A lens-shaped cloud hovers, layered like a stack of plates, its rim glowing in slow pastel pulses. |
| 113 | Event 113 | Three dolphins leap through the sky in graceful arcs, one after another. |
| 114 | Event 114 | A pinwheel firework spins in the sky, throwing curved arms of gold sparks. |
| 115 | Event 115 | A thunderbird glides overhead, its wide wings edged with crackling blue lightning. |
| 116 | Event 116 | A slim crescent moon sails across the sky with a tiny boat hung from its tip, fishing for a star. |
| 117 | Event 117 | A big crystal sphere rolls through the sky with a slow storm of gold and violet turning inside it. |
| 118 | Event 118 | A wavy musical staff unrolls across the sky and glowing notes rise and fall along it. |
| 119 | Event 119 | A big diamond kite flies on a long string, its tail of paper bows whipping in the wind. |
| 120 | Event 120 | Two comets circle one another as they travel, their tails braiding into a bright double spiral. |
| 121 | Event 121 | A curtain of glowing glass beads falls in long strands, swaying as if hung on invisible threads. |
| 122 | Event 122 | A great sea turtle paddles slowly through the sky, its shell patterned with softly glowing hexagons. |
| 123 | Event 123 | A line of prayer flags streams across the sky on an unseen cord, each flag rippling in turn. |
| 124 | Event 124 | A small spinning top of light floats across the sky, shedding a spiral of sparks from its tip. |
| 125 | Event 125 | A feather drifts down through the sky, tumbling gently, leaving a faint shimmering trail. |
| 126 | Event 126 | A school of glowing lantern-fish drifts through the sky, each with a bright bulb dangling in front of its mouth. |
| 127 | Event 127 | A ring of paper cutout stars spins slowly like a mobile, each star turning on its own thread. |
| 128 | Event 128 | A rolling wave of cloud curls over like surf, spray flying off its crest in fine droplets. |
| 129 | Event 129 | A great white heron glides across the sky with slow wingbeats, long legs trailing, a ripple of light under each stroke. |
| 130 | Event 130 | A flight of paper boats with glowing candle-flames sails through the sky on a slow river of mist. |
| 131 | Event 131 | A glowing hourglass of drifting sand turns slowly end over end, a thin bright thread falling through its waist. |
| 132 | Event 132 | A drift of glowing spores rises like champagne bubbles and bursts at the top into tiny rings of pale light. |
| 133 | Event 133 | A lone figure on a glowing disc surfs the air on a long ribbon of light, carving slow S-curves. |
| 134 | Event 134 | A bright aurora-coloured ribbon of birds wheels across the sky in a slow figure-eight, trailing glimmers. |
| 135 | Event 135 | A small orrery drifts by: a bright sun with three planets circling it on faint rings, one with its own moon. |
| 136 | Event 136 | A lace of frost spreads across the sky like a window pane: branching ice ferns grow outward and glitter. |
| 137 | Event 137 | A string of glowing fairy lights unspools across the sky, each bulb twinkling in a travelling wave. |
| 138 | Event 138 | A lone hot-air lantern balloon rises through a swarm of tiny sparks that spiral up around it like a chimney draught. |
| 139 | Event 139 | "The Colour Out of Space" (Lovecraft): an unearthly, nameless miasma of sickly violet and phosphorescent chartreuse drifts across the sky, trailing slow, gravity-defying tendrils and motes that pulse out of phase with nature. |
| 140 | Event 140 | "Black Stars" (Chambers' Carcosa / Ligotti): a triad of pitch-black suns ringed by pale, feverish coronas and twin eclipsed crescents; faint geometric filaments link them like a forbidden constellation. |
| 141 | Event 141 | "Solaris" (Lem): a strange, living ocean-mimoid of symmetry-breaking concentric shells and iridescent ribs floats across the sky, folding and unfolding impossible crystalline symmetries as it passes. |
| 142 | Event 142 | "Annihilation" / Area X (Jeff VanderMeer): a shimmering, refractive curtain-lens of bioluminescent gold and sea-teal spores arcs silently across the sky, bending starlight into slow concentric ripples. |
| 143 | Event 143 | "Blindsight" (Peter Watts): Rorschach — a jagged, asymmetric fractal-torus of matte-black ribs shrouded in a cold, stuttering magenta-indigo EM corona; faint magnetic-field arcs flick between its spines as it drifts. |
| 144 | Event 144 | "The Three-Body Problem" (Cixin Liu): a chaotic, unfolding sophon — a giant etched geometric eye-sphere in the upper sky, accompanied by three wandering suns drifting out of alignment. |
| 145 | Event 145 | "Story of Your Life" (Ted Chiang): a circular Heptapod logogram of dark ink-smoke tendrils and varying-weight arcs coalesces in the sky, its misty calligraphy breathing slowly before dissolving. |
| 146 | Event 146 | "Rendezvous with Rama" (Arthur C. Clarke): a colossal, slowly rotating cylindrical habitat with banded hull ribs, a lit aft radiator ring, and faint navigation strobes drifting silently across the upper sky. |
| 147 | Event 147 | Dyson swarm (Stapledon / Dyson): a pale, ember-amber star partially occluded by concentric orbital collector rings and flickering power-relay glints drifting in formation around its corona. |
| 148 | Event 148 | Pulsar lighthouse: a rapidly spinning magnetized neutron star sweeping twin relativistic cyan-violet beams across an elliptical accretion halo. |
| 149 | Event 149 | Quantum prism: a rotating crystal octahedron refracts a single silver starlight ray into a fanning rainbow spectrum across the upper sky. |
| 150 | Event 150 | Orbital docking ring: a rotating spoked wheel station with running lights and a tiny shuttle approaching along its central axis. |
| 151 | Event 151 | Ion storm arc: twin charged plasma nodes crackle across the upper sky with flickering electric-violet filaments between them. |
| 152 | Event 152 | Solar corona flare: a distant eclipsed sunlet in the upper sky erupting with three slowly curling golden-amber prominence loops. |
| 153 | Event 153 | Nebula butterfly: a bipolar cosmic cloud with twin glowing magenta-cyan wing lobes and a bright central white-dwarf core. |
| 154 | Event 154 | Comet shower: a tight cluster of three icy cyan-white cometoids streaking diagonally in formation with faint parallel dust tails. |
| 155 | Event 155 | Starlight prism: a floating crystalline octahedron in the upper sky slowly tumbling and refracting a faint rainbow spectrum downward. |
| 156 | Event 156 | Celestial compass: a rotating golden astrolabe ring in the upper sky with four cardinal pointers and a bright pole-star center. |
| 157 | Event 157 | Sky jellyfish bloom: three translucent bioluminescent medusae pulsing gently across the upper sky with trailing tentacles. |
| 158 | Event 158 | Twin eclipse: a dark moonlet crossing a pale amber star, leaving a bright diamond-ring flare along one limb. |
| 159 | Event 159 | Starlight loom: a geometric web of fine silver-blue threads woven between four drifting star nodes. |
| 160 | Event 160 | Magnetosphere ribbon: twin undulating violet-cyan magnetic field arcs curving across the upper sky. |
| 161 | Event 161 | Orbital ringlet: a tilted halo of shimmering ice-dust moonlets rotating smoothly around a faint central gravity well. |
| 162 | Event 162 | Void manta: a wide translucent indigo-cyan sky-ray gliding silently with softly undulating wingtips. |
| 163 | Event 163 | Harmonic chimes: five vertical glowing golden tuning bars suspended in the upper sky, pulsing in a traveling wave. |
| 164 | Event 164 | Supernova remnant: an expanding filamentary shell of rose-amber and teal gas around a bright pulsar core. |
| 165 | Event 165 | Solar kite: a diamond-shaped golden-amber solar sailer riding a faint turquoise ion wake. |
| 166 | Event 166 | Pulsar cross: a spinning neutron star with twin opposing cyan-white relativistic jets and a faint equatorial ring. |
| 167 | Event 167 | Cloud whale: a gentle dark-blue leviathan silhouette gliding through the upper sky with glowing bioluminescent flank markings. |
| 168 | Event 168 | Meteoric rosary: a curved string of five glowing amber-white embers drifting in formation. |
| 169 | Event 169 | Binary pulsar: two tight cyan-white neutron stars waltzing around a shared center with sweeping faint beam cones. |
| 170 | Event 170 | Sky lantern fleet: five warm paper-gold lanterns drifting upward in a gentle diagonal cluster. |
| 171 | Event 171 | Chrono-ring: three concentric pale-gold astrolabe arcs rotating in opposite directions around a quiet star. |
| 172 | Event 172 | Aurora crown: a shimmering overhead halo of emerald-teal rays fanning outward from a zenith point. |
| 173 | Event 173 | Orbital mirror array: three golden hexagonal reflector satellites drifting in formation and glinting in starlight. |
| 174 | Event 174 | Starlight dolphin: a sleek luminous cyan silhouette leaping in a smooth parabolic arc across the upper sky. |
| 175 | Event 175 | Plasma ring: an expanding luminous violet-blue torus drifting slowly across the upper sky. |
| 176 | Event 176 | Star-weaver moth: a pale luminescent luna moth with twin sweeping emerald-white wings fluttering across the sky. |
| 177 | Event 177 | Jellyfish caravan: four tiny lavender-cyan medusae drifting in a diagonal string across the upper sky. |
| 178 | Event 178 | Corona ring: a dark eclipsed disc ringed by six softly pulsing golden prominence flares. |
| 179 | Event 179 | Ribbon comet: a bright emerald-white comet trailing a sinusoidal waving ion tail. |
| 180 | Event 180 | Gravity lens arc: twin pale-blue Einstein arcs curving around an unseen dark mass with two lensed star glints. |
| 181 | Event 181 | Celestial fan: a delicate fan of seven pale-gold starlight rays unfolding and sweeping gently across the upper sky. |
| 182 | Event 182 | Comet pair: two icy blue-white comets sweeping in parallel with crisp twin tails. |
| 183 | Event 183 | Star-crown halo: a ring of eight twinkling pearl-cyan stars rotating slowly around a soft nebula haze. |
| 184 | Event 184 | Sky-kite squadron: three luminous rose-amber diamond kites gliding in chevron formation with fluttering tails. |
| 185 | Event 185 | Sky-whale pod: two luminous indigo-aqua sky-whales gliding in tandem across the upper sky. |
| 186 | Event 186 | Star-crystal snowflake: a six-pointed pale-cyan ice crystal rotating serenely in the upper sky. |
| 187 | Event 187 | Ion ringlet swarm: three tiny glowing violet-blue plasma rings drifting in a loose triangle formation. |
| 188 | Event 188 | Starlight pendulum arc: a sweeping golden-white meteor arc leaving a curved trail of five fading sparks. |
| 189 | Event 189 | V-formation geese: a crisp chevron of 9 migratory birds with synchronized, slightly staggered wingbeats. |
| 190 | Event 190 | Moonlit albatross: a wide-winged oceanic glider banking gently on long slender swept wings. |
| 191 | Event 191 | Swift squadron: 7 crescent-winged swifts banking together in tight echelon. |
| 192 | Event 192 | Crane migration: a long undulating diagonal line of 8 graceful cranes. |
| 193 | Event 193 | Starlight murmuration: a fluid twisting cloud of 28 small birds morphing smoothly across the upper sky. |
| 194 | Event 194 | Twin hawks: two agile hawks spiraling around each other in aerial chase. |
| 195 | Event 195 | Night owl patrol: a large pale-bellied owl flying silent and steady with deep, slow wingstrokes. |
| 196 | Event 196 | Condor thermal: a massive condor with broad wings riding a high-altitude arc. |
| 197 | Event 197 | Storm petrels: five small dark seabirds weaving in sinusoidal wave-skimming flight across the sky. |
| 198 | Event 198 | Raven trio: three sleek ravens flying in a loose staggered trail. |
| 199 | Event 199 | Aurora bird: a ghostly bioluminescent cyan-emerald spectral bird gliding with a faint stardust wake. |
| 200 | Event 200 | Peregrine pursuit: a fast raptor in a shallow power-dive chasing a nimble smaller bird that jinks ahead. |
| 201 | Event 201 | Pelican line: five pelicans gliding in synchronized single-file line. |
| 202 | Event 202 | Silver-winged tern: three slender arctic terns with long forked tails and silver-lit upper wings slicing cleanly through the night air. |
| 203 | Event 203 | Constellation flock: seven luminous pale-gold star-birds flying in a loose diamond formation, each trailing a tiny pinpoint glimmer. |
| 204 | Event 204 | Albatross pair: two long-winged ocean gliders banking slowly in tandem. |
| 205 | Event 205 | Comet shower: three small icy comets streaking in parallel with cyan tails. |
| 206 | Event 206 | Prism halo: a rotating hexagonal ice-crystal halo around a pale moonlet. |
| 207 | Event 207 | Wind ribbons: two sinuous pale-lavender air currents drifting across. |
| 208 | Event 208 | Celestial whale: a slow dark silhouette with soft cyan bioluminescent spots. |
| 209 | Event 209 | Paper gliders: four crisp folded gliders riding a gentle thermal. |
| 210 | Event 210 | Eclipse ring: a dark disc with a thin glowing golden corona drifting by. |
| 211 | Event 211 | Crane chevron: five cranes gliding in an asymmetric V-formation. |
| 212 | Event 212 | Astrolabe wheel: delicate spinning brass-toned rings and pointers. |
| 213 | Event 213 | Noctilucent wisps: layered silver-blue high-altitude cloud streaks. |
| 214 | Event 214 | Sky lantern cluster: five warm paper lanterns drifting gently upward. |
| 215 | Event 215 | Manta pair: two graceful sky mantas gliding with undulating wingtips. |
| 216 | Event 216 | Shooting star arc: a curved meteor leaving a sparkling amber-white wake. |
| 217 | Event 217 | Sundog twin: pale prismatic mock-suns flanking a faint central arc. |
| 218 | Event 218 | Swallowtail drift: three large nocturnal moths gliding on high thermals. |
| 219 | Event 219 | Starlight harp: vertical shimmering aurora strings plucked by a passing wave. |
| 220 | Event 220 | Cloud galleon: a translucent mist-ship with billowing vapor sails. |
| 221 | Event 221 | Moonbow arc: a faint pale-silver and soft-violet lunar rainbow arc. |
| 222 | Event 222 | Comet glider: a sleek winged silhouette towing a pale-gold stardust wake. |
| 223 | Event 223 | Prism halo: a faint iridescent ring surrounding a pale drifting moonlet. |
| 224 | Event 224 | Wind ribbon: a sinuous ribbon of pale-jade mist rippling through the sky. |
| 225 | Event 225 | Starflower bloom: a rotating six-petaled glowing blossom drifting across the sky. |
| 226 | Event 226 | Twin owls: two silent owls gliding wingtip-to-wingtip across the night sky. |
| 227 | Event 227 | Meteorite shower: three staggered amber-white streaks racing in parallel. |
| 228 | Event 228 | Sky jellyfish: a translucent bell pulsing gently with trailing filaments. |
| 229 | Event 229 | Paper crane pair: two origami cranes banking gently in tandem. |
| 230 | Event 230 | Aurora ribbon: a vertical curtain of pale green and violet light drifting by. |
| 231 | Event 231 | Fireball ember: a bright orange-gold meteoroid shedding glowing sparks behind it. |
| 232 | Event 232 | Starlit kite: a diamond kite with a fluttering ribbon tail drifting across the sky. |
| 233 | Event 233 | Starlight glider: a delta-wing glider with faint teal wingtip trails. |
| 234 | Event 234 | Moonseed float: glowing dandelion-like star seeds drifting on a gentle breeze. |
| 235 | Event 235 | Solar wind sail: a luminous triangular sail catching a stream of golden motes. |
| 236 | Event 236 | Starlight pendulum: a glowing bob swinging beneath a drifting silver arc. |
| 237 | Event 237 | Sky-whale pod: two gentle sky-whales swimming side-by-side through the clouds. |
| 238 | Event 238 | Ringed planetoid: a small lavender-gray globe with a tilted golden ring. |
| 239 | Event 239 | Sparkler swirl: a spiraling trail of tiny pale-gold sparks drifting across the sky. |
| 240 | Event 240 | Crescent moth: a pale-cyan nocturnal moth with curving crescent wings. |
| 241 | Event 241 | Starlit ringlet: a spinning golden hoop trailing tiny sparkling motes. |
| 242 | Event 242 | Twin starlets: two pale-blue and warm-gold stars orbiting each other as they drift. |
| 243 | Event 243 | Floating lantern boat: a crescent paper skiff carrying a tiny amber lantern. |
| 244 | Event 244 | Silver swift: a fast, slender swift banking smoothly across the upper sky. |
| 245 | Event 245 | Stardust spiral: a curling helix of pale-gold motes drifting through the night. |
| 246 | Event 246 | Sky compass: a faint glowing four-pointed star rotating slowly as it crosses. |
| 247 | Event 247 | Vapor rings: three expanding smoke-like rings drifting gently across the sky. |
| 248 | Event 248 | Meteor pair: two parallel cyan-white streaks racing together across the sky. |
| 249 | Event 249 | Starlit ribbon: a drifting banner of pale lavender and silver stars. |
| 250 | Event 250 | Twilight comet arc: a curved golden-amber comet with a sparkling tail. |
| 251 | Event 251 | Aurora halo: an expanding emerald-teal ring with a soft inner shimmer. |
| 252 | Event 252 | Stardust spiral: a rotating pinwheel of tiny gold and violet sparks. |
| 253 | Event 253 | Nebula wisp: overlapping translucent rose and teal cloud puffs. |
| 254 | Event 254 | Comet cross: two brief pale-gold shooting streaks crossing at an angle. |
| 255 | Event 255 | Lunar corona: concentric iridescent ice-blue and pale-gold rings. |
| 256 | Event 256 | Prism flare: a diamond-shaped refraction burst with spectral rays. |
| 257 | Event 257 | Meteor fork: a fast meteor that splits into two diverging ember trails. |
| 258 | Event 258 | Star kite: a drifting diamond constellation with a trailing tail of sparks. |
| 259 | Event 259 | Crescent mirage: a shimmering double crescent arc in pale silver-blue. |
| 260 | Event 260 | Celestial harp: parallel shimmering vertical light strings drifting in the sky. |
| 261 | Event 261 | Polar shimmer: vertical ice-cyan light curtains swaying gently. |
| 262 | Event 262 | Ion trail: a segmented violet-cyan streak with glowing nodes. |
| 263 | Event 263 | Amber flare: a pulsing warm-orange star with four diagonal rays. |
| 264 | Event 264 | Glider flock: three pale-silver V-shaped gliders cruising in formation. |
| 265 | Event 265 | Comet wheel: a rotating ring of four amber-white comet sparks. |
| 266 | Event 266 | Starlit cascade: three staggered falling star motes with faint vertical tails. |
| 267 | Event 267 | Twin halo: two interlocking pale-gold and sky-blue orbital rings. |
| 268 | Event 268 | Sky lantern trio: three warm paper lanterns drifting upward in a gentle arc. |
| 269 | Event 269 | Aurora ribbon: a sinusoidal emerald-violet wave across the upper sky. |
| 270 | Event 270 | Starlight crown: a five-point upward arc of pale gold and cyan stars. |
| 271 | Event 271 | Meteor showerlet: three parallel short silver-gold streaks descending together. |
| 272 | Event 272 | Zodiac gleam: four connected pale-blue stars forming a drifting zig-zag asterism. |
| 273 | Event 273 | Sky prism arc: three thin concentric spectral arcs in coral, gold, and cyan. |
| 274 | Event 274 | Orbiting twins: two bright cyan and gold sparks circling a shared center. |
| 275 | Event 275 | Aurora plume: a rising fan of pale mint and lavender light rays. |
| 276 | Event 276 | Comet braid: two intertwined sinusoidal trails behind a bright silver-gold head. |
| 277 | Event 277 | Starlight diamond: four pulsing stars at the corners of a rotating diamond. |
| 278 | Event 278 | Celestial compass: a rotating pale-gold crosshairs star with a faint outer ring. |
| 279 | Event 279 | Nebula ring: a soft tilted ellipse of violet and pale-aqua dust motes. |
| 280 | Event 280 | Starburst halo: six radial golden-white spikes around a bright core. |
| 281 | Event 281 | Silver kite: a tilted glowing silver-blue delta kite gliding with a ribbon tail. |
| 282 | Event 282 | Aurora arch: a high curved ribbon of pale green and cyan light segments. |
| 283 | Event 283 | Stardust veil: five vertical shimmering threads of lavender-white dust. |
| 284 | Event 284 | Solar mote: a warm golden orb surrounded by three orbiting ember specks. |
| 285 | Event 285 | Frost halo: a pale-cyan hexagonal ring of ice-crystal points. |
| 286 | Event 286 | Meteor arc: a bright silver meteor leaving a curved trail of three fading sparks. |
| 287 | Event 287 | Sky chime: a horizontal silver bar with three dangling star-pendants. |
| 288 | Event 288 | Twilight prism: a rotating pale-violet triangle with glowing vertices. |
| 289 | Event 289 | Starlight plume: a drifting fan of four pale-gold spark trails. |
| 290 | Event 290 | Aurora spire: a tall tapering column of emerald-cyan shimmer. |
| 291 | Event 291 | Silver crescent pair: two facing pale-silver crescents drifting together. |
| 292 | Event 292 | Starlight braid: two crossing sine waves of silver-gold sparks. |
| 293 | Event 293 | Comet cluster: a tight trio of golden-white shooting streaks flying in formation. |
| 294 | Event 294 | Starlight pendulum: a swaying silver-cyan star hanging from a faint upper point. |
| 295 | Event 295 | Celestial ribbon: a twin-layered undulating band of pale blue and gold light. |
| 296 | Event 296 | Starlit ringlet: a small ring of five twinkling pale-gold stars. |
| 297 | Event 297 | Comet arrow: a sharp silver-blue arrowhead streak with a bright core. |
| 298 | Event 298 | Starlight fan: five radiating silver-gold spokes from a drifting star center. |
| 299 | Event 299 | Aurora crown: a shimmering arc of five emerald, cyan, and violet star points. |
| 300 | Event 300 | A poised silhouette floats above a bright, rhythmic stairway. |
| 301 | Event 301 | A moon-whale drifts by, its constellation-like markings glowing along its back. |
| 302 | Event 302 | A small flotilla of paper lanterns sways beneath a curved golden thread. |
| 303 | Event 303 | A jewel-blue planet turns slowly inside a broad, luminous ring. |
| 304 | Event 304 | Three broad aurora ribbons ripple past like translucent silk in the night. |
| 305 | Event 305 | A brass skyship sails on a bank of cloud, its striped balloon and propeller turning. |
| 306 | Event 306 | A constellation dragon coils through the sky, leaving tiny stars in its wake. |
| 307 | Event 307 | A giant moon-jelly pulses through the upper air, with fine, drifting tendrils. |
| 308 | Event 308 | A wind-up star clock opens its four silver petals and releases bright sparks. |
| 309 | Event 309 | A tiny observatory rides a crescent moon, its telescope tracking a falling star. |
| 310 | Event 310 | A rose-gold phoenix unfurls a fan of ember-tipped wings across the sky. |
| 311 | Event 311 | Mezmor the Magician rides a crescent of violet light across the sky, top hat tilted, cape streaming, conjuring a spiral of golden stars from his wand. |
| 312 | Event 312 | A meteor shower rakes the sky: seven parallel streaks with glowing heads and long fading dust trails, arriving in a slow staggered volley. |
| 313 | Event 313 | A satellite train crosses in single file: nine steady pinpoints evenly spaced along one line, the lead one glinting brighter as it catches the sun. |
| 314 | Event 314 | A paper dragon kite undulates across the sky: a chain of glowing round segments rippling in a travelling wave, horned head and a tail of ribbons. |
| 315 | Event 315 | A sky ferry crosses on quiet oars of light: a low lantern-lit barge with a hooded ferryman poling it along, each stroke leaving a slow ripple of silver. |
| 316 | Event 316 | A ring of twelve bell-stars tolls in sequence around a quiet centre: each star brightens in turn and sends one thin expanding ring of pale sound. |
| 317 | Event 317 | An ember caravan: a slow line of five hooded wagons of coal-light drifting across the high sky, each trailing a thin ribbon of warm smoke. |
| 318 | Event 318 | A frost comet: an icy blue-white head with a tail of slow hexagonal snow crystals that tumble and glitter as they fall behind it. |
| 319 | Event 319 | A lantern jellyfish rises slowly against the drift: a translucent rose-amber bell pulsing open and closed, six long tentacles swaying beneath it. |
| 320 | Event 320 | We could build a tree: a carpenter's scaffold drifts through the sky and a wooden tree assembles itself plank by plank, its leaf-lanterns lighting one by one as the last board is nailed home. |
| 321 | Event 321 | A sky whale songs: a slow indigo leviathan breaching in an arc of mist, three pale sound-rings spreading from its head as it sings. |
| 322 | Event 322 | A kite of storm-light: a dark diamond crackling along its spars, towing a long key-string of small lightning knots that flicker one after another. |
| 323 | Event 323 | A procession of clockwork moons: five small brass moons in a line, each showing a different phase, ticking forward one phase-step in unison. |
| 324 | Event 324 | A dandelion clock of light: a pale seed-head drifting, its parachute seeds letting go one by one and floating off on their own slow winds. |
| 325 | Event 325 | An aurora loom: vertical emerald-violet threads on a high beam, a bright shuttle weaving left and right and leaving a woven band of light behind it. |
<!-- SKY:END -->

---

## 9. Battles and ships

[Back to contents](#contents)

*Related:* [section 4](#4-effect-catalogue-and-scheduling) · [section 10](#10-atmosphere-foreground-long-scene-world-jump-alien-weather-and-screen-fade)

Ships are polygon designs (`ship_designs[]`) painted in bands of light and drawn opaque, blended back at
`SHIP_OPACITY`. Nine weapons (`weapon_specs[]`): pulse, beam, plasma, mass driver, flak, missile, swarm, torpedo and
rail. Each shot is drawn from its age, so it is stateless.

### Battle flyby (6 scenarios)

| Kind | Scenario |
| ---: | --- |
| 0 | Classic head-on pass firing pulse bolts |
| 1 | Pursuit ambush: a heavy mid-class raider chases two weaving fighters, firing plasma and flak volleys behind them |
| 2 | Stealth torpedo run: a lone bomber swoops low, fires a glowing torpedo at a distant cruiser, and banks away |
| 3 | FTL slingshot: a cruiser drops out of hyperspace in a bright flash, fires a broadside at a picket, then accelerates to warp |
| 4 | Blockade break: a fast runner threads between two hovering gunboats, firing crossfire flak |
| 5 | Stealth decloak strike: a cloaked corvette shimmers into view behind a frigate, fires a railgun lance and banks away |

### Dogfight (6 scenarios)

| Kind | Scenario |
| ---: | --- |
| 0 | Looping chase: one pair, two passes |
| 1 | Scissors duel: two fighters weave from opposite edges in mirrored sine loops, exchanging fire until one is downed |
| 2 | Strafing run: an interceptor dives repeatedly on a courier while a defender tries to screen it |
| 3 | Vertical climb and stall: two fighters pull into steep climbing arcs, stall near the top, and dive back trading shots |
| 4 | Wingman rescue: a damaged fighter flees a pursuer until a wingman dives in from above, downs the pursuer and escorts the survivor off screen |
| 5 | Asteroid slalom: two fighters weave among four drifting sky-rocks, exchanging pulse bolts |

### Background battle (5 scenarios)

| Kind | Scenario |
| ---: | --- |
| 0 | Furball: two or three pairs fighting at once |
| 1 | Convoy ambush: two mid-class ships cross the upper sky under fire from darting interceptors with swarm missiles and flak |
| 2 | Orbital barrage: two distant capital ships hold station on opposite flanks, trading beam and railgun volleys across a fighter screen |
| 3 | Minefield gauntlet: a blockade runner weaves through drifting proximity mines while fighters give chase |
| 4 | Carrier launch: a heavy carrier holds station and launches fighters to intercept incoming bombers |

### Fleet battle (6 scenarios)

Fleet battles place ships with `fleet_pose()`, each gun fires on its own schedule (`fleet_fire()`), and the
losing fleet loses ships one at a time (`fleet_death()`). The formation is chosen by the kind.

| Kind | Scenario |
| ---: | --- |
| 0 | Standard engagement: two fleets approach, fire, and the loser retreats. This is the default formation, used when no other branch applies. |
| 1 | Crescent encirclement: the winner forms a wide enveloping arc, while the trapped side clusters tighter toward the centre |
| 2 | Parallel broadside: both lines steam across the sky side by side at different altitudes, trading broadsides before the loser peels off |
| 3 | Dreadnought siege: one side anchors around a central flagship, while the attackers orbit in a wider flanking column |
| 4 | Pincer crossfire: the winning fleet splits into two flanking wings that close around a retreating centre column |
| 5 | V-wedge charge: the winning fleet forms a sharp spearhead that drives through a staggered defensive screen |

---

## 10. Atmosphere, foreground, long scene, world jump, alien weather and screen fade

[Back to contents](#contents)

*Related:* [section 4](#4-effect-catalogue-and-scheduling) · [section 7](#7-hill-events-and-the-stair-walker) · [section 11](#11-season-and-weather)

### Atmosphere (4 kinds)

| Kind | Effect |
| ---: | --- |
| 0 | Aurora, drawn by `draw_aurora()` |
| 1 | Flash scene |
| 2 | Eclipse scene |
| 3 | Solar flare scene |

### Foreground (4 kinds)

Drifting particles drawn over the clock cards.

| Kind | Effect |
| ---: | --- |
| 0 | Particles drifting down with a sway |
| 1 | Red particles rising with the drift |
| 2 | Warm particles falling in a stream |
| 3 | Faint grey dust motes drifting slowly upward at low opacity |

### Long scene (7 kinds)

| Kind | Scene |
| ---: | --- |
| 0 | Hill garden: plants grow up the ridge |
| 1 | Flood: a rising blue water line across the landscape |
| 2 | Ember band: a warm fire glow along the middle ridge with flickering sparks |
| 3 | Dusk bands: a dim blue overlay with six slow horizontal bands |
| 4 | Lone figure: a figure stands on the landscape against a dark overlay |
| 5 | Bioluminescent tide: glowing cyan-emerald surf swells up the near ridge with drifting motes |
| 6 | Slow skyward migration: a convoy of five ships, one mid-class and the rest small, drifts across the sky, some with glowing lanterns |

### World jump (4 kinds)

A short transition: a tunnel opens, the view jumps to a destination, and it returns. The kind is the destination.
The destination sky is tinted by its palette, with terrain ridges drawn over it.

| Kind | Destination | Sky tint |
| ---: | --- | --- |
| 0 | Teal world | Teal (36, 90, 112) |
| 1 | Rust world | Rust (128, 66, 75) |
| 2 | Moss world | Moss green (74, 103, 68) |
| 3 | Violet world | Violet (98, 79, 132) |

### Alien weather (5 kinds)

Alien particle weather. Every kind falls downward and leans right, like normal rain, so the particles never
cross at different angles. Each kind has its own sky tint:

| Kind | Sky tint | Notes |
| ---: | --- | --- |
| 0 | Green | Longer streaks |
| 1 | Violet | Standard streaks |
| 2 | Blue | Draws a large planet in the upper sky |
| 3 | Red | Adds a flashing light |
| 4 | Amber | Standard streaks |

### Screen fade (1 kind)

A full-screen fade in and out. Overlays like this force the backdrop to be redrawn once per fade.

---

## 11. Season and weather

[Back to contents](#contents)

*Related:* [section 3](#3-how-it-works) · [section 8](#8-rare-sky-events) · [section 10](#10-atmosphere-foreground-long-scene-world-jump-alien-weather-and-screen-fade)

- Seasons last 5 minutes each (spring, summer, autumn, winter) and blend over the last 20 seconds.
- Weather changes every 65 seconds from a table of ten levels, each giving sunshine, rain, snow, clouds, fog,
  wind, lightning and aurora. Weather levels are blended over 12 seconds.
- Rain and snow never fall together. A change from one to the other fades the first out before the second fades in.
- Autumn draws up to 40 leaves at the height of the season. Spring draws up to 36 cherry blossom petals that
  drift with a sway.

---

## 12. Typography and the clock

[Back to contents](#contents)

*Related:* [section 2](#2-building-installing-and-running) · [section 3](#3-how-it-works)

- **Digits** (`get_digit_glyph_texture()`, `get_digit_pair_gap()`, `blit_digits()`): each glyph is measured for its
  alpha-weighted centre of mass, average sidebearings and a 64-bin vertical edge profile. Single digits are
  optically centred, and pairs are kerned against `"00"`.
- **Date** (`render_localized_date()`, `resolve_date_font_path()`): uses the system `LC_TIME` locale for
  weekday and month names. If the bundled Audiowide covers every character of the text, the date is drawn with
  SDL_ttf straight from that file, with the font's own kerning (`TTF_SetFontKerning`). Otherwise it goes to
  PangoCairo with Fontconfig fallback, which is how non-Latin scripts render; the font file is registered with
  Fontconfig at startup (`register_date_font_for_pango()`). Script detection uses glyph coverage
  (`date_font_covers_text()`), not `TTF_GetGlyphScript()`, which returns the same value for Latin and CJK in this
  SDL_ttf. If neither path renders, the clock shows `YYYY · MM · DD` through
  `render_date_surface_with_spacing()`. `GLUQLO_DATE_FONT` overrides the font. A dark, slightly transparent
  outline (`date_outline_surface()`) is baked around the finished date surface so it stays readable over a
  bright sky; it is applied at one point in `render_clock()` and does not affect font loading or script routing.
- Previews are in `dev/captures/`: `date_font_choices.png`, `date_font_more_options.png`,
  `date_font_more_options_chakra_bold.png`, `date_font_languages.png` and `date_style_iso_preview.png`. The nine
  full-screen captures are in `assets/`: `preview.png` (Game of Life), `preview_japanese.png`,
  `preview_french.png`, `preview_tibetan_stairs.png`, `preview_faery.png` (the retro cinematic),
  `preview_menger.png` (`demoscene:31`), `preview_kaleidoscope.png` (`demoscene:18`),
  `preview_trees_hollow.png` (`trees:7`) and `preview_trees_moonoak.png` (`trees:0`).

---

## 13. Development

[Back to contents](#contents)

*Related:* [section 2](#2-building-installing-and-running) · [section 5](#5-demoscene) · [section 6](#6-conways-game-of-life) · [section 14](#14-build-release-and-repository-workflow)

### Adding an event

- **Rare sky or hill event:** write the function above the `NEW_SKY_EVENTS_ABOVE` or `NEW_HILL_EVENTS_ABOVE`
  marker, add it to the table above `NEW_SKY_KINDS_ABOVE` or `NEW_HILL_KINDS_ABOVE`, and bump `RARE_SKY_KINDS`
  or `HILL_EVENT_KINDS`. A `static_assert` fails the build if they disagree. Give the function a comment directly
  above it; the catalogue uses that comment as the description.
- **Scheduled effect:** write `render_xxx()` starting with `effect_window()`, add an `EffectSpec` in
  `scene_core.c`, add it to `effect_table[]`, and call the renderer from `backdrop.c`.
- **Gallery kind:** append it at the end of its band so existing kinds keep their numbers, then update the count
  constant and the `static_assert`. Never renumber or reorder existing kinds — replace a scene in place at its
  own index (see [section 5](#5-demoscene)). Retro scenes live in `src/retro_gallery.c`; add the drawing function,
  extend `RETRO_KIND_COUNT` in that file, and dispatch the new kind in `render_retro_gallery()`.
- **Kind counts:** counts are named constants, never repeated as literals. Demoscene is `CLASSIC_DEMOSCENE_KINDS`
  (32, classic 0–31) plus `DEMOSCENE_GALLERY_KIND_COUNT` (26, line-art, in `scene_gallery.h`); its total
  `DEMOSCENE_KINDS` is derived from them. Fractal uses `FRACTAL_KIND_COUNT`, Life uses `LIFE_GALLERY_KIND_COUNT`
  built from its band constants. Change a count in one place and the dispatch and guards follow. `./gluqlo -effect
  list` shows the totals the build actually uses.

### Harnesses

All of these draw offscreen, so kinds can be judged without the clock cards in the way. They need the Xvfb
virtual display (`DISPLAY=:90`).

- `dev/tools/check_event.sh sky|hill KIND [seconds]`: one kind on the virtual display, with a screenshot.
- `dev/tools/draw_sky.sh FIRST LAST`: rare-sky kinds mid-screen at full size.
- `dev/tools/draw_backdrop.sh`: the default backdrop at six points of the season and weather schedule, tiled into
  `sheet_backdrop.png`. Unlike the others it needs no display: it renders through a software renderer with
  `SDL_VIDEODRIVER=dummy`, and links without `gluqlo.o` and `clock_render.o` because `clock_render.c` needs the
  globals defined in `gluqlo.c`.
- `dev/tools/batch_sheet.sh`: contact sheet for a range of hill kinds.
- `dev/tools/draw_life.sh FIRST LAST`: Life kinds, with a contact sheet.
- `dev/tools/draw_fractal.sh FIRST LAST`: fractal-gallery kinds, with a contact sheet.
- `dev/tools/draw_lineart.sh FIRST LAST`: line-art gallery kinds, with a contact sheet.
- `dev/tools/draw_retro.sh FIRST LAST [PHASE_MS]`: retro-gallery kinds, with a contact sheet. Like
  `draw_backdrop.sh` it needs no display: it renders through a software renderer with `SDL_VIDEODRIVER=dummy`.
- `dev/tools/draw_trees.sh FIRST LAST [PHASES_MS] [WxH]`: trees-gallery kinds at a comma list of phases, with a
  contact sheet and the per-frame render time. It needs no display and never runs `make` (it compiles `src/trees_*.c`
  into a temp dir and links the objects already built in `src/`), so several runs can go at once; set `OUT` to keep them apart.
- `dev/tools/test_kinds.sh EFFECT [FIRST] [LAST] [SECONDS]`: tests every kind of any effect (the names in `./gluqlo -effect list`) through the real binary, one frame each, and writes a labelled contact sheet. It reports any kind the build rejects, any crash or early exit, and any sanitizer error (run it with `BIN=` pointing at a sanitizer build). Examples: `dev/tools/test_kinds.sh life`, `dev/tools/test_kinds.sh fractal 30 55 6`, and `BIN=/tmp/gluqlo_asan/gluqlo dev/tools/test_kinds.sh life`. The exit status is 1 if any kind failed.
- `dev/tools/life_check.py`: simulates a Life pattern and reports its period and population.
- `dev/tools/gen_catalogue.py`: regenerates the generated blocks in this document (`CATALOGUE`, `COUNTS`, `SEC5`, `SEC6`, the seven `BAND_*` blocks, `SKY` and `HILL`), all from the build's `-effect list` output and the sources. `--check` fails when any of them is out of date, so a count changed in the code cannot drift from the docs.

Screenshots are taken with `xwd -root` on `DISPLAY=:90`, cropped to the 1024×768 window at (128, 16), and converted
with Pillow. ImageMagick is not installed on this machine.

Check that a binary is fresh before judging a change. A stale binary once made a change look as if it had no effect.

---

## 14. Build, release and repository workflow

[Back to contents](#contents)

*Related:* [section 2](#2-building-installing-and-running) · [section 13](#13-development) · [section 15](#15-change-history)

### Branches

- Work happens on `l-space`, the repository's default branch on GitHub. `master` is upstream's branch and is not
  used for releases.
- `release-linux-windows` was a temporary branch. It was merged into `l-space` and deleted.

### Pushing

- Push code changes to `origin l-space` after checking the build with `make`.
- Add `[skip ci]` to the commit message of code pushes, so no build starts.
- Do not push tags (`v*`) or start release builds unless a release is requested.

### The release workflow

`.github/workflows/release.yml` builds three packages, in two stages: Linux and Windows first, then the macOS job.
The macOS job runs last and cannot block a release.

| Package | Runner | Status |
| --- | --- | --- |
| `linux-x86_64` | ubuntu-24.04 | Builds (also for Steam Deck) |
| `windows-x86_64` | windows-latest, MSYS2 UCRT64 | Builds |
| `macos-arm64` | macos-15 | Builds (v1.1.5). Starts after Linux and Windows. |

The `steamdeck-x86_64` job was removed: the generic Linux x86_64 build (ubuntu-24.04) already runs fine on Steam Deck
Stable, eliminating the need for a separate Steam Deck build. The `macos-x86_64` (Intel) job was also removed after
v1.1.5: Homebrew no longer supports macOS Intel — it builds from source and fails on `gobject-introspection` — and
GitHub drops the Intel runners in 2027. See [section 16](#16-known-issues-and-open-items).

- **Triggers:** manual start only (`workflow_dispatch`). Pushes and tags do not start a build.
- **Release job:** runs when Linux and Windows succeed, even if a macOS job fails. It copies the archives that exist
  to `downloads/<ref>/` on `l-space`, and creates a GitHub release when the ref is a tag.
- **Making a release:** push the tag yourself, then start the workflow on it:

      gh workflow run release.yml -R tire-regroover/gluqlo --ref vX.Y.Z

  or use **Run workflow** on the Actions page and choose the tag.
- **From a codespace** the built-in token cannot `workflow_dispatch` (HTTP 403), and its pushes never
  trigger workflows — but `repository_dispatch` works. Point the tag at the `l-space` tip, then:

      gh api -X POST repos/tire-regroover/gluqlo/dispatches \
        -f event_type=release-build -f 'client_payload[tag]=vX.Y.Z'

  That builds the branch tip and names the release and `downloads/` folder from `client_payload.tag`
  (`RELEASE_NAME` in the workflow). This is how v1.2.0 was built.

### Local Linux package

`dev/build/build_linux.sh` builds and packages the Linux archive locally, using a launcher script in place of
`patchelf`. `dev/build/build_all.sh` runs it and lists the packages that need CI. Notes are in
`dev/build/README.md`.

---

## 15. Change history

[Back to contents](#contents)

*Related:* [section 1](#1-overview) · [section 16](#16-known-issues-and-open-items)

Newest first. Earlier work is grouped by topic, because the session log did not keep dates. Kind numbers in entries before the fractal split (2026-12-15) use the older numbering, so they may not match the current kinds.

### 2026-12-31 — the walker keeps an appointment; life never doubles up

- **Stair walker on a 40-minute slot**: `stair_walk` moved from 27.5 to 40 minutes, and kind 300 left
  the random hill pool (the other 320 kinds now deal uniformly). One scheduled appearance per
  40-minute window, random moment inside it, priority 0 — no more double walkings close together.
  `-effect hill_event:300` and the menu still play it on demand.
- **Life anti-clump**: a life roll directly after the previous accepted life slot yields to the
  demoscene, so the automata never play back-to-back however the dice fall. Family weights unchanged
  (life ~5%); the rule is pure in the slot, so Next and the tour agree with the screen.
- Kind picking became slot-aware end to end (`scheduled_visual_kind_slot`, `scheduled_kind_for`,
  `effect_base_duration` all take the slot); the tour walkers carry it through. Sweep tests green.

### 2026-12-31 — v1.3.0 released

- **v1.3.0 published** (desktop: linux, windows, macOS): the 579-kind Life
  library with story-length durations, family weights, Pipe Dream (retro
  kind 12), Pelham 1-2-3 (retro kind 11), the Apply flash, and bare effect
  lists. Tag moved to the l-space tip so the binaries carry every fix;
  notes in `dev/logs/release_v1.3.0_notes.md`.

### 2026-12-31 — Pelham's canyon reads at night; Pipe Dream's path generator survives its first step

- **Pelham's buildings brighten**: the urban canyon's towers swapped the
  dark rail-steel palette for white outlines, a grey body and bright lit
  windows, so the skyline reads against the midnight tunnel sky instead
  of dissolving into it.
- **Pipe Dream's path generator no longer divides by zero**: the first
  loop iteration divided the direction hash by `iter == 0`; it now divides
  by `iter + 1`. Two dead locals (`entry_opp`, `dir`) are gone — the build
  is warning-free again.

### 2026-12-31 — Bare effect lists: -effect is the default option

- **`gluqlo retro:12`** now means `gluqlo -effect retro:12`: any argument
  whose first comma-token names a known effect (NAME, NAME:KINDS) is taken
  as the effect list, and a bare `list` lists the effects. The `-effect`
  flag still works exactly as before; anything that is not a known effect
  name is still an invalid option (exit 1). Help, man page and the French
  catalogue document the shorthand.
- **Pelham's dispatch date draws UTF-8**: `pel_text` was byte-at-a-time, so
  the French date rendered as `d??c` garbage; it now goes through the same
  UTF-8 text path as the other retro bars (`jeu. 31 déc.`).

### 2026-12-31 — Life scenes run long enough to finish their story

- **Per-kind Life durations** (`life_kind_duration_ms()`): seed patterns now
  run 400 generations at their own speed (floor 18 s, cap 90 s) instead of a
  fixed 18 s that cut slow oscillators off before the interesting thing
  happened — a period-240 hassler needs 21.6 s for ONE cycle at 90 ms/gen.
  Rule kinds and tiled copies keep the base 18-24 s. Wired through
  `effect_base_duration()` like the retro/trees/fish/moon per-kind lengths.

### 2026-12-31 — Apply flashes; tiled copies get the fine grid

- **Apply feedback**: a successful Apply settings flashes the header button
  bright green for ~350 ms, fading back to its resting teal, so the press
  visibly did something. Verified live (flash vs rest captures in
  `dev/captures/apply_flash*`).
- **Tiled seed copies use the fine rule-kind grid** (`scale/160`, min 3 px
  cells) — the same high resolution as the old tiled kinds 86-96, not the
  coarse seed grid they first rendered on.

### 2026-12-31 — The big Life library: 579 kinds, tiled high-res copies

- **Life kinds 127-578**: the library grows from 127 to **579 kinds**.
  - 127-140: tiled copies of the 14 tile-safe patterns from the first 30
    (verified by `dev/tools/life_tiled_check.py`: tiled with the renderer's
    4-cell gap, every copy stays bounded and alive for 300 generations;
    spaceships and growers excluded).
  - 141-440: **300 more Conway patterns** curated from `dev/LIFE/all.zip`
    by `dev/tools/curate_life300.py` (B3/S23, bounded, alive at gen 300,
    no die-outs or still lifes).
  - 441-578: tiled copies of the **138 tile-safe** patterns of the 300 —
    the high-resolution treatment, many small copies evolving in parallel.
- The family weight keeps Life at ~5% of scenes no matter the library size.
  `gen_catalogue.py` learns BAND_TILED2/LIB3/TILED3; `gen_effect_info.py`
  resolves all three tiled bands to their sources. Sample sheet:
  `dev/captures/life579_sample.png`.

### 2026-12-31 — Thirty more Life patterns; Life becomes a rare treat (~5%)

- **Life kinds 97-126**: thirty more Conway patterns curated from
  `dev/LIFE/all.zip` by `dev/tools/curate_life30.py` — B3/S23, bounded,
  verified alive at generation 300 on a torus (die-outs and still lifes
  rejected). Oscillators from p2 to p240, spaceships, hasslers and active
  evolvers. Appended after the tiled block; no kind number moves. Life is
  now 127 kinds.
- **Life's schedule weight drops 16 -> 4** (~17% -> ~5% of main scenes):
  with a bigger library the automata should be rarer by default, not more
  common. The freed share flows to the demoscene, fractals and the
  cinematic families.
- `gen_catalogue.py` learns the BAND_LIB2 band; `gen_effect_info.py` only
  treats kinds 86-96 as tiled copies.

### 2026-12-31 — Family weights: the schedule caps Life's share

- **Weighted family picking** in `scheduled_visual_kind()`: the slot picks a
  family by `VISUAL_WEIGHT_*` first, then a kind uniformly inside it. A
  family's scene share is its weight over the total, independent of its kind
  count — so growing the Life pattern library (8,794 patterns in `all.zip`,
  44 Seeds patterns in `b2s.zip`, both now in `dev/LIFE/`) can never make the
  cellular automata the dominant event type. Life: 127 kinds, ~5% of scenes.
  The four duration-lookup mirrors now call the same function; Next and the
  tour stay consistent (sweep test green). Shares documented in section 4.

### 2026-12-31 — Credits where due; Pipe Dream loses its narrator; help order matches the man page

- **README credits**: a "works we tip our hats to" section names the people
  behind the homages — David Joiner (Faery Tale), Tony Gibson/Taskset (Bozo),
  Ocean + Bob Kane with Bill Finger (Batman), The Assembly Line/Lucasfilm
  Games (Pipe Dream), John Godey + Wube (Pelham × Factorio), Mintrocket
  (Dave the Diver), John Horton Conway with Gosper/Goucher/Playle (Life),
  and Benoît Mandelbrot with Julia and Fatou (fractals).
- **Pipe Dream has no narration and no bottom bar**: the game speaks for
  itself and fills the screen to the bottom edge, the side panel running
  full height. The six French narration entries were removed from the
  catalogue.
- **-help option order matches the man page**: meta, display, clock, info,
  playback — each toggle pair together, positive (default) form first.

### 2026-12-31 — Retro kind 12: Pipe Dream, played to a win

- **New retro kind 12, "Pipe Dream"**: the Assembly Line / Lucas Arts puzzle
  (1989) played end-to-end on the shared 320×200 framebuffer. A 10×7 board,
  amber start tap, red drain, Workbench-grey side panel with the five-piece
  NEXT queue, score, level and flow meter. A white corner-bracket cursor lays
  sixteen flanged steel pieces always four cells ahead of the green ooze;
  the route is scripted and verified connected — every piece joins the
  chain, nothing leaks (the no-glitch rule). Six beats over 90 s: the cold
  tap, first pieces, the flow, a wrong-piece discard (the one tension beat),
  the home stretch, and a LEVEL COMPLETE requester with a climbing bonus.
  Appended at the end so no kind number moves; narration typed in the bottom
  bar with the local date, French translations included.

### 2026-12-31 — -lang controls the whole locale, dates included

- **`-lang LANG` now switches everything**: the UI catalogue *and*
  `LC_TIME`/`LC_CTYPE`, so the clock's date line and every retro bar date
  (Tambry parchment, Batman panel, Bozo C64 bar, Pelham dispatch) render in
  the chosen language too. Previously `-lang fr` left the date in the
  system's `LC_TIME` language.
- A bare code tries `fr`, `fr.UTF-8`, `fr.utf8`, then the home region
  `fr_FR.UTF-8`; if none is generated on the host, the UI still switches and
  a warning says the date keeps its previous language.
- Date caches (the clock texture and the three retro `strftime` caches)
  rebuild on a language switch via an i18n epoch counter, not just at
  midnight. `GLUQLO_LANG` still overrides the catalogue only.

### 2026-12-31 — The version is visible: -version, -help banner, menu header

- **`GLUQLO_VERSION`** (`src/gluqlo.h`) is the fallback version, bumped at each
  release alongside the tag. When building from a git checkout the Makefile
  overrides it with `git describe`, so between releases the version reads e.g.
  `1.2.8-11-g609009b` (11 commits past v1.2.8, commit 609009b) and gains
  `-dirty` when there are uncommitted edits. Exactly on the release tag it is
  the plain `1.2.8`; tarball/no-git builds use the fallback.
- **`-version`** prints `gluqlo X.Y.Z` and exits; **`-help`** now
  opens with the same version line above the usage summary.
- **The menu header** shows the version in muted text beside the GLUQLO title
  (clipped away on narrow layouts rather than crowding Apply).
- Man page, bash/zsh completions and the French catalogue updated; the CLI
  docs test now checks 35 public flags.

### 2026-12-29 — The t key wins: date toggle overrides retro hiding

- **Date toggle respects the user in retro scenes**: the framed game screens
  still hide the date line by default (their parchment bar carries the text),
  but pressing **t** now sets a `date_user_toggled` flag — after that your
  explicit on/off choice is honoured even while a retro scene is showing.
  Previously the render condition hid the date unconditionally during retro
  scenes, so **t** appeared to do nothing there.

### 2026-12-29 — Retro kind 11: Pelham 1-2-3 (Factorio × the 1974 film)

- **New retro kind 11, "Pelham 1-2-3"**: a mashup of Factorio rail logistics and
  The Taking of Pelham 1 2 3, built against the reference shots in
  `dev/captures/pelham/`. A closed rail loop plus a dead-end spur; the consist is
  one rigid body sampled from a shared arc-length parameterisation (cars can
  never separate or come apart — the owner's no-glitch rule), with the only
  permitted disassembly being the deliberate run-over gag. Two monochrome
  1974-film cab cuts (Mr Blue and the motorman, the "73" board, the sneeze) sit
  between network beats, and the bottom bar splits into a Factorio stop panel
  and an MTA dispatch board with the $1M T-minus clock. 90 s, appended at the end
  so no kind number moves.

### 2026-12-29 — Nebula smooth, rays irregular, sargasso/trench reverted

- **Nebula squares gone for good**: the backdrop base now rasterizes at FULL resolution
  (cached, rebuilt only on resize — the quarter-res cells were the squares), and the
  nebula turbulence is domain-warped by a slow noise field so the lattice never aligns
  with the screen. Reads as drifting cloud. Proof: `dev/captures/backdrop/nebula_warp*`.
- **God rays no longer uniform**: painted shafts get per-ray width (needles to floods),
  lean, brightness, dissolve depth, sway rate and strong spacing jitter; the photo ray
  combs are gated by a slow seeded amplitude wave so shafts brighten and fade irregularly.
- **Sargasso (13) rafts back to the simple leaf strokes** — the owner preferred the light
  look over the big frond clusters (kept for reference, deprecation tripwire).
- **Trench (19) back to the painted line art** by request (photo composition kept for
  reference, deprecation tripwire). Wreck and reef squid confirmed good by the owner.

### 2026-12-29 — Tide pool: the surge is legible, caustics are a clean web

- **The caustic net is now a connected light web** — two families of phase-modulated
  wavy bright ridges crossing, rendered as a continuous soft field. The old crest-marching
  drew tangled short strokes ("swirls"); a first dot-based attempt read as polka dots. The
  ridge-net reads as sun through a rippled surface. Applies to every scene using
  `caustic_net` (kelp, tide pool, eel garden, tropical cucumber).
- **The surge is now a visible event**: a soft feathered band of stirred water sweeps left
  to right across the pool (~8 s), with foam dashes on the crest. The animals react as the
  front reaches them — surf grass bends and springs back, the sculpin is nudged and braces
  low with pectorals spread wide, the blenny fully ducks into its hole, and the shrimp are
  carried sideways and lifted before settling. Previously only the plants moved and the
  fish sat through it, so the tide was unclear. Proof: `dev/captures/fish/tidepool/`.

### 2026-12-29 — Reverted photo compositions marked deprecated (tripwire)

- The ten kept-for-reference per-pixel compositions (reef night, jelly, tide pool, whale
  fall, octopus, vents, turtle, eel garden, ice, Megapina ROV) now carry
  `[[deprecated("…re-wiring needs an explicit owner decision")]]`. The attribute only
  fires at call sites, so the build stays at zero warnings while they sit unused — but
  re-wiring any of them into the dispatch immediately produces a compiler warning naming
  the owner-decision rule. They are reference material, not dead code: do not delete them
  as cleanup. Library-warning policy unchanged — every warning our build emits gets
  fixed, never suppressed.

### 2026-12-28 — Fish light: per-scene/per-run god rays, thicker kelp stalks

- **The diagonal light beams now differ per scene and per run** instead of every scene
  sharing one fixed fan. Painted `god_rays()` takes a per-scene salt: lean direction
  (left or right), lean magnitude, spacing jitter and sway phase all come from the run
  seed, so each scene's shafts fan differently and re-roll each showing. The three
  per-pixel photo ray formulas (water+bed, open water, California cucumber) likewise seed
  their slant, spacing and drift phase. The vertical submersible shaft (whale fall) is
  unchanged. Proof: `dev/captures/fish/rays/` (same scene, two seeds — the fan shifts).
- **Kelp forest stalks thickened** — the stipe is now sized from the plant height (~half a
  blade wide at the base, tapering to the tip) instead of a sub-pixel thread, so the kelp
  reads as sturdy stems. Proof: `dev/captures/fish/kelp_stalk/`.

### 2026-12-28 — Bozo bars: date at bottom right, pints only climb

- **The Bozo bottom bars now show the local date at bottom right**, like the other retro
  scenes (same format ladder: full weekday, drop the month before abbreviating the day).
  The pint/fare count lives in the header meter only — the bar's old PINTS/FARE tally is
  replaced by the date. Each page's last narration row wraps short of the date, so they
  never overlap and no text is dropped.
- **The pint count only goes UP** as the night goes on — he's getting drunker and drunker:
  5 pub → 17 street → 28 park → 40 collision. Only the hospital bed resets it to 2.
  (Was 5/17/45/40/2, which dipped 45→40 mid-night.) Proof: `dev/captures/bozo-date/`.

### 2026-12-28 — Owner review pass: whale fall, crab, feeding, resolution, noise

- **Whale fall (fish:9) back to the painted line art** — the owner liked the old skeleton,
  so the per-pixel composition is kept for reference but no longer renders. The skeleton is
  now **re-rolled from the run seed every showing**: vertebra count (14–20), spine reach and
  arc lean, which ribs survive and their lengths, neural-spine breaks, skull size and tilt,
  fluke spread. Stable within one run, a different fall each time. Proof:
  `dev/captures/fish/whale_random/` (two seeds, same phase).
- **Dave the Diver (fish:22): no text labels** — the DAVE/BANCHO/DUFF name tags and the
  title card (and their 3×5 font) are removed; the characters carry the scene.
- **California cucumber (fish:23): the hermit crab reads as a crab** — spiral whelk shell,
  cephalothorax, eyestalks, antennae, an oversized left claw that opens and closes, jointed
  stepping legs, contact shadow. Sized to the scene and placed on the open sediment in
  front of the cucumber, not as a sub-pixel speck on the body.
- **Both cucumbers (23/24): feeding is visible** — the sand load is a real grain cluster
  (not a sub-pixel dot) that rides the retracting tentacle shield back to the mouth and is
  wiped in; the arm shortens with the tip so the curl reads.
- **Sardine (1), sargasso (13), wreck (14) back on the old 280k raster budget** — at native
  1.2M resolution their fine detail read worse, not better; the softer raster is the look
  the owner liked. Other photo kinds keep the high budget.
- **Nebula/water plus-sign artifacts smoothed** — the value-noise fade is now quintic
  (zero 2nd derivative at lattice points) in both `smooth_noise` and the photo `noise`,
  and the quarter-res backdrop upscales with linear filtering instead of nearest. The
  fuzzy squares and plus shapes in the nebula band and broad water noise melt away.

### 2026-12-28 — Kelp forest CPU fix: static bed cached, blades culled

- **fish:0 (and every photo scene) was re-rasterizing the whole water column and
  cobble bed every frame** — Worley noise, grain and all — on top of the kelp blades
  scanning all 20 segments per pixel. At 1080p that was ~347 ms/frame (3 fps).
- The water+bed base is time-independent, so it is now rasterized ONCE per
  (size, seed, unit, reef) and cached; each frame copies it and adds only the moving
  god rays and caustics. The caustic gain (base cobble colour × 0.16 × (1−haze) × edge,
  zero on gap lines) is stored per pixel so the animated light reproduces the original
  single-pass ordering exactly. Kelp blades hoist per-segment constants out of the
  pixel loop and cull segments by padded box + row span.
- **~3× faster**: 347 → ~120 ms/frame at the 1.2M-pixel budget, 95 → ~43 ms at the old
  280k budget. Pixel-verified against the pre-change renderer at three phases for
  kinds 0/2/14: max channel diff 1/255 (float-rounding only). Probes:
  `dev/build/kelp_perf.cpp`, `kelp_parts.cpp`; proof captures in
  `dev/captures/fish/kelp_perf/`.

### 2026-12-28 — Bozo narration bar: nothing cut off, same font

- **The retro:9/10 bottom bar no longer drops the tail of long messages.** The old layout
  reserved the tally column on every row and capped the wrap at 4 lines, silently losing up
  to 109 characters (beat 7 of the taxi). Now the tally (PINTS/FARE) sits on the first row
  only, the narration wraps across the full bar width, and longer text is SPLIT INTO PAGES:
  a page of up to four rows types out, holds 2 s, then the next page types. Same 5×7 face,
  same words — every character of every beat shows, English and French (verified with a
  wrap probe, `dev/build/bar_fit.cpp`, and captures in `dev/captures/bozo-taxi/barfit/`).
  Four rows at 8 px pitch end at the bar's last row, g-tails included.

### 2026-12-28 — Nothing flashes out of existence: retro:9/10 continuity pass

- **The retro:2 prop rules applied to the Bozo cinematics** (`dev/memories/repo/retro2-prop-rules.md`).
  Audited every beat transition in kinds 9 and 10 and fixed each flash-out:
  - retro:10: the elephant now HOPS off the roof beside the cab (74–76 s) and ambles out of
    frame (76–84 s) before the camera switch — it no longer rides the roof into a cut that
    erases it. The first left building is always the hospital, so the red cross is on screen
    at departure whatever the seed.
  - retro:10: the bloke WALKS IN from off the right edge (he was standing on the parked cab at
    the cut), and the fall is a real fall — he tips and drops across 2 s into the lying pose,
    one sprite at a time, no ghost double-image. He lies flat ON the pavement (was floating
    against the night) and stays down to the end.
  - retro:10: the five birds FLY IN from the right edge, staggered, and settle into the circle;
    at 128 s they FREEZE at their exact circling positions (one formula for the whole scene —
    the old freeze used different angles/radius, so two birds vanished and three teleported).
  - retro:10: Reg actually GOES IN — the walk ends inside the lit doorway, he pauses, the door
    light dies with him, and two seconds later the top window goes off, as the narration says.
  - retro:9: the park elephant walks off the right edge at the end of its beat (was flashing
    out at the cut); the collision fall animates across 1 s instead of pose-snapping.
- Beat-4 narration updated (the elephant "hops down off the roof and ambles off"), French to
  match. Proof: `dev/captures/bozo-taxi/continuity/` and `dev/captures/bozo/continuity/`
  contact sheets at every transition. `make test` green, zero warnings.

### 2026-12-28 — retro:10 The Taxi Home rebuilt as a 150 s cinematic

- **Two movements, 150 s** (was a 90 s window-view). Movement one: a YELLOW cab heads north up a
  straight road shot like the retro:2 cinematic — depth-scrolling tarmac and verge, lamp posts
  popping over the horizon, the pink elephant riding the roof rack (the cabbie charges two pounds
  for it). Movement two: the camera SWITCHES to the street outside home; Reg, fed and steady,
  deals the damage in a scrap and the dazed BIRDS circle the OTHER guy's head — the dazed-one
  rule with Reg as the dealer this time. Duration 150000 in `retro_kind_duration_ms()`.
- Narration rewritten specific and dry (no filler): the elephant as captive audience giving the
  correct review by saying nothing; Reg handing his cap over politely before putting the bloke
  on the pavement; the birds "tweeting the national anthem of being knocked out." French for all
  eight beats in `fr.po`. Cab spacing verified: TAXI sign wide enough, elephant above the sign,
  Reg inside the rear window. Proof: `dev/captures/bozo-taxi/all-beats.png`.

### 2026-12-28 — -new and -unreleased are public; no hidden flags

- **`-new` and `-unreleased` are now public flags** — in `-help`, the man page, and both shell
  completions (34 public flags, all surfaces agree per `test_cli_docs.py`). No secrets: every
  flag is discoverable and user-friendly. `-new` plays the scenes new AND updated since the last
  release (derived from the release markers, with a just-released fallback to the previous
  release's novelties); `-unreleased` plays only the kinds added since the release.

### 2026-12-28 — retro:10 Bozo's Night Out: The Taxi Home

- **New kind 10: The Taxi Home** — the sequel. Reg folds himself into the back of a black cab and
  the night runs backwards past the window. Same VIC-II palette and 320×200 framebuffer; the
  header swaps the beer meter for a **FARE meter** (PLAYER 1, fare fixed per beat — 3/9/15/21/27 —
  and a row of lit meter lamps). Five beats over 90 s: pulling away, the high street with its lit
  chip shops, the river bridge (towers, cable, moon in the water), the bus stop where the pink
  elephant waits for the number 38 and waves (the driver sees nobody), and home — the top window
  lit, someone waited up. Reg in the back, the cabbie up front; the road draws in front of the
  scenery so nothing overlaps. French narration for all five beats in `fr.po`.
- Wiring: `RETRO_BOZO_TAXI = 10`, `RETRO_KIND_COUNT` 11, `RETRO_GALLERY_KIND_COUNT` 11, explicit
  90000 in `retro_kind_duration_ms()`, dispatch in `render_retro_gallery()`. The bottom bar is now
  `bz_bar_labelled()` (PINTS for the night out, FARE for the taxi). Proof: `dev/captures/bozo-taxi/`.

### 2026-12-28 — Bozo spacing pass: nothing overlaps, pints fixed per beat

- **The original game overlapped sprites and text; ours doesn't** (owner rule). Full audit and
  fix: pedestrian boots now move WITH the legs each frame (were planted while the legs shifted —
  the "detached legs"); the black-coat pedestrian got a grey hat and light collar so the head
  reads against the night sky; the mug grid fits inside the 34-row header band clear of PLAYER 1
  (was 5 rows spilling past the band and 40 columns running off-screen); the pint number has its
  own left block; elephant trunk segments overlap a row so the swing never opens a gap, and the
  legs root inside the belly; Reg's park sway can no longer carry him into the elephant; the
  collision pair stop 14 px apart and the stars circle ABOVE the fallen, never on them; hospital
  rails draw behind Reg, GET WELL SOON sits clear of the banner panel, the drip stand has a base;
  the pub sign panel grew to 18 rows so both lines fit with a gap.
- **Pints are fixed within each beat** (owner rule): 5 pub, 17 street, 45 park, 40 collision,
  2 hospital — no mid-beat climbing.
- Preview GIFs for shots 2–4 committed: `dev/captures/bozo-beats/shot2-stagger.gif`,
  `shot3-elephant.gif`, `shot4-collision.gif`.

### 2026-12-28 — retro:9 Bozo's Night Out (first draft)

- **New kind 9: Bozo's Night Out** — an original C64-style night out in the spirit of the 1984
  Taskset game, not a copy: our hero is **Reg**, not Bozo. True VIC-II palette appended after
  kind 8's block (no earlier kind's rows move), chunky sprites on the shared 320×200 framebuffer,
  the beer-mug meter up top (PLAYER 1, pint count, five rows of mugs that drain with the night),
  narration typed in the bottom bar. Five beats over 90 s: the pub with the winking fruit
  machine, the stagger home past Gibbo's Joint, the park with the pink elephant only Reg sees,
  the collision and its circling stars, the hospital bed under GET WELL SOON with the meter
  reset to 2. Loops at 90 s; normally scheduled (not signal-only like the alert family).
- Wiring: `RETRO_BOZO = 9`, `RETRO_KIND_COUNT` 10, explicit 90000 in `retro_kind_duration_ms()`,
  dispatch in `render_retro_gallery()`; `RETRO_GALLERY_KIND_COUNT` was already 10.
  `RETRO_NEW_KINDS` stays 9 (kind 9 is unreleased). French narration for all five beats in
  `fr.po`. Proof frames for every beat in `dev/captures/bozo-beats/`.

### 2026-12-28 — All fish kinds run the 60 s default; kelp roots into the bed

- **The 180 s exception is gone** (owner decision): `fish_kind_duration_ms()` returns 60 s for
  every kind. The Megapina hunt clock and the cucumber feeding loop play inside the minute like
  every other scene's narrative beat; the four "(180 s)" markers in §6c are removed.
- **Kelp holdfasts**: `fish_kelp_plant()` now draws a contact shadow, a gnarled root knob and
  five haptera fingers gripping into the sediment, and the California cucumber scene plants its
  two kelp bases 8 px below the floor line so they read as buried, not standing on top.

### 2026-12-28 — Megapina: darker water, a strike that plays across frames, elbows verified

- **Kind 20 goes ominous**: the water column sinks toward black with depth and a soft vignette
  closes the edges in; the downwelling pool, the far animal and the marine snow all dim. The
  animal hangs in a pool of almost-nothing instead of a lit tank.
- **The strike is no longer a one-frame jump**: the envelope ramps 37–40.5 s (was 38.5–40),
  the reach is tip-first (`f³`, the bend travels down the arm behind the tip), and the prey
  rides the same slow envelope — captured at the tips, then drawn up into the mantle 40.5–43 s
  as it fades. The settle runs to 47 s. Proof frames at 1 s steps in `dev/captures/megapina-dark/`.
- **Anatomy fact-checked against the sources** (Wikipedia *Bigfin squid*, anatomy + sightings):
  all ten appendages are identical and all hold the elbow — not just two. The outer arms now
  hold the joint wide and angular, the inner ones droop closer to vertical, matching the ROV
  footage posture. The two hunting arms (4/5) still do the strike.

### 2026-12-27 — The font lives in the binary; the bitmap tables retire to test oracle

- **The TTF is embedded**: `dev/font/tools/embed_cine_ttf.py` turns `assets/LSpaceCine5x7.ttf`
  into `src/cine_ttf_data.inc` (21 KB), and the retro face opens it with `TTF_OpenFontIO` — no
  runtime file search, no installed-file dependency, no missing-font fallback. `make` regenerates
  the header whenever the TTF is newer. The path resolver, `GLUQLO_CINE_FONT`/`GLUQLO_CINE_BITMAP`
  env switches, `CINE_FONT_PATH` define and the compiled tables are gone from the runtime.
- **The tables become the test oracle**: `dev/font/src/*.inc` are included only by
  `test_cine_ttf`, which compares all 121 glyphs of the embedded font against them in-process —
  the pixel-exactness guarantee moves from a per-frame runtime check to a build gate. The accent
  codepoint list stays in `retro_gallery.c` (cache slots); the test verifies it against the oracle.
- **Placement truth found**: `TTF_RenderGlyph_Blended` returns a full-cell surface with the glyph
  already at its cell position — surface row y IS cell row y. The earlier metric-offset math
  double-shifted low glyphs (c, m, .); direct copy fixed it. The off-grid ink guard stays: ink
  outside the 5×7 cell draws '?' instead of shifted rows. `draw_retro.sh`'s harness now calls
  `TTF_Init` like the real app (and `cine_select_face` checks `TTF_WasInit`).
- Verified: 121/121 glyphs byte-identical, all seven text scenes capture pixel-identical to the
  original bitmap renders, live French Batman bar shows "lundi 28 déc." with correct accents.

### 2026-12-27 — The retro scenes render from their TTF; Next names the next main scene

- **`LSpaceCine5x7.ttf` is now the live font.** `render_retro_gallery()` opens it once at 7 pt /
  72 dpi with `TTF_HINTING_NONE` — the pixel-exact recipe the font was generated for — and each
  glyph is rasterized once, thresholded at half alpha, and cached as the same `Uint8[7]` row bytes
  the compiled tables use. The whole text/wrap/typing pipeline runs unchanged; the `g` descender
  stays drawn by the two text bars (the TTF's baked tail row is not copied). Path search mirrors
  the clock fonts: `GLUQLO_CINE_FONT` env, next to the executable, `assets/`, cwd, then the installed
  `/usr/share/gluqlo/LSpaceCine5x7.ttf` (`CINE_FONT_PATH` define). Missing font or uninitialized
  SDL_ttf falls back to the tables; `GLUQLO_CINE_BITMAP=1` forces them. Verified three ways:
  `make test` now includes `test_cine_ttf` (121 glyphs byte-identical), all seven text-bearing retro
  kinds capture pixel-identical with the TTF vs the tables (English and French), and a live alert
  capture under Xvfb matches. `make uninstall` now removes the installed TTF too.
- **The Next box names the next main scene, never a battle.** `next_scheduled_event()` previously
  reported the soonest run of ANY effect, so `background_battle`, `battle_flyby`, `dogfight` and the
  other sky layers — short, frequent, layered over the scene — won the race about 44% of the time
  and hid the next takeover scene. It now uses the same `soonest_run_after()` walker as the
  Left/Right tour, so **Next is exactly the scene Right steps to**. New regression checks sweep an
  hour of schedule time: every answer is a takeover scene and agrees with `scene_step(+1)`.
  Verified live: Next said `world_jump in 67 s`, Right landed on world_jump.

### 2026-12-27 — Nine kinds keep their painted art; warning cleanup

- Kinds 3 (reef at night), 4 (jellyfish drift), 7 (tide pool), 10 (octopus den), 12 (vents),
  16 (turtle crossing), 17 (eel garden), 18 (ice dive) and 21 (Megapina ROV) return to their painted
  vector scenes by request — the per-pixel pass is no longer attempted for them. All nine verified
  pixel-identical to a fresh pre-overhaul build at two phases each. Their material compositions stay
  in `fish_photo.c` marked `[[maybe_unused]]`. The per-pixel renderer now covers 15 kinds.
- Fixed the `-Wdeprecated-enum-float-conversion` warnings: the kelp blade/plant and moray segment
  counts are `constexpr int` instead of anonymous enums, so float arithmetic no longer touches an
  enumeration type. The whole tree compiles warning-free with the flag explicitly enabled.

### 2026-12-27 — Fish overhaul: the documentary kinds go procedural

- The per-pixel material renderer expanded to every documentary kind (later trimmed back to 15 by
  request — see the entry above). New this pass: the anglerfish (5) with
  her 32 s hunt choreography intact (staged lanternfish approach, jaw snap, needle teeth, esca glow
  lighting her face and the snow), the wreck (14) rebuilt as one implicit hull surface with five
  strake bands, seams, rust, barnacles, portholes and the full superstructure in dark wet steel,
  both Megapina scenes (20/21) with gradient fin membranes and the ROV navigation HUD, and both sea
  cucumbers (23/24) with peristaltic body walls and working tentacle crowns.
- **The launch seed is live**: `-seed` now folds into every material hash, so cobbles, spots, grain
  and flora differ per seed while staying deterministic per (kind, phase, seed).
- **One cached streaming texture** replaces the create/destroy-per-frame pattern; it is keyed by
  renderer and raster size so the offscreen harness and the live window never bleed into each other.
- The wreck's palette was darkened back toward the original murk after a side-by-side capture review
  showed the first pass too bright.
- Fixed two stale menu tests that predated this pass: the row walk to *Play all kinds* now steps
  five rows (Custom timing joined the menu), and typed time/pause in the test enables the
  custom-timing toggle. `make test` fully green; both metadata generators pass `--check`.

### 2026-12-27 — Left/Right navigate forced effect lists

- `scene_step()` now follows the active `-effect` list instead of incorrectly jumping into the normal
  schedule. Right advances and Left goes back through the actual list order, including deterministic
  shuffle orders and pass boundaries; playback starts at the selected item's beginning. Signal alerts
  still block the tour. Focused tests cover unshuffled and shuffled forward/backward stepping and wraps.

### 2026-12-27 — Fish scenes: the procedural material renderer expands

- The per-pixel material renderer introduced for the salmon run and reef squid now covers kinds 0–4,
  6–13 and 15–19. (Kind 14 kept its dedicated wreck renderer at this point; a later pass the same
  day rebuilt the wreck procedurally — see the overhaul entry above.) New compositions cover the
  kelp forest, bait ball, barracuda pack, night moray,
  jellyfish, sharks, tide pool, whale fall, octopus, vents, Sargassum, plankton, turtle, eel garden,
  ice-diving seal and trench snailfish.
- The shared implicit-surface fish renderer has distinct salmonid, silver-shoaler, barracuda, tuna,
  shark and reef-fish profiles, colouration, markings and fin geometry. Sharks have a pointed snout,
  triangular fins and an asymmetric caudal tail; barracuda have elongated jaws and vertical barring;
  tuna have crescent tails and finlets. Overlapping, species-coloured peduncles keep every tail root
  attached, and the barracuda striker no longer changes body length while turning.
- Kelp uses curved stipes, twisting tapered blades and gas bladders in both kelp scenes. The moray,
  moon jellies, Sargassum rafts, plankton flashes and reef silhouette, and the spotted ice-diving seal
  all use scene-specific anatomy rather than generic ovals or straight appendages.
- Scene geometry remains calibrated to the original 100k-pixel composition but is rasterized into a
  bounded roughly 280k-pixel streaming texture for finer contours. Geometry units compensate for the
  higher resolution so framing is preserved at every aspect ratio. Unsupported kinds and texture-
  allocation failures still use the original procedural renderer.

### 2026-12-26 — Detail pockets: the last line art, painted

- **Reef at night**: coral lobes get soft gradient sheens and base occlusion; brain-coral grooves
  are relief (dark valley + lit upper lip) instead of ink lines; staghorn branches are tapered
  lit cylinders with softly glowing growing tips; the anemone is a lit column with tapered
  tentacles and glowing tips.
- **Moon pines**: gradient-lit tiers (moonlit edge fading into the dark mass) with soft bough
  shadows and a lit trunk sliver.
- **Harvest wheat**: the field is a gradient body — moonlit gold at the horizon sinking to dark
  earth — with lit row crests, furrow shadows and static grain.
- **Abbey ruin**: piers are gradient stone lit on the moonward face, the arch limbs carry a
  moonlit inner rim, and the masonry reads as relief (dark mortar + lit stone lip + staggered
  vertical joints).
- **Frozen lake**: one gradient quad, no bands.

### 2026-12-26 — Moon scenes: the photographic pass

- The night sky, the sea and the ridge silhouettes are now single vertex-gradient surfaces —
  no banding at any window size. The moon's halo is a true radial gradient fan instead of
  stacked circles, and the sea's moon-path sheen is one widening gradient trapezoid.
- Ridges render as smooth quad-strips with a moonlit crest fading into darkness below.
- A photographic post-grade (`moon_photo_grade()`) goes over every kind: atmospheric cooling
  toward the horizon, a soft night-lens vignette in the corners, and fine static film grain —
  one camera, one night, matching the fish gallery's grade.

### 2026-12-26 — Fish detail: fins, scales, faces

- **Real fins**: the generic fish's tail, dorsal, anal and pectoral fins are now translucent
  membranes with bony rays and lit leading edges, plus a small pelvic pair. Detail gates by size
  so distant fish stay clean.
- **Skin and face**: staggered scale rows on big fish, a curved gill plate with its slit, a mouth
  with a lip hint, a nostril, and a layered wet eye (silver iris ring, black pupil, twin speculars).
- **Shark**: the snout is part of the gradient torso strip now (one continuous surface, no seam);
  a leftover flat silhouette pass that darkened the body was removed. Dorsal, caudal and pectoral
  rays, a lateral line, nostril and wet eye added.
- **Tuna**: dorsal rays with a lit edge, mouth, nostril and the same layered eye.

### 2026-12-26 — Fish scenes: from line art toward the photographic

- **Painted sediment**: `floor_undulate()` rebuilt — one smooth quad-strip silhouette (3 px
  stations, no jagged steps), vertex-gradient shading from the lit crest through the base colour
  into darkness, a soft crest highlight band, deterministic grain, pebbles with lit tops and low
  dune shadows. Every scene with a sea floor upgrades at once.
- **Kelp as lit straps**: `kelp()` is now a three-column gradient quad-strip (lit edge / base /
  shaded edge) with two-tone filled blades and a lit midrib — no more thick-line strokes.
- **Boulders as lit rock**: contact shadow on the sediment, broad soft crown sheen, gradient
  occlusion at the base and in the creases, mineral speckle. The hard crown ellipse and seam line
  are gone. New `soft_ellipse()` helper (elliptical gradient patch) powers the soft shading.
- **One camera, one water**: a photographic post-grade (`photo_grade()`) over every kind — cool
  depth absorption (warm light dies first), a soft lens vignette in the corners, and fine static
  film grain to break up digital flatness.

### 2026-12-26 — Barracuda striker holds station

- The kind 2 striker no longer flies off the screen after its lunge. It brakes on screen, turns
  edge-on (foreshortened, never mirroring in place), and glides back to its station with the pack.
  The old exit-right / re-enter-left loop is gone — the whole hunt now plays out inside the frame.

### 2026-12-26 — Fish graphics pass: shading and lighting

- **Smooth gradients everywhere**: the water column and the depth fog are now single vertex-colour
  quads interpolated per pixel — the old 48-band water and two-box fog showed visible steps on tall
  frames. God rays gained soft side edges (transparent-edge, bright-core, transparent-edge strips)
  so they read as scattered light, not painted stripes; the surface shimmer now pools a real
  gradient of light beneath the line.
- **Gradient-shaded bodies**: `fish()`, `shark()` and `tuna()` torsos were rebuilt from stacked
  ellipse slices into single smooth quad-strips (the sea-cucumber technique) with four colour rows
  per station — dark back, flank, pale belly, closing back to dark at the ventral edge — so the
  countershading is a true vertical gradient with no scalloped "coins". The shark's strip tapers
  past the last station to a near-point tail root.
- **Rim light and specular**: generic fish get a cool dorsal rim polyline (brightest mid-body) and
  a small shoulder specular patch; the shark and tuna get dorsal rims too. Far silhouettes skip
  the rim so depth still reads.
- **The five flat-lit scenes got light**: octopus den (dusk shimmer + faint shafts), squid hunt
  (the faintest moon shafts), plankton bloom (one wide cold shaft), eel garden (bright day:
  shimmer, shafts and a caustic net on the sand), trench (a barely-there cold ambient from above —
  no sun ever reaches hadal water, but it is no longer flat black paint).
- **Caustics beyond the tide pool**: the living caustic net now also dances on the kelp forest
  floor (green-gold), the eel garden sand, and the tropical cucumber flat (strong, white sand).

### 2026-12-26 — Fish realism pass: the parked list, finished

- **Tuna rear-flex**: the attack tuna (kind 1) now swims thunniform like the shark — a travelling
  wave in the rear third, torso slices and yellow finlets riding it, lunate tail pitching on its
  own lagged joint. The old rigid flag-flap tail is gone.
- **Sardine ball reworked** (kind 1): the rigid uniform disc spin is replaced by sheared lanes —
  inner fish wheel faster than the rim — on the lazy constant-cruise glide clocks, each fish with
  its own beat and wobble. The shoal churns; it no longer rotates as one solid object.
- **Squid swim mantle-first** (kind 11): the pointed mantle tip and lateral fins lead, the gold
  eye sits at the head behind them, arms and feeding tentacles stream behind on the jet, and the
  wake trails off the arms. Previously they travelled arms-first.
- **Octopus web** (kind 10): a translucent skirt now sags between neighbouring arms near the
  body, sharing the arms' own centreline maths so it always meets them exactly.
- **Wreck murk** (kind 14): a green-grey veil over the whole scene, drifting silt banks low
  around the hull, a soft edge vignette, heavier bottom fog and particulate — dirty water.
- **Kind 22 characters redrawn** to the approved designs: Dave is a big jolly diver (belly-first,
  double chin, grin, mask pushed up, stubby kicking legs); Bancho is a wiry buff black man in
  chef whites and red bandana rising out of the maki roll, knife arm and all; Duff is no longer
  a dolphin but the gun mechanic — same heavy build, orange jumpsuit, tool belt, red cap,
  moustache, wrench in hand — swimming the same joyful loop.

### 2026-12-26 — The moon gallery: twelve honest lunar studies

- **New takeover effect `moon`** (`src/moon_gallery.c`, [section 6d](#6d-moon-scenes)): twelve
  whole-screen night scenes on a 300 s cycle, the moon as subject — full moon over a still sea,
  the synodic phase cycle, harvest moon over wheat, torn cloud banks with silver linings,
  earthshine with Venus, a supermoon over a city, the wolf moon (a wolf howls on a 26 s clock),
  a total lunar eclipse with copper totality and an ozone fringe, a moonrise time-lapse, a tide
  that answers the moon, bats over a ruined abbey, and a cold moon over a frozen lake. Most kinds
  run 60 s; the phase cycle and the eclipse run 150 s (`moon_kind_duration_ms()`).
- **The moon is phase-correct**: the terminator is a true ellipse, the maria sit where the real
  near side puts them, craters catch lit rims, Tycho throws rays, the limb darkens, a slow
  libration slides the face, and earthshine keeps the dark side readable. Honest slow motion
  throughout — nothing cute, nothing teleports; moving things enter and leave off the edges.
- **The sky stands down** exactly as it does for the fish water: birds hide, weather, sun, stars,
  battles and foreground particles dim with the scene's own fade (`moon_event_fade()`).
- Wired like the other galleries: `MOON_START` after the fish in the scheduled kind space,
  `-effect moon:N`, `-info moon`, `-new` currently `moon:0-11`, offscreen harness
  `dev/tools/draw_moon.sh` with captures in `dev/captures/moon/`. The `fish` row was restored to
  the section 4 schedule table (it had been missing).

### 2026-12-24 — v1.2.5 "Pre Fish Retoodling": French polish before the fish pass

- **Release v1.2.5 "Pre Fish Retoodling"** caps the pre-fish state of the branch: the complete
  French UI, the AM/PM default clock, the Custom time/pause toggle, and a Joker Money panel
  that types every word of its narration in both languages.
- **Retro date readouts are UTF-8 aware**: the Batman panel and the RPG bar drew dates
  byte-by-byte, so French accents came out as `??` ("jeudi" fine, "déc." broken). Both now
  decode codepoints and draw through the accent glyphs; the full weekday is prioritized,
  dropping the month before abbreviating the day if space runs out.
- **Joker Money narration never truncates**: the panel wraps over four lines (was three,
  which silently dropped the tail of longer beats — the French ones run longer), the fourth
  line wraps short of the date so nothing overlaps, and the leading tightened to 10 px.
  All five beats verified on screen in French and English.

### 2026-12-24 — AM/PM is the default clock; Custom time/pause toggle

- **12-hour AM/PM is now the default** (`twentyfourh = false`): midnight reads "12 AM", not "0".
  `-24h` opts into the 24-hour clock; `-ampm` remains as the explicit default form. Help text,
  man page, shell completions, `fr.po` and the docs updated to match. The menu's AM/PM toggle
  starts on.
- **Custom time/pause toggle** in the menu, under the Time box (off by default). Before, Apply
  silently kept using whatever was in the Pause/Time boxes, so a list once played with a short
  Time kept cutting every later scene. Now: off = Apply and Play use each scene's default length
  and the standard 4 s pause (the boxes display **4** / **default**); on = the boxes are used.
  Editing or stepping a box flips it on automatically; flipping it off preserves the typed
  values. `-pause`/`-time` at launch start with it on. French: *Temps/pause personnalisés*.
- **French Batman preview** in the overview: `assets/preview_batman_fr.png` — the Joker Money
  parade with the date in French and the Ocean-style Batman UI.

### 2026-12-24 — i18n: the UI learns French; the retro font gets accents and a TTF

- **All English UI text decoupled** into a Qt-style i18n layer (no Qt, no gettext runtime): every
  menu label, help line, error, info-overlay string and retro-scene narration goes through
  `i18n()` with the English text as the key (`src/i18n.c/h`, a built-in `.mo` reader).
  171 call sites across `menu.c`, `gluqlo.c`, `effect_info.c`, `retro_gallery.c`.
- **French ships complete**: 181 strings in `translations/fr.po` (Montréal register — *tu*,
  dropped *ne*, "habit mauve", gritty Gotham, classy UI). English stays the built-in fallback.
  Locale from `LC_ALL`/`LC_MESSAGES`/`LANGUAGE`/`LANG`; new `-lang LANG` flag and `GLUQLO_LANG`
  override; `GLUQLO_LOCALEDIR` for custom catalogue locations. Verified on Arch and Raspberry Pi.
- **Lookup fixed for real-world launches**: catalogues are now found next to the executable, not
  only relative to the working directory (the old code silently stayed English when launched
  from elsewhere); a requested language with no catalogue warns instead of failing silently.
- **Builds without gettext**: the compiled `.mo` files are committed; `make` uses them as-is when
  `msgfmt` is absent (restoring from git if deleted), and `make clean` no longer removes them.
  Only editing a `.po` requires installing gettext.
- **Retro 5×7 font: 26 accent glyphs** (é è ê ë à â ç î ï ô û ù ü, caps, Œ/œ, « ») appended without
  moving any existing glyph; UTF-8 decoding lets accents type and wrap as single characters in
  all three retro text bars. The `g` descender stays fixed.
- **The face ships as a TrueType font**: `assets/LSpaceCine5x7.ttf` ("L-Space Cine 5x7"),
  generated pixel-exact from the bitmap tables by `dev/tools/gen_cine_ttf.py`, credit and MIT
  license in the name table. The scenes still render the bitmap directly (crisp pixels); the
  TTF is the standalone, installable artifact.
- French preview captures: `dev/captures/batman_fr.png`, `alert_fr.png`, TTF proofs.

### 2026-12-23 — v1.2.4 "Clockwork Jollo": the alarm learns manners

- **Release v1.2.4 "Clockwork Jollo"** ships the intruder-alert family with timed stages
  (red 3 min → yellow 3 min → schedule; yellow alone 3 min), signal-only alert kinds,
  pure-red / true-yellow alert palettes with per-level room tints, keyboard shortcuts for
  every menu toggle with on-screen key hints, and the Left/Right scene tour that steps
  whole takeover scenes. The `-unreleased` markers moved up to the shipped counts
  (`RETRO_NEW_KINDS` = 9, `FISH_NEW_KINDS` restored to 23 — the glide rework ships).
- Supersedes the tagless v1.2.3 "Intruder Alert" build: the indefinite latch it shipped
  with is gone — alerts now expire on their own unless re-triggered, exactly as asked.

### 2026-12-23 — Truer alert colours; the scene tour steps whole scenes

- **The red alert is redder and the lower-level alert is now YELLOW, not orange** (user: the red
  read orange on one screen, and the yellow should be more yellow). Red roles moved to pure red
  (main 216,16,24; hi 255,48,48; the old hi 255,84,64 and beam 255,150,120 were the orange cast).
  The lower-level roles moved from orange to true yellow (232,184,20 / 255,224,64), and the
  yellow levels got their OWN room tint — background, grid, panel and steel were shared
  red-tinted roles, which washed the yellow scene orange. `IaScheme` now carries
  bg/bg_low/grid/panel/steel per level; five yellow room roles appended (`CP_ALERT_Y*`).
  Kinds 6/7 are documented as "yellow".
- **Crimson pass** (user: the screen still read orange): reds pushed to ZERO green with a touch
  of blue (main 224,0,16; hi 255,24,40; beam 255,56,72; dim 136,4,16) — a warm-shifting display
  can only push that toward magenta, never orange. And every amber accent in the alert (WARNING
  headline, LOCKDOWN countdown, radar core, ALL HANDS line) now uses the scheme highlight, so
  the red alert contains no orange pixels at all. `CP_ALERT_AMBER` stays as an unused palette
  slot so no indices move.
- **The scene tour steps whole scenes, not layers** (user: going back "isn't working great…
  multiple scenes going for one thing"). Only GROUP_TAKEOVER effects count as scenes now —
  sky events, battles and foreground particles layer over a scene and used to win the
  "latest start" search, so Left landed on a 4-second blip inside the same main scene.
  Back also skips the scene already on screen: it searches from that scene's start
  (`active_takeover_start`), so Left always reaches a different scene and Right after Left
  returns to where you were. Probe checks added (mid-scene Left skips the current scene).

### 2026-12-23 — Keyboard shortcuts for every toggle, key hints, and the scene tour

- **Every menu toggle has a direct key now**, shown as a `[key]` hint on its row and applying
  immediately (no Apply needed): s shuffle, f fullscreen, a AM/PM, z leading zero, l flip,
  c clock, t date — joining the existing i / d / q info keys. The same letters work on the
  clock with the menu closed. Action keys in the menu: p play selected, k play all, e play
  list, n normal scheduled mode, b previous scene, g next scene. Toggle buttons read
  `ON [S]` / `OFF [S]`; the header line explains the hints.
- **Left / Right step through scenes** (user: "left and right were supposed to go back or
  forward a scene"). On the clock they jump scene time to the previous / next scheduled run
  (`scene_step()` in scene_core, walking the same pure slot schedule the info overlay's Next
  box uses), so the scene plays from its start with normal fades and stepping again continues
  from there. The tour never lands on an intruder alert and never interrupts one. In the menu
  Left/Right keep their value-editing role; the new **Previous scene** / **Next scene** rows
  (b / g) do the tour there and close the menu so the scene plays.
- Menu toggle keys apply through the same state copy as Apply settings (value fields still
  wait for Apply); fullscreen reuses the validated apply path. Probe: alert_probe.cpp now
  also checks the tour (forward/backward consistency, 200 steps never hit an alert kind,
  blocked during a signal alert).

### 2026-12-23 — Alerts are timed and signal-only: red → orange → schedule

- **The indefinite latch is gone.** A signal alert now runs in timed three-minute stages on the
  raw SDL tick clock (`ALERT_STAGE_MS`, `alert_hold_tick()` in scene_core): SIGUSR1 shows the red
  alert (retro:5) for 3 minutes, steps down to the orange alert (retro:6) for 3 more minutes,
  then releases; SIGUSR2 shows orange for 3 minutes and releases straight back. Release restores
  the exact scene time that was showing before the signal, so the schedule resumes where it left
  off. Another signal restarts the whole sequence from t=0 (orange can escalate back to red);
  a menu play or reset still releases early. Full strength, no fades, clock cards stay — unchanged.
- **Alert kinds 5–8 are never part of the normal schedule.** `retro_accept` rejects them outright,
  so their slots stay genuinely empty and block nothing; only a signal or an explicit menu play /
  `-effect` item shows them (a played run keeps its 180 s length). Verified by a 4000-slot sweep
  in `dev/tools/alert_probe.cpp`: kinds 0–4 still scheduled, zero alert hits.
- **Forced sequences animate every timer tick.** The main loop now renders a frame every
  `AMBIENT_FRAME_INTERVAL` while any `-effect` sequence is active (not just the alert), so stage
  boundaries land within ~0.1 s and `-effect` playback is smooth instead of one frame per minute.
- Shared kind constants (`RETRO_INTRUDERS_ALERT_KIND`/`ORANGE`/`CRITICAL`) moved to gluqlo.h;
  the latch window now reports its real 180 s stage duration/progress to the info overlay.
  Probe: `bash dev/tools/alert_probe.sh` (~9 min, headless, log in dev/logs/alert_probe.txt).

### 2026-12-22 — v1.2.3 "Intruder Alert": the alarm goes live

- **The intruder-alert family ships**: `retro:5` red INTRUDERS DETECTED, `retro:6` orange
  INTRUDER ALERT (0.65× tempo), `retro:7` orange phase-offset for multi-screen installs,
  `retro:8` red critical (1.5× tempo). Dead serious — a real burglar deterrent, no gags,
  no narration; the console message is just the alert itself.
- **SIGUSR1 = red, SIGUSR2 = orange**, from any machine:
  `ssh you@clockbox 'pkill -USR1 -x gluqlo'`. The alert **latches indefinitely at full
  strength** (`hold_event()` in scene_core): no fade-in, no duration, no pause, no fade-out,
  queue cleared — nothing else shows until the user plays something else or resets to the
  schedule from the menu. The info overlay hides; the clock cards stay.
- **No theatrical beams**: the klaxon domes flash with rotating hot spots and tight dithered
  glows instead of the Batman-style sweeping spotlights — this is an emergency, not a premiere.
- Scheduled (non-signal) runs of kinds 5–8 last 3 minutes; the 50 s script loops inside.
- The orange sunset wash is suppressed while any alert shows; all other sky effects keep
  running over it. Palette raised to 160 entries; counts to 9.

### 2026-12-22 — Alert levels: retro:6–8, two-level signals, sunset suppression

- **Three more intruder-alert kinds, all dead serious** (user direction: this is a real burglar
  deterrent, no gags, no narration). The console message is just the alert itself — the flowery
  per-beat status sentences are gone. `retro:6` orange INTRUDER ALERT at 0.65× tempo (lower
  level), `retro:7` the same orange alert half a sweep out of phase (multi-screen installs never
  flash in lockstep), `retro:8` red INTRUDER ALERT at 1.5× tempo (critical). One shared renderer
  (`draw_retro_intruders_level`) with an `IaScheme` colour struct; kind 5 unchanged in behaviour.
- **SIGUSR2 now fires the orange alert** (`retro:6`); SIGUSR1 stays red (`retro:5`) — a two-level
  remote trigger to wire into a security system. The handler records which signal arrived and
  the event carries the kind.
- **The orange sunset wash is suppressed while any alert kind shows** (`retro_alert_fade()`
  scales down the backdrop's warm blend, warmth and sunshine tint alpha). All other sky effects
  keep running over the alert, like the other recent full-screen scenes.
- Palette raised to 160 entries; four orange roles appended (`CP_ALERT_ORANGE*`).
  `RETRO_KIND_COUNT` / `RETRO_GALLERY_KIND_COUNT` go to 9; three 50 s duration entries.

### 2026-12-22 — retro:5 Intruders Detected (the red alert)

- **New retro kind 5: Intruders Detected**, appended so no kind number moves. A 50 s attention-grabbing
  red alert on the shared 320×200 framebuffer: counter-rotating klaxon beacons with sweeping dithered
  beams, a full-screen red pulse, crawling hazard tape, a radar sweep tracking three intruder blips
  closing on the core, and a hard-flashing 2× INTRUDERS DETECTED headline with a chasing underline.
- **Its own console UI**: red double frame, SECURITY wordmark, filling THREAT bar, P/S/C status lamps,
  amber LOCKDOWN countdown (flashes white under five seconds), status lines typed in bright red with a
  blinking cursor. Five beats over 50 s; everything on screen moves or flashes.
- Ten new palette roles appended after kind 4's block (`CP_ALERT_*`), filling the 128-entry palette
  exactly. `RETRO_KIND_COUNT` / `RETRO_GALLERY_KIND_COUNT` go to 6; `retro_kind_duration_ms` gains a
  50 s entry. `RETRO_NEW_KINDS` (5) means `-unreleased` now plays `retro:5`; `-new` plays `retro:5`.
- **SIGUSR1 fires the alert on a running clock**, for real intruders: from any machine on the
  network, `ssh you@clockbox 'pkill -USR1 -x gluqlo'` switches the screen to `retro:5` within
  ~0.1 s, from t=0, repeating until the menu plays something else or resets to the schedule.
  The handler only sets a flag; the clock timer forwards it as an SDL event and the main loop
  starts the one-item sequence like a menu Play (closing the menu if open). Verified live under
  Xvfb: normal clock → signal → full red alert (`dev/captures/alert/before_signal.png` /
  `after_signal.png`).

### 2026-12-22 — v1.2.2g: fish glide motion

- **Lazy glide for the kelp-forest residents.** New `glide_distance`/`glide_beat`/`glide_lane`
  helpers: a constant cruise plus a bounded two-sine position wobble (velocity stays in
  0.7–1.3× base, never stalls, reverses or jumps), replacing the burst-and-coast surge that read
  as jumpy. The far and near schools and the kelp bass glide; the bass rounds each end with an
  eased pitch dip at constant size (no shrink/grow). Rockfish keep their hover. Modelled on the
  user's old `fishbounce.html` (saved in `dev/reference/`); fish swim through the edges, not bounce.
- **Travelling-wave `fish()` and thunniform `shark()` finished** (ported from android): the rear
  third flexes into a jointed tail; `FFIN` macro fixes the nested-macro compile error.
- **Harness previews now write to `dev/kindtest/`** instead of `/tmp`, so captures are visible and
  committed. Safety tag `pre-fish-js-port` marks the state before the glide port.
- Other fish scenes still use the older motion; the glide propagates to them in a later pass.

### 2026-12-21 — Menu toggles: Info descriptions / Info next event

- **Two new menu toggles after Info**: **Info descriptions** (the overlay's kind descriptions,
  previously keyboard-only via **d**) and **Info next event** (the next-queued-event field,
  previously **q** only). Same pattern as Clock/Date: `MenuState.info_desc`/`info_next`,
  applied with the other settings on Apply/Play, defaults on, and the **d**/**q** keys stay
  in sync with the menu state both ways. Ported from the android branch (v1.2.2f), where
  touch users had no way to reach the keyboard-only switches.
- Verified: full desktop build; `test_effect_info`, `gen_effect_info.py --check`,
  `test_diagnostics.py`, `test_fling_physics` all pass; an offscreen click/keyboard smoke
  test finds both rows and flips them by click and Enter.

### 2026-12-21 — v1.2.2 "Batman Worked on the Fish"

- **New retro kind 4: Joker Money** — the Batman '89 parade scene: Gotham night, the Bat-Signal,
  the Dark Knight on the ledge, and money raining from the sky with the Joker's grinning face on
  every bill, on an Ocean-style BATMAN panel (see the entries below for the full description).
- **demoscene:40 is the Copper twister**, replacing the meteor shower in place — kind numbers are
  permanent, improvements replace a scene at its own index.
- **The info overlay shows the next queued event**, decided ahead of time by the schedule, with a
  countdown; **q** toggles it, quit moved to **Esc**/**x**.
- **`-unreleased` is strict**: unreleased kinds only, or an error on a released copy. After this
  release the markers moved up to the shipped counts (`RETRO_NEW_KINDS` = 5), so the flag exits
  with "nothing new since the last release" until new kinds land.

### 2026-12-21 — retro:4 Joker Money (Batman '89); -new updated

- **New retro kind 4: Joker Money**, appended so no kind number moves. The Batman parade scene as
  pixel art on the shared 320×200 framebuffer: Gotham night skyline, searchlights, the Bat-Signal
  switching on as the money starts, the Dark Knight watching from a rooftop ledge (and gone for the
  last beat), 110 fluttering banknotes each carrying the Joker's grinning face, a grabbing crowd,
  litter piling up, and the purple-and-gold parade float with the ten-foot grin rolling in.
- **Its own UI**, modelled on Ocean's Batman: The Movie (Amiga, 1989) — black panel, double cyan
  frame, BATMAN wordmark, climbing yellow SCORE, three Joker-head lives, B/G/M gadget slots, date in
  dim cyan, narration typed in white. Deliberately NOT the Faery Tale parchment bar: different
  franchise, different interface.
- `RETRO_NEW_KINDS` (4) means `-unreleased` now plays `retro:4`; `-new` plays `demoscene:40,retro:4`.

### 2026-12-21 — Next queued event in the info overlay; q toggles it; strict -unreleased

- **The info overlay gains a Next box.** `next_scheduled_event()` walks the schedule forward from
  now — every slot's outcome is a pure function of its slot number, so the next run is decided ahead
  of time — and reports the soonest future run with its kind name and a countdown (seconds under
  90 s, minutes above). Gated and priority-blocked slots are skipped, so the prediction matches what
  actually plays. In a forced `-effect` list it names the next item of the list instead. The box is
  green-tinted, follows the **d** descriptions toggle, and **q** shows/hides it
  (`-no-info-next`/`-info-next` on the command line; shown by default).
- **q no longer quits.** Quit is now **Esc** or **x**; **q** toggles the Next field.
- **`-unreleased` is strict.** It plays only the kind ranges added since the last release; on a
  released copy with nothing new it exits with status 1 and an error saying so — it never falls
  back to released content. A `RETRO_NEW_KINDS` marker joins the sky/hill/fish markers so new retro
  scenes are picked up automatically.

### 2026-12-21 — Copper twister replaces the meteor shower; kind numbers made permanent

- **`demoscene:40` is now the Copper twister**, an oldschool Amiga rotating column: each scanline is a
  horizontal slice of a square bar turning about a vertical axis, the four faces carry flat copper-shaded
  palettes (gold, red, blue, teal) with a bright glint down each face, the twist travels up the screen and
  the axis sways in a slow sine like a copper-list wobble. It replaces the meteor shower *in place* — the
  kind number, count and dispatch are unchanged.
- **Kind numbers are permanent** (new rule in [section 5](#5-demoscene) and
  [section 13](#13-development)): a kind index is never renumbered, reordered or removed; improvements
  replace a scene's drawing code at the same index, and new scenes append at the end of their band.
  This applies to every effect. `hill_event:300` stays the stair walker and `stair_walk` stays its own
  timed effect.
- Fixed the stale line-art gallery count in the development notes (24 → 26).

### 2026-12-21 — v1.2.1 "Bancho, David and Duff"

- **Every fish scene rebuilt as a little documentary.** Each kind now has a focal animal with real
  behaviour, supporting life, undulating terrain and a looping narrative beat: the kelp bass patrols in
  bursts and the forest freezes when a shadow passes; the bait ball flash-expands around a cutting tuna;
  the moray emerges, strikes and retreats on a 36 s clock; the anglerfish is a whole scene — a female
  *Melanocetus* whose esca lights her own face while a lanternfish approaches in stages and is taken;
  the octopus touches a boulder, recoils, flushes dark and jets; the tide pool is a whole shallow world
  with a surge every 24 s; the eel garden ducks in a travelling wave under a ray's shadow. New shared
  behaviour helpers: burst-and-coast swimming (`swim_effort`/`swim_distance`/`swim_beat`), hesitant
  hovering (`hover_dart`), edge-on turns instead of mirroring (`turn_face`), squid jetting (`squid_jet`),
  undulating floors (`floor_h`/`floor_undulate`) and soft light pools (`soft_glow`).
- **Kind 20 Megapina now hunts, and runs 180 s.** A prey fish drifts into the arm curtain, the arms part,
  two whips close on it, the mantle flushes, then stillness returns. Per-kind durations arrive with
  `fish_kind_duration_ms()` (the two Megapina scenes run 180 s; the rest keep 60 s).
- **New kind 21: Megapina, ROV view (180 s)** — the same hunt through a deep-sea rover's camera: lamp-lit
  animal, snow blowing past the lens, and a navigation display overlaid in a tiny 3×5 bitmap font —
  depth, heading, temperature, altitude, a compass tape, corner brackets on the animal, REC dot and
  timecode, like the real footage.
- **New kind 22: Bancho, David and Duff** — the one deliberately whimsical scene: a Blue Hole day trip
  where Dave the Diver paddles the reef with his harpoon, Bancho drifts by in a giant sushi roll slicing
  as he goes, and Duff the dolphin loops around them both. Bubbles, sparkles, a paper boat and a little
  sushi rain. `FISH_GALLERY_KIND_COUNT` = 23; `-unreleased` plays `fish:20-`.
- **Menu parity on the command line.** Every menu setting now has a launch option, including the
  positive/default forms: `-window`, `-flip`, `-ampm`, `-noleadingzero`, `-clock`, `-date`, `-hide-info`,
  `-noshuffle`, `-seed random`. `-pause`/`-time`/`-shuffle` are accepted without `-effect` (inert until a
  sequence plays, like the menu); `-time 0` means the normal duration.
- **New `-info NAME[:KIND]`** prints an effect's kind names and descriptions on the terminal and exits —
  the menu's kind detail without opening the menu. **`-no-info-desc`** starts the `-show-info` overlay
  without the descriptions; the **i** key toggles the overlay at any time and the **d** key toggles the
  descriptions.
- **Private `-new` flag** (absent from `-help`, documented in [section 2](#2-building-installing-and-running)): a curated
  reel of the effects touched in the last day of work, updated by hand in `src/gluqlo.c` — currently the
  whole fish family.
- The ROV HUD glyphs are drawn as scaled rects, not single pixels, so the display stays legible at any
  resolution.
- After the release the `-unreleased` markers were moved up to the shipped counts (`FISH_NEW_KINDS` = 23);
  with everything shipped the flag exits with "nothing new since the last release".

### 2026-12-21 — Fish art pass, weather suppression, Megapina

- **The sky stands down during fish scenes.** New `fish_event_fade()` (the scheduler's 0..1 fade) drives a
  `sky_visibility` factor in `render_backdrop()`: weather (aurora, fog, lightning), sun, stars, autumn leaves,
  cherry blossoms, rain, snow and the warm sunset overlay all dim with the water's fade and ease back as it
  fades out. Sky battles, flyby, dogfight and rare sky events stay off screen entirely while a fish scene
  shows, and the foreground drifting particles (`render_foreground_event`) fade with the sky too.
- **No more disappearing fish.** Every moving animal now enters and leaves off the screen edges: the salmon
  leaper, the barracuda striker, both hunting squid and the vent crab used to wrap mid-screen (a visible
  teleport every cycle); their paths now span −15%..115% of the width so the wrap is never in view.
- **Better fish.** The shared `fish()` sprite rotates as one body with pitch (the old one left the tail
  detached when the body pitched), with a dark back, pale belly, flank sheen, forked beating tail, dorsal,
  anal and pectoral fins, gill line and a dark eye with a glint. The shark is countershaded with gill slits,
  a second dorsal, anal fin, mouth line and eye.
- **More atmosphere.** New shared helpers: `depth_fog()` (the column sinks into darkness at the bottom) and
  `surface_shimmer()` (a wavering bright surface line). The salmon run gained a boulder riverbed, god rays,
  surface shimmer, red spawning flanks that ride the body axis, a bubble wake and eased leap spray.
- **Scene rebuilds.** The wreck is a real canted trawler (planked hull, rust waterline, deckhouse,
  wheelhouse, funnel, broken mast with slack rigging and a hanging net, torn stern plates, anchor on its
  chain, kelp, moonlight shaft) instead of an oval. The whale fall has a rostrum skull, individual vertebrae
  with neural spines, curved ribs, a bacterial mat and a submersible light shaft. The reef at night has
  moonlit brain-coral domes, staghorn branches, a sea fan and a patterned moray with a head and open jaw.
  The leatherback has a keeled teardrop carapace with pale spots, rear flippers and a proper head.
- **New kind 20: Megapina** — the bigfin squid (*Magnapinna*) hovering in the bathyal dark: huge rippling
  lateral fins, big calm eyes, and ten impossibly long arms that bend at sharp elbows and trail straight
  down into the black. `FISH_GALLERY_KIND_COUNT` = 21; `-unreleased` now plays `fish:20-`.
- New offscreen harness `dev/tools/draw_fish.sh` (like `draw_trees.sh`, dummy video driver, contact sheets).

### 2026-12-20 — v1.2.0 "Merry Fucking Christmas"

- **New effect family: `fish`.** Twenty whole-screen underwater scenes (`EFFECT_FISH`, `src/fish_gallery.c`),
  60 s each on a 300 s cycle, listed in [section 6c](#6c-fish-scenes). The cold, real ocean: kelp forest, sardine
  run, barracuda pack, reef at night with a moray, jellyfish drift, the abyssal anglerfish lure, a shark pass,
  tide pool, salmon run, whale fall, octopus den, squid hunt, hydrothermal vents, sargasso, a sunken wreck,
  bioluminescent plankton bloom, a leatherback crossing, an eel garden, an ice dive and the hadal trench. Built
  from shared helpers (banded water gradient, god rays, marine snow, kelp ribbons, beating fish and a long shark
  shape). The bird flocks hide while a fish scene shows (`fish_event_kind()`). Nothing cute.
- **Rare sky kinds 311–325** (326 total): Mezmor the Magician on a violet crescent, meteor shower, satellite
  train, paper dragon kite, lantern ferry, bell-star ring, ember caravan, frost comet, lantern jellyfish, a tree
  built plank by plank, whale song, storm kite, clockwork moons, dandelion clock, aurora loom.
- **Hill event kinds 311–320** (321 total): Mezmor's ridge stage with a dove of light, glassblower's hut, night
  apiary, observatory picnic, night bakery, lantern carousel, orchard watch, lantern regatta, sleeping stone
  giant, and a house planted as a seed that grows into a cottage on a trunk.
- **Private `-unreleased` flag** (undocumented): plays only the kinds added since the last release —
  `rare_sky:311-`, `hill_event:311-` and the whole `fish` family.
- Test assertions now derive kind counts from the constants instead of hardcoding them.
- After the release the `-unreleased` markers were moved up to the shipped counts
  (`RARE_SKY_NEW_KINDS`/`HILL_EVENT_NEW_KINDS` now equal the totals, `FISH_NEW_KINDS` = 20). Families with
  nothing new are left out of the list; with everything shipped the flag exits with
  "nothing new since the last release".
- **Release binaries built and published** (Linux, Windows, macOS arm64) via the new
  `repository_dispatch` path in [section 14](#14-build-release-and-repository-workflow) — the codespace token cannot
  `workflow_dispatch`, so the workflow gained a `release-build` dispatch event that names the release
  from `client_payload.tag`. Archives are in `downloads/v1.2.0/` and on the GitHub release.

### 2026-12-18

- **Trees effect.** A new effect type, `trees` (`EFFECT_TREES` in `scene_core.c`, `trees_accept`), with ten
  whole-screen tree scenes: five 2D (kinds 0–4, `src/trees_2d.c`) and five 3D (kinds 5–9, `src/trees_3d.c`), 60 s
  each on a 300 s cycle, listed in [section 6b](#6b-tree-scenes). The scenes were written by two subagents in
  parallel, one per file, and judged offscreen with the new `dev/tools/draw_trees.sh`; `test_kinds.sh trees 0 9`
  reports 10 ok through the real binary. The checkerboard and spectrum previews were replaced by 1920×1080
  captures of `trees:7` (4:35 PM) and `trees:0` (4:50 PM), taken the same way as the
  other previews (software renderer on Xvfb, `-seed 3`, `-ampm`, faked clock). The bird flocks are hidden while a trees scene shows (`trees_event_kind()`).

- **Command line cleanup and event lists.** `-effect` now takes a list: comma separated `NAME[:KINDS]` pieces
  where KINDS is `N`, `A-B` (ascending, A ≤ B, like print ranges), `A-` or `all`, a piece starting with a digit adds kinds to the
  effect before it, and a bare `NAME` means all its kinds (`-effect retro:0-3,hill_event:5,300-302`). The events
  are shown in order, each for its own length, with `-pause SECONDS` of nothing between them (default 4), and the
  list repeats; `-time SECONDS` cuts each event off early and squeezes its fades to fit; `-shuffle` reshuffles the
  list into a new random order on every pass (from `-seed` if given). This replaces `-sweep`
  and the single forced effect: `-effect NAME:KIND` is a list of one, so its timing is unchanged
  (`set_event_sequence()` in `scene_core.c`). `-noclock` hides the flip cards and `-nodate` the date. Removed as
  redundant: `-f` and `--fullscreen` (use `-root`), `--resolution` and `-sweep` (use `-effect NAME` with
  `-time`/`-pause`). `-w` and `-h` were removed in the same pass and then restored, since they are needed on their
  own. The `dev/tools` scripts that used `-w 1024 -h 768` now pass `-r 1024x768`, which does the same.
- **Preview.** `assets/preview_faery.png` was retaken from the real app at 1920×1080 (`retro:2`, the villager
  beat), showing the wider letter spacing and the narrower button grid and text panel.
- **New previews.** Four 1920×1080 captures from the real app (software renderer on Xvfb, `-seed 3`, `-ampm`,
  clock faked to 4:05, 4:20, 4:35 and 4:50 PM) replace the earlier crossroads, dendrite, Julia and battle ones:
  `preview_menger.png` (`demoscene:31`), `preview_kaleidoscope.png` (`demoscene:18`),
  `preview_checkerboard.png` (`demoscene:12`) and `preview_spectrum.png` (`demoscene:38`), shown first in the
  README and section 1.
- **Retro kind 3: The Crossroads Outside Elvenwood.** A new scripted scene in `src/retro_gallery.c`
  (`draw_retro_crossroads`), built on the same 320×200 indexed framebuffer, the same 5×7 UI bar and the same
  village props as kind 2, but turned sideways: the road lies across the screen as a band of fixed rows and the
  camera pans along it in world x, so the mud, cart ruts, stone edging and puddles stream past from the side
  instead of toward the viewer. Six beats over 90 s retell a rain-soaked evening at a crossroads — a hooded bandit
  asks a cloaked woman for anything worth taking, you come in and draw your sword, he flinches and
  he is gone into the treeline in three strides, she hands you a cracked pocket watch showing the current local time, then walks
  up the lane toward the lamp-lit roofs of Elvenwood while the camera pans with her. New sprites: the woman
  (seated/standing/offering/walking, with shaking hands and a distant silhouette), the hooded bandit on foot (standing/flinching/
  running, a pixel-map torso with line legs), a rotting horse carcass with exposed ribs lying in the field behind her, a dead birch, an overturned cart wheel,
  a cart wreck, an open satchel, the cracked watch (small and a large dial), a lantern, a leaning finger post and
  the distant village. New wet-evening palette roles appended after `CP_CAT` (rain, cloud, mud, puddle, cloak,
  leather, brass, birch, thicket, wet grass) so none of kind 2's rows move; `cine_palette` grew to 128. The
  scene is dusk from the first frame — a low cloud deck with a dying amber break, two-layer rain, and a wet sheen
  over the road — using dedicated muted `CP_WETGRASS` tones rather than Tambry's day-green. Shared edits:
  `cine_hero` takes a `sword_up` flag (the drawn-blade pose) and `cine_draw_text_bar` takes a `stats` string, both
  defaulted so kind 2 is unchanged. `RETRO_KIND_COUNT` / `RETRO_GALLERY_KIND_COUNT` go to 4 and
  `retro_kind_duration_ms` gains a 90 s entry. Like kind 2 it is a framed game screen, so the bird flocks
  (`backdrop.c`) and the date line (`clock_render.c`) are now suppressed for kinds 2 **and 3**
  (`retro_event_kind() >= 2`); the clock cards stay. Verified offscreen with `dev/tools/draw_retro.sh 3 3` at each
  beat and live under Xvfb; `test_kinds.sh retro 0 3` reports 4 ok, 0 failed, and kind 2 re-renders unchanged.

### 2026-12-17

- **Hills: a touch less brown.** After the revert, the ridges still read a little warm, so red was dropped a
  small amount on each layer — far 20→18, middle 20→15, near 9→6 (with the noise term trimmed to match) — while
  the green and blue channels stayed exactly as the bluer-sky pass set them. Green now leads red enough that the
  hills read dark forest green rather than brown, without the olive or grey-teal casts the larger changes
  produced.
- **Hills: greener experiment, reverted.** Tried raising the ridge layers to a forest green (first
  44/47/52-green tones, then 48/56/52) to get away from the brownish ridges. Both reads came out wrong —
  olive when blue trailed green, grey-teal when blue matched it — and the user preferred the previous shade,
  so `render_backdrop()` is back to the tones from the bluer-sky pass: far 20/37/80, middle 20/31/39,
  near 9/17/25. The red-sunset weather tint was never touched.
- **Night sky: bluer still, more striking.** A second pass on the night blue for the whole app. In
  `render_backdrop()` the base gradient now runs 2–13 / 8–40 / 44–126 (was 3–16 / 9–42 / 34–96), the nebula
  band 18–48 / 58–106 / 190–255 (was 22–58 / 62–112 / 168–236), the cloud band 60/98/196 (was 70/104/168) and
  the far ridge 20/37/80 (was 22/38/66). Blue is pushed harder and red pulled down a touch, with green held near
  40 so the result reads as a vivid sky blue rather than navy or violet. Measured on the `draw_backdrop.sh`
  sheet, the clear-sky average moved from (14, 34, 69) to about (21, 45, 95). The rare red sunset weather tint is
  untouched.
- **Night sky: more blue.** v1.1.5b made the default sky night blue, but it still read a little dull. The base
  gradient in `render_backdrop()` now carries more blue (34–96, was 24–76) with slightly less red at the top
  (3–16, was 3–18) and a touch more green (9–42, was 8–38) so the blue stays a sky colour rather than going
  navy; the nebula band is brighter and bluer (blue 168–236, was 150–214; red 22–58, green 62–112), and the
  cloud band follows (blue 168–204, was 152–186). Measured on the `draw_backdrop.sh` sheet, the clear-sky
  average moved from (15, 32, 58) to (14, 34, 69). Weather tints, including the rare red sunset, are untouched.
- **AI credits.** The overview now records how L-Space is built: directed and reviewed by tire-regroover, with
  the code written by AI coding agents — GitHub Copilot driving Claude, Gemini, GPT, DeepSeek, Qwen and Brave.
  The README credits carry the same list.
  - **Sweep semantics (reverted).** `-effect NAME[:KIND]` now runs the effect for its own default duration and
    rests a fixed 4 seconds before repeating. `-sweep SECONDS` is back to its earlier meaning: SECONDS is the
    time each kind is shown, stepping through the kinds in turn (the `sweep_window()` schedule was removed).
- **Retro effect.** A new effect type, `retro`, for whole-screen homages to classic games, with longer scenes than
  the other takeover effects. Kind 0 is The Faery Tale Adventure (MicroIllusions, 1987): a top-down island drawn in
  the Amiga's 32-colour palette with a day/night cycle, drifting clouds, a village, forests and mountains, and the
  hero walking a loop between them. Kind 1 is the Twilight Approach to Tambry: an oblique diamond-tile world
  filling the whole screen, with the hero walking toward the coastal town as the sun sets. (It first drew the
  game's dual-resolution split with a high-res interface bar — status line, inventory, compass, Talk/Look/Magic
  buttons — but the bar was removed the same day, leaving the world alone.) The scenes live in
  `src/retro_gallery.c`, wired as `EFFECT_RETRO` in `scene_core.c` with a `retro_accept` predicate, and are
  judged offscreen with `dev/tools/draw_retro.sh`.
- **Retro kind 2: instant horizon pop-in, no overlaps, more scenery.** The props no longer grow out of the
  horizon: each is hidden until its whole silhouette fits between the sky line and the bottom of the play area,
  then it appears fully formed in one frame, its body straddling the horizon line, and slides down toward the
  viewer (clip raised from the horizon to the sky line so a canopy can overlap the horizon and water band).
  Overlaps were eliminated structurally rather than by chance — trees stand in fixed outer screen lanes at a
  depth spacing greater than a tree's height, cottages in inner bands at a depth spacing greater than their
  height, and the two sides never share the road, so trees never touch trees, cottages never touch cottages, and
  buildings never collide with trees. Trees draw before cottages so a building hides the foliage behind it. The
  village grew from three cottages to fifteen spread along the whole route, with more trees on both verges. The
  hero no longer creeps at the start: the camera walks at one steady pace from the first frame, holds at the
  door only for the two dialogue beats, then moves on. The narration was rewritten to match what is on screen
  and the game's own opening — "Julian started the journey in his home village of Tambry. It was morning." —
  and the door cottage's depth was set so its front lands exactly on the hero's row, which fixes him and the
  villager standing on a roof during the dialogue. A follow-up raised the pop-in line above the sky band
  (`CINE_POP_Y = 8`, used for both the visibility gate and the clip) so props appear a little higher on the
  horizon, and stopped culling them at the play-area bottom: they now keep scrolling down behind a solid stone
  bar backdrop until they slide fully off the bottom of the screen, rather than vanishing partway down it.
- **Retro kind 2: a proper sword, and variety.** The hero's blade had been a single pixel wide and read as a
  walking stick; it is now a brass pommel and grip over a broad crossguard with outlined tips, and a two-pixel
  blade with a bright steel edge, a shaded back and a tapered point. The roadside gained variety: `cine_tree`
  takes a kind and draws three silhouettes — a round broadleaf with a short trunk, a notched fir, and a bushy
  oak of three overlapping blobs — while `cine_cottage` takes a style and draws three buildings, the cream
  thatch cottage, a red-tiled townhouse with vertical tile ribs (as in the city of Marhe), and a taller grey
  slate stone building with two rows of windows. Three new palette entries carry the red roof tones. The pop-in
  line moved to the very top of the sky band (`CINE_POP_Y = 2`) so props appear higher up, and the building
  table was re-spaced to thirteen entries alternating the three styles.
- **Retro kind 2: no dissolve, text verb buttons.** The dissolve-in on pop was taken back out — props now
  appear fully formed the instant their whole silhouette fits on the ground, with no fade or hash scatter at all
  (`cine_alpha` and its per-prop ramps were deleted). The action panel was reverted to the earlier two-column
  grid of blue and green verb buttons with text labels (Item/Magic, Talk/Buy, Use/Cast, Take/Look, Give/Help),
  which read better at this scale than the reference's painted-icon layout. The live compass needle, the black
  belt, the denser village, the creek and the barricade all stay.
- **Retro kind 2: player-narrated, denser village, no black fade.** The narration now addresses the player as
  "you" ("You start your journey in your home village of Tambry. It is morning."), and the hero wears a black
  belt with a brass buckle. Tambry reads as a village: nineteen buildings crowd the road shoulder through the
  opening beats, a cobbled lane branches off to the left, and a felled-log barricade with a leaning crossed-planks
  sign blocks the north road after the goblins take the bridge. The three-crown oak was replaced by a stately elm
  (a broad-shouldered superellipse crown), and the fir's base rectangle was removed. Props now dissolve in over
  their first fourteen rows of travel rather than flashing on, and buildings pop in a few rows higher than trees
  (`CINE_POP_Y` for buildings at the sky line, `CINE_POP_Y_T` for trees). The event no longer fades through black
  — `render_retro_event` forces fade 1.0 for kind 2 so it cuts in like a game booting. The date line and bird
  flocks are now suppressed only for kind 2 (`retro_event_kind()` replaces `retro_event_active()`), so the
  open-world reference kinds keep them. The text box descenders were fixed (proper 5×7 g and q, roomier leading)
  and the stat line reads Brv/Lck/Knd/Vit/Wlth and now fits. The action panel was rebuilt to the reference: a
  green ACTION header over a gold satchel button and a grey pause button, a strip of four small icon buttons
  (hand, finger, note, horn), and a blue status bar with a coin and a number.
- **Retro kind 2: he stops to chat, and the world gets lived-in.** The dialogue beats now act out: the hero
  walks the last few steps off the road, plants himself at the cottage door facing the villager (idle frame, no
  drifting), and walks back to the road when the conversation ends. The compass rose got a purpose — a magnetic
  needle turns with the heading he faces, north along the road, east at the door, sweeping back as he leaves.
  The verb buttons dropped their text labels for tiny painted icons (satchel, wand, coin, mouth, eye, hand,
  gift, boot, heart, question), as the reference paints them. A scenic creek crosses the road on a plank bridge
  mid-route, and the verges gained rocks, shrubs, tree stumps, mud patches, wildflower clusters and grass tufts
  on a fixed lattice, plus a bee that buzzes past by day. The horizon is now softened with a dithered haze band
  and a pale shore strip; the fir trees were rebuilt as three stacked shaded tiers on a trunk (the old solid
  triangle left a strange green rectangle at the base); tree spacing widened to 46 px so trees can never touch.
  During a retro scene the bird flocks are suppressed (a new `retro_event_active()` in `scene_core.c` gates the
  loop in `backdrop.c`), and the date line hides while the clock cards stay — the scene reads as a framed game
  screen. Five new palette entries carry the flower and bee colours.
- **Retro kind 2: horizon pop-in, Julian with a sword, matching scenery.** A further refinement pass on the
  cinematic. Trees and cottages were floating down from the sky; they are now clipped to the horizon line
  (`cine_clip_y0`), so they emerge from behind it and slide down as the hero advances, and cottages are drawn
  after the trees so a building hides the foliage behind it (a tree had been reading on top of a roof). The road
  was recoloured from brown to the reference's dark-grey cobbles lined with light-grey stone curbs. The hero is
  now the game's Julian: a red tunic, dark hair, grey trousers, tan boots and a short sword held point-down at his
  side. The scenery was tied to the narration — the opening beat reads "Julian started the journey in his home
  village of Tambry. It was morning.", cottages gained smoking chimneys to match "the smoke of the town rises
  ahead", and the two dialogue cottages were repositioned so they no longer overlap. The day now runs morning →
  dusk across the six beats.
- **Retro kind 2: closer to the screenshots, and longer.** Kind 2 was refined against the reference captures and
  its length raised from 15 s to 90 s. The winding diagonal path became the game's signature straight vertical
  cobblestone road, with the camera now tracking it in depth (world y) so the cobbles and grass stream toward the
  viewer and cottages, trees and rocks slide past. The cottages were redrawn to match `maxresdefault.jpg`: a
  cream/tan waffle grid of square panels with brown lines and a dark back ridge, above a prominent stack of
  horizontal brown shingle rows and a thin front wall. The bottom bar grew from a 20-px strip to a 44-px panel
  laid out like the reference: a parchment text panel on the left, a two-column grid of blue and green action
  buttons (Item/Magic, Talk/Buy, Use/Cast, Take/Look, Give/Help) in the middle, and a larger stone compass rose
  with a red four-point star and N/E/S/W letters at the right. The cinematic is now six beats over 90 s — walk,
  town appears, arrival and first dialogue, a second exchange, turn north with glowing windows and a horizon
  castle, out into a starry night — and the palette swap now darkens the grass and water at dusk and night, which
  it previously left bright. The hero is named Julian in the narration, after the game's protagonist.
- **Retro lengths per kind, and the framebuffer style.** The two reference scenes (kinds 0–1) now run 40 s each
  instead of 90–120 s, and kind 2 begins the going-forward art style, built on a framebuffer architecture: a
  CPU-side `uint32_t` buffer of 320×200 indexed pixels from a 64-entry palette, uploaded each frame through a
  streaming texture and stretched to the window with nearest-neighbour scaling. Shading is 2×2 checkerboard
  dithering between two palette entries — no gradients, no anti-aliasing, no floating-point colour interpolation.
  The look is matched to the real game's screenshots (kept in `dev/captures/faery/`): vivid speckled green grass,
  cottages seen from above with a flat thatch-panel roof, shingled eaves and a thin front wall, a winding
  cobblestone road, and a parchment text bar with a stone compass rose. Sprites (hero 12×24, villager 10×20) are
  small front-view pixel maps with thick dark outlines and 2-frame walk cycles; shadows are a darker ground tone.
  Text lives only in the bottom 20-px bar, drawn from a hardcoded 5×7 bitmap font, wrapping to a second line when
  a message is long. Kind 2, The Hero Arrives at Tambry at Dusk, is a scripted 15 s cinematic in one continuous
  scrolling shot: the hero walks the road as the sky band swaps pale blue for amber, arrives at three cottages
  ("The hero approaches the town of Tambry."), meets a villager at the open door while the dialogue types out
  ("The road to the castle is closed. The goblins have taken the bridge."), then turns north under a deep indigo
  sky with flickering windows ("The hero sets out to find another way."). Each retro kind carries its own length
  through `retro_kind_duration_ms()`, honoured by both normal scheduling and `-sweep`. The reference scenes are
  kept as a base and will likely be removed eventually.

### 2026-12-16

- **Default sky: night blue, not purple.** The base gradient in `render_backdrop()` leaned violet because the nebula
  band carried red 62–151 against blue 145–226. Nebula red is down to 24–62 with green raised to 58–104, the gradient
  is 3–18 / 8–38 / 24–76 (was 5–35 / 8–37 / 21–67), the cloud band is 74/104/152 (was 123/139/174) and the far ridge
  is bluer (22/38/66, was 35/44/60). Weather tints are untouched, so the rare red sunset still reads red.
  `dev/tools/draw_backdrop.sh` was added to judge the result offscreen.
- **Release v1.1.5 "Audiowide".** Tagged on the current head of `l-space`, so the release covers the build and the
  housekeeping that came with it: the Intel macOS job removal, the hand-written release notes, and the preview
  captures moving into `assets/`. The three packages — Linux x86_64, Windows x86_64 and macOS
  arm64, the first release with a macOS package — were built by the v1.1.5 workflow run from `fbad4c8`. The program
  source is identical between `fbad4c8` and the tag, so the shipped binaries are current.
- **Date font.** Audiowide is the primary date face, with Chakra Petch Bold as the fallback. The date is drawn with
  SDL_ttf straight from the font file, using the font's own kerning; the Pango date path and the custom per-pair
  tracking were removed. The bundled font is found before the installed copy. `assets/Audiowide-Regular.ttf` and its
  OFL licence are added and installed by the Makefile. The date is drawn larger (`scaled / 13.0`, was `/ 16.0`).
- **Life rule kinds.** Rule kinds use finer cells (grid up to 256 a side), 280 ms generations, a one-pixel gap and a
  short fade-out for dying cells. Eleven of the 30 rule kinds got a curated start, chosen by
  `dev/tools/life_rule_starts.py` and stretched to fill the grid. Kinds 86–96 are tiled copies of those 11, appended
  so no existing kind number moves.
- **Packaging.** The release workflow and `dev/build/build_linux.sh` copy Audiowide and both font licences into every
  package.
- **Release workflow: Intel macOS dropped.** The `macos-x86_64` job was removed after v1.1.5. Homebrew no longer
  supports macOS Intel (no bottles; the source build of `glib` fails on `gobject-introspection`), and GitHub drops
  the Intel runners in 2027. The workflow now builds three packages: Linux x86_64, Windows x86_64 and macOS
  arm64. v1.1.5 shipped Linux x86_64, Windows x86_64 and macOS arm64; the arm64 job passed.
- **Non-Latin date fallback restored.** Routing on glyph coverage rather than `TTF_GetGlyphScript()`, which
  reported Latin and CJK alike and sent every date down the SDL_ttf path, drawing blanks for Japanese, Tibetan and
  other scripts. Verified with `ja_JP.UTF-8` and `bo_CN.UTF-8`.
- **Date outline.** A dark, slightly transparent outline is baked around the date glyphs so the text stays
  readable over a bright sky (`date_outline_surface()`, applied at the date-texture chokepoint in
  `render_clock()`).
- **Preview.** Five 1920×1080 captures: `preview.png` shows a tiled Game of Life rule kind, `preview_japanese.png`
  the Japanese date over procedural fire, `preview_french.png` the French date over the Maze rule (life:5),
  `preview_tibetan_stairs.png` the Tibetan date with the stair walker, and `preview_faery.png` the retro cinematic
  (`retro:2`) with the hero talking to a villager on the road.
- **Background flocks.** Section 3 describes the four background flocks of ten birds that cross the sky left to right.

### 2026-12-15

- **Release v1.1.1.** Built from `5f20e39` with Linux x86_64 and Windows x86_64 packages. The
  macOS jobs were cancelled and are not in this release. Its release notes were replaced with a hand-written summary.
- **v1.1.0 deleted.** The GitHub release and tag were removed; v1.1.1 is the only release. The `standard` tag remains.
- **Downloads cleaned.** Stale v1.1.0 packages and superseded Linux and Windows copies were removed from `downloads/`.
  The macOS packages and the `all.zip` and `b2s.zip` data files remain in `downloads/l-space/`.
- **macOS jobs split.** The single macOS matrix job became `macos-arm64` and `macos-x86_64`. Both run after Linux and
  Windows, are marked `continue-on-error`, and the Intel job waits for arm64.
- **Life seed colours.** Each seed takes its own hue from a golden-ratio step, replacing the single shared orange.
- **Sweep option.** `-sweep SECONDS` with `-effect NAME` shows every kind of that effect in turn. It is built into
  the binary. Life, fractal and demoscene were each swept under the sanitizer build, one second per kind, with no
  errors. (Since 2026-12-17 each kind runs for its default duration and SECONDS is the pause between kinds.)
- **Effect split.** Fractals are now their own effect, `fractal`, with 56 kinds (0–55). Demoscene has 56
  kinds (classic 0–31, line-art 32–55). Demoscene kind 8 is the Boing ball, replacing the plain white rain.
- **Fractal kinds 30–55** added: Julia sets with fixed c, higher-power Multibrots, Burning Ship and Tricorn
  variants, Newton basins, and magnet-family sets. Kinds 49 and 53 are still sparse.
- **Documentation.** The earlier two-file documentation was replaced by this single guide. The guide was then
  extended into a full reference covering every effect, with the rare-sky and hill-event catalogues generated from
  the source by `dev/tools/gen_catalogue.py`.
- **Demoscene line-art.** Four kinds added (82–85): spiral galaxy, concentric wobble rings, constellation web,
  hexagon tunnel.
- **Demoscene fractals.** Ten kinds in total (72–81): Multibrot power 5, Lambda, Newton basins for z⁵ − 1, rabbit
  Julia, spiral Julia, power-5 Julia, dragon Julia, Lissajous morphing Julia, Mandelbar cubic, dendrite Julia.
  Four tried candidates (sine, exponential and their Julia sets) were removed for being empty or chunky.
- **Life seeds.** Five seeds added (kinds 22–26 of the gallery, after the two Gosper guns): Pentadecathlon,
  spaceship, R-pentomino, Acorn, Pulsar. Diehard, Toad, Beacon and Glider were dropped. Seeds are scaled up and
  lifted toward white.
- **Stair walker timing.** `stair_walk` added: one run per 27.5-minute slot, priority 0. The walker now pauses on
  the top step for about a second after its 4-second fade-in.
- **Cane.** The cane shaft was lengthened to 3 units.
- **Autumn and spring.** Autumn leaves went from 16 to 40. Cherry blossoms were added (36 petals).
- **Releases.** The release workflow became manual-only. macOS jobs were enabled, and the release job tolerates
  a macOS failure. `v1.0.0` was released and then deleted (its target was `master`). `v1.1.0` was tagged on
  `a8d2c04` and later deleted, with its release.
- **Default branch.** Changed to `l-space` on GitHub.
- **Life rules.** Kinds 27–36 added: ten Birth/Survive rules found with `dev/tools/life_rule_search.py`. Kinds
  29, 30, 32, 35 and 36 were replaced after they died out or stayed sparse.
- **Equaliser and spectrum bars.** Bars in kinds 58 and 70 started half a bar in, leaving a gap on the left.
  They now tile the full width.
- **Descriptions.** Every demoscene kind (32–85), and the foreground and long-scene placeholders, now has a
  description. The demoscene 32–51 entry was renamed to Orbit-trap Julia set, since it is a Julia set.
- **Generated counts.** The contents-list totals now come from `./gluqlo -effect list` through `gen_catalogue.py` (`COUNTS` blocks). Their numbers can't be hand-edited out of step. README.md no longer states counts.
- **Kind-count constants.** The demoscene split is named: `CLASSIC_DEMOSCENE_KINDS` and
  `DEMOSCENE_GALLERY_KIND_COUNT` replace the literal 32, 24 and 56. The generated counts did not change.
- **Famous seeds.** Sir Robin (kind 37) and Snark (kind 38) added from the lifeworldjs repository, as a
  late seed band. The guide gained anchor links throughout: contents, back-links, a Related line under
  each section, and links from every section reference.

### 2026-12-14 and earlier (summarised)

- **Hill event 300 (stair walker).** Built up over many iterations: from a stick figure to a solid silhouette,
  a 20-design hat set, hands from fists to angular blades, black desert boots, a neck and collar with a yoke, a
  raised head, a longer coat, a flattened chest corner, a sun from a splatter field to a steady halo and rays,
  and stairs from one shade to a per-occurrence colour (never pink). A NaN in the hat dome that drew a black streak
  was fixed.
- **Demoscene.** Grew from 32 kinds to 72, with a fractal gallery (32–51) and a line-art gallery (52–71).
- **Conway's Life.** Grew from 20 rule kinds to 22, with two gun seeds.
- **Rare sky and hill events.** Rare sky reached 311 kinds and hill events 311, including 10 new rare-sky events
  (301–310) and 10 new hill events.
- **Clock and date.** Chakra Petch Bold was chosen. Locale-aware date text and multilingual font fallback were added.
  An optional card shadow was tried and removed.
- **Ships and weapons.** Polygon ship designs, nine weapons, and the fleet, dogfight and flyby battles.
- **Weather and season.** The season and weather schedule, rain and snow that never overlap, and alien weather that
  always falls down.
- **Effect scheduling.** Groups, priorities, accept predicates, and the `-effect` and `-seed` options.

---

## 16. Known issues and open items

[Back to contents](#contents)

*Related:* [section 14](#14-build-release-and-repository-workflow) · [section 15](#15-change-history)

- The bodies of the moved `sky_event_NN()`, `render_world_jump()` and `render_long_scene()` keep the extra
  indentation they had when they were branches of one large function.
- Performance: every 100 ms frame redraws all dynamic layers with SDL_gfx. `GLUQLO_PROFILE=1` logs slow frames.
  Life rule kinds now use finer cells and a grid of up to 256 cells a side, so they draw many more boxes per frame.
  The Xvfb run of kinds 0–36 logged frames of 50–61 ms, with the backdrop itself at 9–12 ms. No before-and-after
  comparison has been made, and the figures were not measured on real hardware.
- `long_scene` can still run alongside rare sky events and battles, because they are in different groups.
- The stair walker's real run rate is unmeasured. No estimate yet accounts for blocking by higher-priority effects.
- Rare-sky kinds 23-42 have their descriptions in `dev/tools/gen_catalogue.py` (`OVERRIDES`), written from the
  drawing code rather than from source comments. New events should carry a comment above their function instead,
  so the generator can read it.
- The fleet battle, world jump and alien weather entries were written from the code, not watched in motion.
- The macOS Intel (x86_64) build was dropped after v1.1.5. Homebrew no longer supports macOS Intel: it has no
  bottles for the configuration, builds `glib` from source, and fails with
  `RuntimeError: ... gobject-introspection not present or broken`. GitHub drops the Intel runners in 2027.
  An Intel package would need MacPorts, which Homebrew's message suggests.
- The macOS arm64 build passed on v1.1.5 (2026-12-16).
- The macOS job runs only when the release workflow is started by hand.
- Everything has been checked on a virtual display (Xvfb) and offscreen only, not on a real screen.
- Rule-kind starts: only 11 of the 30 rule kinds (0, 1, 3, 6, 10, 13, 14, 15, 17, 30, 31) got a curated start that
  survives under its rule. Kinds 86–96 are tiled copies of those 11. The other 19 still start from random soup. Each curated start is stretched to fill the whole grid, so
  it covers the screen edge to edge. The stretch changes the pattern's scale, so the rule no longer runs on the exact
  cells that were checked on the 96-cell torus, and its long-run behaviour is not verified. The stretched starts were
  checked on the virtual display only.
- Life (kinds 0–96) and fractal (kinds 0–55) were each run through the real binary on the virtual display, one kind
  at a time with a frame captured. All 86 Life kinds and all 56 fractal kinds passed with no crash, rejection or
  sanitizer error. This is a check that they run and draw, not a judgement of how each one looks. Kinds 49 and 53 are
  still known to be sparse.
- The five `assets/preview*.png` captures are 1920×1080 frames from the virtual display, not a real screen. The
  Japanese and Tibetan dates were checked under generated locales on this machine only; other locales and other
  platforms' font fallback are untested.
