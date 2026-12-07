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
`gluqlo -effect demoscene:KIND -seed 3` to preview an effect. There are 313 visual kinds across the
whole program.
