# Changes

This file summarizes the user-facing changes made during this development session.
It is kept current: every change is recorded here when it is made.

## Clock and date

- Compared date fonts and selected bundled Chakra Petch Bold; included its license.
- Refined the date styling and divider highlight. The optional card shadow was tried and then removed.
- Added locale-aware date text, codeset conversion, and Pango/Fontconfig fallback for multilingual shaping.
  If the locale's date cannot be rendered, the clock uses the numeric `YYYY · MM · DD` fallback.
- Added [font comparison previews](dev/captures/date_font_choices.png),
  [additional font options](dev/captures/date_font_more_options.png),
  [the selected Chakra Petch face](dev/captures/date_font_more_options_chakra_bold.png),
  [localized font fallbacks](dev/captures/date_font_languages.png), and
  [date styling](dev/captures/date_style_iso_preview.png).

## Visual effects

- Added original, demoscene-inspired effects and gave them a dedicated `demoscene` category.
  The four ambient scenes (aurora, flash, eclipse, solar flare) are in `atmosphere`; the old
  `fullscreen` category and selectors were removed.
- Removed the green Romanesco-style 3D Mandelbulb (formerly kind 29).
- There are 78 `demoscene` effects:

| Kind | Effect |
| ---: | --- |
| 0 | Plasma |
| 1 | Star tunnel |
| 2 | Vector torus |
| 3 | Raster waves |
| 4 | Perspective grid |
| 5 | Amber oscilloscope |
| 6 | Wireframe terrain |
| 7 | Cube tunnel |
| 8 | Data rain |
| 9 | Copper bars |
| 10 | Vectorball |
| 11 | Checkerboard floor |
| 12 | Rotozoom |
| 13 | Procedural fire |
| 14 | Branching lightning |
| 15 | Moire rings |
| 16 | Double helix |
| 17 | Particle starbursts |
| 18 | Kaleidoscope |
| 19 | 3D fractal tree |
| 20 | Icosahedron |
| 21 | Dot tunnel |
| 22 | Particle swarm |
| 23 | Polar rose |
| 24 | Glyph scroller |
| 25 | Lens flare |
| 26 | Spectral grid |
| 27 | Curved-blade pinwheel |
| 28 | Vector city |
| 29 | Zooming, power-morphing 3D Mandelbulb |
| 30 | Rotating Sierpinski tetrahedron |
| 31 | Rotating Menger sponge lattice |
| 32 | Julia lace |
| 33 | Burning Ship |
| 34 | Tricorn |
| 35 | Celtic Mandelbrot |
| 36 | Buffalo Mandelbrot |
| 37 | Perpendicular Mandelbrot |
| 38 | Phoenix fractal |
| 39 | Spider fractal |
| 40 | Cubic Nova |
| 41 | Quartic Nova |
| 42 | Magnet Type II |
| 43 | Cubic Multibrot |
| 44 | Quartic Multibrot |
| 45 | Quintic Multibrot |
| 46 | Burning Ship Julia |
| 47 | Celtic Julia |
| 48 | Newton cubic basins |
| 49 | Newton quartic basins |
| 50 | Complex logistic map |
| 51 | Orbit-trap Mandelbrot |
| 52 | Chromatic ribbon field |
| 53 | Lissajous knot |
| 54 | Three-orbit atom |
| 55 | Petal rosette |
| 56 | Hyperspace portal |
| 57 | Sweep radar |
| 58 | Neon spectrum |
| 59 | Orbital rings |
| 60 | Meteor shower |
| 61 | Rotating square mandala |
| 62 | Spirograph knot |
| 63 | Twelve-ray compass |
| 64 | Elliptic pulse tunnel |
| 65 | Eighteen-ray bloom |
| 66 | Interference ribbons |
| 67 | Hexagonal orbit field |
| 68 | Five-planet orbits |
| 69 | Rotating wireframe cube |
| 70 | Segmented equalizer |
| 71 | Standing-wave grid |
| 72 | Fractal: Multibrot power 5 (z^5 + c) |
| 73 | Fractal: Lambda (c z (1 - z)) |
| 74 | Fractal: Newton basins for z^5 - 1 |
| 75 | Fractal: rabbit Julia set |
| 76 | Fractal: spiral Julia set |
| 77 | Fractal: power-5 Julia set |

All demoscene effects run for about 28–32 seconds. The 3D fractal tree, power-morphing Mandelbulb,
recursive tetrahedron, and Menger sponge are the 3D fractal scenes; the Mandelbulb continuously morphs
through powers 6–10. The new fractal gallery uses animated palettes and bounded iteration rendering.
The fractal-torus rare sky event also runs for about 28–31 seconds. Use
`gluqlo -effect demoscene:KIND -seed 3` to preview an effect.

- Added the `life` event group with 20 cellular-automaton variations based on Conway's Game of Life,
  plus two Conway gun patterns. Rule grids evolve every 170 ms with a deterministic, seeded start;
  gun patterns use faster generation intervals. Effects run for about 18–24 seconds. Preview with
  `gluqlo -effect life:KIND -seed 3`.

| Kind | Rule |
| ---: | --- |
| 0 | Conway's Life (B3/S23) |
| 1 | HighLife (B36/S23) |
| 2 | Seeds (B2/S) |
| 3 | Day & Night (B3678/S34678) |
| 4 | Life without Death (B3/S012345678) |
| 5 | Maze (B3/S12345) |
| 6 | 2x2 (B36/S125) |
| 7 | Replicator (B1357/S1357) |
| 8 | Anneal (B4678/S35678) |
| 9 | Diamoeba (B35678/S5678) |
| 10 | Long Life (B345/S5) |
| 11 | Morley (B368/S245) |
| 12 | Coral (B3/S45678) |
| 13 | Assimilation (B345/S4567) |
| 14 | Walled Cities (B45678/S2345) |
| 15 | Stains (B3678/S235678) |
| 16 | Gnarl (B1/S1) |
| 17 | Pseudo-Life (B357/S238) |
| 18 | Life 34 (B34/S34) |
| 19 | Fredkin (B1357/S02468) |
| 20 | Gosper glider gun (B3/S23) |
| 21 | Gosper gun bank (B3/S23) |

## Rare-sky and hill events

- Added 10 rare-sky events (kinds 301-310): moon-whale, paper-lantern flotilla, ringed planet,
  aurora ribbons, brass skyship, constellation dragon, moon jellyfish, wind-up star clock,
  crescent observatory and phoenix.
- Added 10 hill events: moonlit orchard, tidepool, star observatory, snow fox, lantern flotilla,
  moonfall, firefly theater, moth lantern, marsh heron and tea pavilion.
- Both categories now contain 311 kinds (622 combined). The new kinds were smoke-tested on Xvfb.

## Hill event 300 (stair walker), timed walks, releases and Life seeds

### Stair walker (hill event 300)

- A charcoal figure in one of 20 hat designs walks down a stairway. The hat is
  chosen once per occurrence, is all black, has no band, and is tilted 14 degrees.
- The feet alternate, each planted on alternate treads and hovering above them,
  so the walk never touches the stairs.
- The walker starts standing on the top step. It stays still through the 4-second
  fade-in and for about one more second, then walks.
- Hands are angular blades, not fists. Shoes are black desert boots.
- A neck and collar join the head to the coat. A yoke fills the gap between the
  collar and the shoulders, the coat is longer at the back, the chest corner is
  flattened, and the head is raised off the neck.
- About one figure in five carries a brown walking cane.
- Stairs are orange (most often), mustard, blue or green, chosen once per
  occurrence. They darken as the sun sets. Pink is no longer used.
- The sun moves slowly from the upper left to the lower right across the run. It
  has a steady halo of six discs, 32 spikes, 16 rays, expanding rings, a ring of 24
  dots and a shaded disc with a rim and highlight. Nothing pulses or flickers.
- When a hill event is picked, kind 300 is nine times as likely as each other kind.
- Fixed: a NaN in the hat dome produced a black streak, and an unused helper
  produced a compiler warning.

### Timed stair walk (`stair_walk`)

- A new effect runs the walker once per 27.5-minute slot, starting at a random
  point in the slot and lasting 50 seconds.
- It has top priority, so nothing blocks it, and it suppresses hill events while it runs.
- With the random hill-event runs it averages about one every 23 minutes, before
  blocking by higher-priority effects. The real rate is lower and has not been
  measured over a long run.

### Autumn and spring

- Autumn shows 40 leaves at the height of the season, up from 16.
- Spring shows 36 cherry blossom petals that drift down with a sway.

### Releases and the release workflow

- The release workflow runs only when started by hand. Pushes and tags do not start
  a build.
- The macOS jobs are enabled. The release job runs when Linux and Windows succeed,
  even if a macOS job fails, and copies only the macOS archives that were built.
- Pushes to `l-space` that should not build are marked `[skip ci]`.
- The default branch of the repository is `l-space`.
- The branch `release-linux-windows` was deleted, both locally and on GitHub.
  Its commit is in `l-space`.
- `v1.0.0` (Linux, Steam Deck and Windows) was released, then deleted because
  its target was `master`.
- `v1.1.0` was tagged on `a8d2c04` as of 2026-12-15. Its build was in progress,
  and no release existed yet at the time of writing.
- Build scripts for the Linux package are in `dev/build/`, with notes in `dev/build/README.md`.

### Conway / Life seeds

- Five seed patterns were added (kinds 20 to 26, after the two Gosper guns):
  Pentadecathlon, lightweight spaceship, R-pentomino, Acorn and Pulsar. Each was
  checked with `dev/tools/life_check.py` before it went in.
- Diehard, Toad, Beacon and Glider were dropped. Diehard dies after about 130
  generations, and the other three were too small to read on screen.
- Seeds are drawn at about a third of the screen height, lifted toward white and
  drawn opaque. They use a narrow gold-to-red band, not the full rainbow.

### Fractal kinds (demoscene 72-77)

- Added six fractal kinds, numbered 72-77 in the demoscene effect. They are
  appended after the gallery, so no existing kind changed number.
- Four tried candidates were removed before release: a sine fractal, an
  exponential fractal, and a sine Julia set. They were mostly empty or chunky,
  and an exponential Julia set was also too sparse.
- The rabbit and spiral Julia sets look close to existing Julia kinds, so they
  are distinct but related.

### Tools

- `dev/tools/draw_life.sh FIRST LAST` renders Life kinds offscreen, without the
  clock cards in the way.
- `dev/tools/life_check.py` simulates a seed pattern and reports its period and
  population.
- `dev/tools/draw_fractal.sh FIRST LAST` renders fractal-gallery kinds offscreen.
