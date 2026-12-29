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
*The Joker Money (`retro:4`): the Batman parade with the Bat-Signal and Joker bills, in French (`LC_TIME=fr_FR.UTF-8`).*

![Gluqlo L-Space: Bozo's Night Out, Reg at the pub bar](assets/preview_bozo.png)
*Bozo's Night Out (`retro:9`): an original C64-style night out — Reg at the pub, the beer-mug meter up top, narration typed below. "Reg said one pint. That was four pints ago."*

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

To use L-Space as a screensaver you may need to remove gnome-screensaver and install XScreenSaver (on Ubuntu
see [this page](http://www.howtogeek.com/114027/how-to-add-screensavers-to-ubuntu-12.04/)). Add it to your
`~/.xscreensaver` config file (in the `programs:` section):

    gluqlo -root \n\

Under Wayland, XScreenSaver is not yet fully compatible. Elsewhere you can run `gluqlo` directly.

Options: `-root` (fullscreen), `-window-id ID`, `-w WIDTH`, `-h HEIGHT`, `-r WxH`, `-s SCALE`, `-noflip`, `-ampm`,
`-leadingzero`,
`-anykeyclose`, `-noclock`, `-nodate`, `-show-info` (with `-no-info-desc`), `-info NAME[:KIND]`, `-seed N` and
`-effect LIST` (with `-pause SECONDS`, `-time SECONDS` and `-shuffle`). Every menu setting also has a
launch option, including the default forms `-window`, `-flip`, `-ampm`, `-noleadingzero`, `-clock`,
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

Released under the ISC licence, the same as upstream. See `LICENSE`.


## Contributing

1. Fork it!
2. Create your feature branch (`git checkout -b my-new-feature`)
3. Commit your changes (`git commit -am 'Add some feature'`)
4. Push to the branch (`git push origin my-new-feature`)
5. Create new Pull Request!

