## 2. Building, installing and running

### 2.1 Requirements

| Dependency | Purpose |
| --- | --- |
| SDL3, SDL3_ttf | rendering and fonts (CI builds SDL 3.4.22, SDL_ttf 3.2.2) |
| Fontconfig | font discovery |
| PangoCairo | script shaping and font fallback |
| XScreenSaver | optional, X11 screensaver integration |

### 2.2 Build and install

    sudo apt-get install build-essential pkg-config libsdl3-dev libsdl3-ttf-dev \
        libfontconfig-dev libpango1.0-dev fonts-noto-core fonts-noto-cjk
    make
    sudo make install

Distribution notes (Arch, openSUSE) are in `README.md`.

### 2.3 Command-line reference

| Option | Effect |
| --- | --- |
| `-w WIDTH -h HEIGHT` | window size (kept for XScreenSaver compatibility) |
| `-root` | fullscreen, for XScreenSaver |
| `-24h` | 24-hour clock; the default is 12-hour AM/PM |
| `-effect list` | list effect names and kind ranges |
| `-effect NAME` | play every kind of NAME in turn |
| `-effect NAME:KINDS` | play selected kinds; KINDS = `N`, `A-B`, `A-` or `all` |
| `-effect LIST` | comma-separated `NAME[:KINDS]` pieces, shown in order then repeated; a piece starting with a digit adds kinds to the effect before it |
| `-pause SECONDS` | rest between events in a list (default 4) |
| `-time SECONDS` | cut each event off early; `0` = each effect's normal duration |
| `-shuffle` | new random order on every pass (reproducible with `-seed`) |
| `-seed N` | reproducible start point; `-seed random` clears it |
| `-noclock` / `-nodate` | hide the flip cards / the date |
| `-show-info` | event information overlay (current kind, next queued event, countdown) |
| `-no-info-desc` / `-no-info-next` | start the overlay without descriptions / without the next-event field |
| `-info NAME[:KIND]` | print kind names and descriptions to the terminal, then exit |
| `-s SCALE`, `-noflip`, `-leadingzero`, `-anykeyclose`, `-window-id ID` | display and behaviour tweaks |
| `-help` | every option |

Every menu setting also has a launch option, including the positive/default forms: `-window`,
`-flip`, `-noleadingzero`, `-clock`, `-date`, `-hide-info`, `-noshuffle`. `-pause`, `-time` and
`-shuffle` are accepted without `-effect` and stay inert until a sequence plays. Bad options exit
with status 1. Errors and warnings are coloured on supported terminals, but not when stderr is
redirected, `TERM=dumb`, or `NO_COLOR` is nonempty.

**Private development flags** (deliberately absent from `-help`):

| Option | Effect |
| --- | --- |
| `-unreleased` | play only kinds added since the last release; on a released copy with nothing new, exits with status 1 — never falls back to playback |
| `-new` | a curated "recently touched" reel, updated by hand in `src/gluqlo.c` (currently `demoscene:40`, `retro:4`) |

Both accept `-pause`, `-time`, `-shuffle` and `-seed`.

Examples:

    ./gluqlo -w 1024 -h 768                    windowed, 12-hour clock
    ./gluqlo -effect retro:0-3,hill_event:5,300-302
    ./gluqlo -effect fractal:23 -seed 3        the dendrite Julia set
    ./gluqlo -effect life:26 -seed 3           the Pulsar seed
    ./gluqlo -effect hill_event:300 -seed 3    the stair walker
    ./gluqlo -effect stair_walk -seed 3        the stair walker on its timed schedule

### 2.4 Keyboard and mouse

| Input | Action |
| --- | --- |
| Space, click or tap | open the menu |
| Space or Escape (menu open) | close the menu |
| **i** | toggle the info overlay |
| **d** | toggle kind descriptions in the overlay |
| **q** | toggle the next-queued-event field |
| **Esc** or **x** | quit (**q** does not quit) |

`-anykeyclose` disables the menu and restores its key/mouse-motion exit behaviour. The overlay's
**Next** box names the event the schedule has already decided on — every slot's outcome is fixed by
its slot number (§3.2) — with a countdown; in a forced `-effect` list it names the next list item.

### 2.5 The menu

Space, a click or a tap opens it. Browse the effect and kind catalogue, edit an effect list, play a
selection or return to normal scheduling. The menu also edits clock, display and playback settings;
**Apply settings** applies them without starting an effect. **Apply** and **Close** stay at the top
while scrolling. On Android the back button closes the menu; with the menu down, back quits the app.

- **Play all kinds** beneath the effect selector cycles the selected effect's kinds.
- Pause, time, seed, scale and resolution have −/+ controls and left/right shortcuts; click a value
  or press Enter to edit precisely. Time **default** uses each effect's normal duration.
- Kind controls add −10/+10 buttons and Shift+left/right.
- **Add kind to list** / **Add all kinds to list** build a playlist; **Use random seed** clears a
  fixed seed.
- **Info**, **Info descriptions** and **Info next event** mirror the **i**/**d**/**q** keys both ways.

On touch screens: swipe vertically to scroll, tap buttons to change values, tap a value to enter it.
A fast swipe flings the list — it coasts with momentum and friction and stops at the edges; a new
touch, key press or wheel grab stops it immediately. Resting the finger before lifting does not fling.

Effect metadata is generated from the tables in this document with
`python3 dev/tools/gen_effect_info.py`; `--check` verifies it against the build.