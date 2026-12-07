# Gluqlo L-Space

A flip clock that sits inside a night landscape. Things happen behind it while it keeps the time.

![Gluqlo L-Space](preview.png)

L-Space is a fork of [Gluqlo](https://github.com/alexanderk23/gluqlo) by Alexander Kovalenko, an SDL remake of the
[Fliqlo screensaver](http://9031.com/goodies/#fliqlo). Gluqlo is itself based on
[noflipqlo](https://github.com/bhm/noflipqlo) (Now Open Flipqlo 2.0) by [Jacek Kuźniarski](https://github.com/bhm).
The flip cards and the flip animation are theirs. Everything behind and around the cards is new in this branch.
It is not affiliated with, or endorsed by, the upstream project.

## What L-Space adds

A landscape behind the cards that changes with seasons and weather, plus a lot of small scenes that
turn up now and then, in the sky and on the hills. See `CHANGES.md` for a session summary and
`NOTES.md` for implementation details.

## Requirements

- SDL3
- SDL3_ttf
- Fontconfig
- PangoCairo (for script shaping and font fallback)
- Noto fonts (`fonts-noto-core` and `fonts-noto-cjk`) for broad regional glyph coverage
- ttf-dejavu (optional; fallback if the bundled date font is unavailable)
- XScreenSaver (optional, X11)

## Building from source

Install the build-time dependencies:

    $ sudo apt-get install build-essential pkg-config libsdl3-dev libsdl3-ttf-dev libfontconfig-dev libpango1.0-dev fonts-noto-core fonts-noto-cjk

Then compile:

    $ make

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

With Wayland, XScreenSaver is still being worked on to be compatible.  Otherwise, you can just run it as is.

Options: `-root` (fullscreen), `-noflip`, `-ampm`, `-leadingzero`, `-w`, `-h`, `-r WxH`, `-s SCALE`,
`-anykeyclose`, `-effect NAME[:KIND]` and `-seed N`. Run `gluqlo -help` for the full list.

The date uses your system's `LC_TIME` locale, converts its text encoding to UTF-8, and uses PangoCairo
shaping with Fontconfig fallback. The bundled Chakra Petch Bold remains the primary face; regional
fonts supply missing scripts. Install Noto core and CJK font packages for broad coverage. If no
regional locale is configured (`C`/`POSIX`), the date uses the long English weekday-and-month format.
If a configured locale has no matching glyphs, the date uses the language-independent
`YYYY · MM · DD` format instead of displaying missing-glyph boxes. Set
`GLUQLO_DATE_FONT=/path/to/font.ttf` to override the primary date font.

### Testing effects

Use `gluqlo -effect list` to see the available events and kinds. Preview one with
`gluqlo -effect demoscene:19 -seed 3` or `gluqlo -effect life:0 -seed 3`. Scene effects scale to
both windowed and fullscreen views.
The Conway Life gallery includes a classic Gosper glider gun (`life:20`) and an original
three-by-three Gosper gun bank (`life:21`).

## Downloads

Prebuilt packages are published from tagged releases:

- Windows: portable `.zip` for 64-bit Windows
- macOS: `.tar.gz` for Apple Silicon and Intel Macs
- Linux: `.tar.gz` for glibc-based distributions
- Steam Deck: x86_64 `.tar.gz`, built against the Ubuntu 22.04 glibc baseline

Download the appropriate package from the [GitHub Releases page](https://github.com/tire-regroover/gluqlo/releases).
The Linux and Steam Deck packages include SDL3, SDL3_ttf, and the bundled fonts. They still require
Fontconfig, Pango, Cairo, and GLib shared libraries provided by the distribution. The Steam Deck
build is intended for Desktop Mode.

Binaries are also committed to [`downloads/l-space/`](https://github.com/tire-regroover/gluqlo/tree/l-space/downloads/l-space)
on the `l-space` branch after each source update.

## Repository layout

- `src/` – the program
- `assets/` – program assets, most vitally gluqlo.ttf
- `dev/` – developer tools; not needed to build
- `NOTES.md` – some notes on how the code works

## Credits and licence

- Gluqlo © 2014 Alexander Kovalenko; noflipqlo © 2010–2012 Jacek Kuźniarski.
- Chakra Petch is by The Chakra Petch Project Authors and is licensed under the SIL Open Font License 1.1;
  see [assets/ChakraPetch-OFL.txt](./assets/ChakraPetch-OFL.txt).
- L-Space © 2026 tire-regroover, developed with AI assistance (GitHub Copilot: Claude, Gemini, GPT, DeepSeek,
  Qwen) and Brave. Directed and reviewed by tire-regroover.

Released under the ISC licence, the same as upstream. See `LICENSE`.

## Contributing

1. Fork it!
2. Create your feature branch (`git checkout -b my-new-feature`)
3. Commit your changes (`git commit -am 'Add some feature'`)
4. Push to the branch (`git push origin my-new-feature`)
5. Create a new Pull Request
