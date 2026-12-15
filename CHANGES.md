# Changes

This file summarizes the user-facing changes made during this development session.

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
- There are 72 `demoscene` effects:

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
