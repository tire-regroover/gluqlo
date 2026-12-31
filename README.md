# Gluqlo L-Space

A flip clock that sits inside a night landscape. Things happen behind it while it keeps the time.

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

![The Batman '89 parade scene with the date in French](assets/preview_batman_fr.png)
*The Joker Money (`retro:4`): the Batman parade with the Bat-Signal and Joker bills, in French (`LC_TIME=fr_CA.UTF-8`).*

![Gluqlo L-Space: Bozo's Night Out, Reg at the pub bar](assets/preview_bozo.png)
*Bozo's Night Out (`retro:9-10`)*

![Gluqlo L-Space: Yo it's the taking of the Pelham](assets/preview_pelham.png)
*(`retro:11`)*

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
- Retro game scenes: Amiga-style pixel-art homages, from a Faery Tale Adventure cinematic to a Batman '89 money parade, plus Bozo's Night Out — an original C64-style night out with a beer-mug meter and a pink elephant only Reg sees.
- A remote intruder alert for a security system: `SIGUSR1` slams on a red alert for 3 minutes, steps down to yellow for 3 more, then returns to the schedule; `SIGUSR2` shows yellow for 3 minutes. Alerts are never part of the normal schedule (`ssh you@clockbox 'pkill -USR1 -x gluqlo'`).
- Keyboard shortcuts for every menu toggle with on-screen key hints, and Left/Right to step through a forced `-effect` list or the scheduled scenes.

The full documentation is in `GLUQLO.md`: how it works, every effect, the release process and the change history.

## Requirements

- SDL3
- SDL3_ttf
- Fontconfig
- PangoCairo (for script shaping and font fallback)
- XScreenSaver (optional, X11)

## Building from source

Install the build-time dependencies:

    $ sudo apt-get install build-essential pkg-config libsdl3-dev libsdl3-ttf-dev libfontconfig-dev libpango1.0-dev fonts-noto-core fonts-noto-cjk

Then compile:

    $ make

Run the focused menu and effect-catalogue checks with `make test`.

Install:

    $ sudo make install

### Arch Linux

    $ sudo pacman -S --needed base-devel pkgconf sdl3 sdl3_ttf fontconfig pango noto-fonts noto-fonts-cjk
    $ make && sudo make install

### openSUSE (Leap and Tumbleweed)

    $ sudo zypper in +pattern:devel_C_C++ SDL3-devel SDL3_ttf-devel fontconfig-devel pango-devel
    $ make && sudo make install

`make install` puts the program in `/usr/libexec/xscreensaver`. If your XScreenSaver looks for its programs
somewhere else (for example `/usr/lib64/xscreensaver` on openSUSE), copy `gluqlo` there, or put the full
path in the `programs:` section of `~/.xscreensaver`, for example:

    /usr/libexec/xscreensaver/gluqlo -root \n\

The Ubuntu PPA from the upstream project installs upstream Gluqlo, not L-Space.

## Usage

Run `gluqlo` directly (windowed) or `gluqlo -root` (fullscreen). On X11, add
`gluqlo -root \n\` to the `programs:` section of `~/.xscreensaver`. Under Wayland,
run it directly — XScreenSaver is not yet fully compatible there.

    gluqlo                          # the normal schedule, somewhere random
    gluqlo retro:12                 # play one scene (the -effect flag is optional)
    gluqlo life,fractal -shuffle    # a list, new random order each pass
    gluqlo -seed 3 hill_event:300   # reproducible: the stair walker
    gluqlo list                     # every effect and its kind ranges
    gluqlo -help                    # the version and every option

A list is `NAME[:KINDS]` pieces separated by commas; KINDS is `N`, `A-B`, `A-` or
`all`. Scenes play in order and repeat, 4 s apart (`-pause`, `-time`, `-shuffle`
adjust). `-lang fr` switches everything — UI text and dates. Every menu setting
has a launch flag; `gluqlo -help` lists them all, and `man gluqlo` documents
them once installed.

**Space**, click or tap opens the menu: browse and play scenes, build lists,
adjust settings. Every toggle has a direct key (**s** shuffle, **f** fullscreen,
**a** AM/PM, **c** clock, **t** date, **i** info, …) shown as a hint on its row.
**Left/Right** step through scenes; **Esc** quits. On touch screens, swipe to
scroll and tap values to edit.

The date follows the system `LC_TIME` locale (or `-lang`), drawn with the
bundled Audiowide or a PangoCairo fallback for other scripts — install the Noto
core/CJK packages for broad coverage. Unrenderable locales fall back to
`YYYY · MM · DD`. `GLUQLO_DATE_FONT` overrides the date font; `NO_COLOR`
disables coloured terminal diagnostics.

Full documentation: `GLUQLO.md`.

## Downloads

See the [releases page](https://github.com/tire-regroover/gluqlo/releases/).

Prebuilt packages are listed below and kept in the repository:

- Windows: portable `.zip` for 64-bit Windows
- macOS: `.tar.gz` for Apple Silicon Macs (Intel Macs are no longer built)
- Linux: `.tar.gz` for glibc-based distributions (also use this on Steam Deck)

There is an Android fork with downloadable APKs here:  [Android version](https://github.com/tire-regroover/gluqlo/tree/android)

The macOS Intel packages still in [`downloads/l-space/`](https://github.com/tire-regroover/gluqlo/tree/l-space/downloads/l-space) are from an earlier build; Intel Macs are no longer built.

## Repository layout

- `src/` – the program
- `assets/` – program assets, including `gluqlo.ttf`, and the `preview*.png` captures used in this README
- `dev/` – developer tools and captures; not needed to build
- `downloads/<release>/` – prebuilt packages for each release, plus `l-space/` for earlier builds and data files
- `GLUQLO.md` – the full documentation: code, effects, releases and change history

## Credits and licence

- Gluqlo © 2014 Alexander Kovalenko; noflipqlo © 2010–2012 Jacek Kuźniarski.
- Audiowide is by Brian J. Bonislawsky and is licensed under the SIL Open Font License 1.1;
  see [assets/Audiowide-OFL.txt](./assets/Audiowide-OFL.txt). Chakra Petch is by The Chakra Petch Project
  Authors and is licensed under the same licence; see [assets/ChakraPetch-OFL.txt](./assets/ChakraPetch-OFL.txt).
- L-Space © 2026 tire-regroover, developed with AI assistance (GitHub Copilot: Claude, Gemini, GPT, Kimi,
  DeepSeek, Qwen, Z.ai GLM, Brave). Directed and reviewed by tire-regroover.

### The works we tip our hats to

The scenes are original code and art, homages to games and ideas we love. Credit where it's due:

- **The Faery Tale Adventure** (1987) — David Joiner, MicroIllusions. The island, Tambry and the
  crossroads scenes are built from its screenshots.
- **Bozo's Night Out** (1984, C64) — Tony Gibson and the Taskset team. Our Reg's night out owes
  its beer-mug meter and its heart to theirs.
- **Batman: The Movie** (1989, Amiga) — Ocean Software; Batman created by Bob Kane with Bill Finger.
  The Joker Money parade is modelled on Ocean's panel and Gotham.
- **Pipe Dream** (1989) — The Assembly Line (Amiga/Atari ST), published by Lucasfilm Games.
  The pipe-laying puzzle scene reimplements its mechanics.
- **The Taking of Pelham One Two Three** — John Godey's 1973 novel and the 1974 film.
- **Factorio** (2020) - Tomáš Kožešník and Wube Software, for the rail-logistics.
- **Dave the Diver** (2023) — Mintrocket. Dave, Bancho and Duff.
- **Conway's Game of Life** — John Horton Conway (1970). The glider gun is Bill Gosper's (1970);
  the Sir Robin knightship is Adam P. Goucher's (2018); the Snark reflector is Mike Playle's (2013).  Eventually this program will have ~9000 automata patterns, impossible to credit everyone by name.  They are in [here](dev/LIFE).
- **Fractals** — Benoît Mandelbrot, who named them and mapped the set that bears his name;
  the Julia sets are Gaston Julia's and Pierre Fatou's (1918).
- **Eucalyptus** — C. L. L'Héritier de Brutelle, who named the genus in 1788.

Released under the ISC licence, the same as upstream. See `LICENSE`.


## Contributing

1. Fork it!
2. Create your feature branch (`git checkout -b my-new-feature`)
3. Commit your changes (`git commit -am 'Add some feature'`)
4. Push to the branch (`git push origin my-new-feature`)
5. Create new Pull Request!

