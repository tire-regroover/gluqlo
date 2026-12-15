# Gluqlo L-Space: documentation

This is the single reference for L-Space: what it is, how to build and run it, how the code
is organised, what every effect is, how releases work, and what changed and when.

It replaces `CHANGES.md` and `NOTES.md`. Keep it current: when a change is made, update the
relevant section and add a dated entry to the change history at the end.

Counts in this document were taken from `./gluqlo -effect list` and the source constants,
at the date shown in the change history.

---

## 1. Overview

L-Space is a flip clock that sits inside a night landscape. Things happen behind the clock:
seasons and weather, rare sky events, hill events, battles, demoscene effects, fractals and
Conway's Game of Life.

It is a fork of [Gluqlo](https://github.com/alexanderk23/gluqlo) by Alexander Kovalenko, an
SDL remake of the [Fliqlo screensaver](http://9031.com/goodies/#fliqlo). Gluqlo is based on
[noflipqlo](https://github.com/bhm/noflipqlo) by Jacek Kuźniarski. The flip cards and flip
animation come from those projects. Everything behind and around the cards is new in this
branch. It is not affiliated with, or endorsed by, the upstream project.

---

## 2. Building, installing and running

### Requirements

- SDL3 and SDL3_ttf (SDL 3.4.22 and SDL_ttf 3.2.2 are what CI builds)
- Fontconfig
- PangoCairo (script shaping and font fallback)
- XScreenSaver (optional, X11)

### Build

    sudo apt-get install build-essential pkg-config libsdl3-dev libsdl3-ttf-dev \
        libfontconfig-dev libpango1.0-dev fonts-noto-core fonts-noto-cjk
    make

Install system-wide with `sudo make install`.

### Run

    ./gluqlo -w 1024 -h 768 -ampm        # windowed, 12-hour clock
    ./gluqlo -effect list                # list effect names and kind ranges
    ./gluqlo -effect NAME                # show one effect only, repeating
    ./gluqlo -effect NAME:KIND           # show one sub-kind only
    ./gluqlo -seed N                     # reproducible start point

Examples: `./gluqlo -effect demoscene:72 -seed 3`, `./gluqlo -effect life:24 -seed 3`.

Bad options exit with status 1.

---

## 3. How it works

- The clock is two flip cards drawn with SDL3 and SDL_gfx. `render_digits` does the flip,
  `render_clock` is the per-frame driver, and a minute change runs a 260 ms flip.
- `render_backdrop` builds a cached base (sky, nebula, clouds, three ridge layers) and then
  draws the dynamic layers each frame.
- Draw order in `render_backdrop`:
  1. Season and weather tint.
  2. Atmosphere, demoscene, weather, alien weather and world jump.
  3. Sun, stars and birds.
  4. Fleet battle, background battle, flyby, dogfight, rare sky, long scene, hill event
     and stair walk.
  5. Autumn leaves, cherry blossoms, rain, snow and warm overlay.
- In `render_clock`, after the cards: card-local rain and snow, the foreground event and the
  screen fade.

### Scheduled effects

Every scheduled effect is an `EffectSpec` in `src/scene_core.c`: name, cycle, gate, duration,
fades, group, priority and an optional `accept` predicate. Effects are pure functions of scene
time (`scene_time()`, SDL ticks plus a per-launch offset):

1. Pick a slot with `ticks / cycle`.
2. Hash the slot into a seed.
3. Gate on `seed % N`, and run the `accept` predicate if there is one.
4. Fade in and out over the window.

There is no per-effect state. Each launch starts at a different point of the season, weather
and effect schedule (`scene_offset`). `-seed N` makes that reproducible; `-effect` starts at 0.

**Groups and priority.** Effects in the same group never overlap. A lower-priority effect skips
its whole slot when a higher-priority effect of the same group runs during it:

- `GROUP_TAKEOVER`: world jump > alien weather > long scene > atmosphere/demoscene/life >
  stair walk > hill event.
- `GROUP_SKY`: fleet battle > background battle > rare sky > dogfight > battle flyby.

**Accept predicates.** `rare_sky_accept`, `atmosphere_accept`, `demoscene_accept` and
`life_accept` make "quiet" slots genuinely empty, so they no longer block other effects.

### Season and weather

Seasons last 5 minutes each (spring, summer, autumn, winter) and blend over the last 20 seconds.
Weather changes every 65 seconds from a table of ten levels (sunshine, rain, snow, clouds, fog,
wind, lightning and aurora). Rain and snow never fall together: a change between them fades one
out before the other fades in.

---

## 4. Effect catalogue

From `./gluqlo -effect list`:

| Effect | Kinds | Notes |
| --- | ---: | --- |
| `alien_weather` | 5 | Falling alien particles, always downward |
| `world_jump` | 4 | |
| `long_scene` | 7 | Kind 0 is the hill garden |
| `rare_sky` | 311 | Kinds 0-22 are 3 classic visuals; 23-310 are individual events |
| `atmosphere` | 4 | Aurora, flash, eclipse, solar flare |
| `demoscene` | 86 | See section 5 |
| `life` | 27 | 20 rule kinds and 7 seeds; see section 6 |
| `foreground` | 4 | |
| `screen_fade` | 1 | |
| `battle_flyby` | 6 | |
| `background_battle` | 5 | |
| `fleet_battle` | 6 | |
| `dogfight` | 6 | |
| `hill_event` | 311 | Kind 300 is the stair walker; see section 7 |
| `stair_walk` | 1 | The walker on its own hourly-ish schedule; see section 7 |

Spaceship events are rare: fleet battle gate 6, background battle gate 9, battle flyby gate 6,
dogfight gate 4. Measured over 48 hours of scene time, starts per hour roughly halved after
the gates were raised. Blocking by higher-priority effects means gates are not simply doubled,
so re-measure after changing any gate.

---

## 5. Demoscene (86 kinds)

Kinds are numbered in four bands:

| Kinds | Band | What it is |
| --- | --- | --- |
| 0-31 | Classic | Plasma, star tunnel, vector torus, raster waves, perspective grid, amber oscilloscope, wireframe terrain, cube tunnel, data rain, copper bars, vectorball, checkerboard floor, rotozoom, fire, branching lightning, moiré rings, double helix, particle starbursts, kaleidoscope, 3D fractal tree, icosahedron, dot tunnel, particle swarm, polar rose, glyph scroller, lens flare, spectral grid, curved-blade pinwheel, vector city, a power-morphing Mandelbulb (29), rotating Sierpinski tetrahedron (30), rotating Menger sponge (31) |
| 32-51 | Fractal gallery | Escape-time fractals drawn as a block grid: Julia lace, Burning Ship, Tricorn, Celtic and Buffalo Mandelbrot, Perpendicular, Phoenix, Spider, Nova (cubic, quartic), Magnet II, Multibrot (3, 4, 5), Burning Ship Julia, Celtic Julia, Newton basins (cubic, quartic), complex logistic map, orbit-trap Mandelbrot |
| 52-71 | Line-art gallery | Chromatic ribbon field, Lissajous knot, three-orbit atom, petal rosette, hyperspace portal, sweep radar, neon spectrum, orbital rings, meteor shower, square mandala, spirograph knot, twelve-ray compass, elliptic pulse tunnel, eighteen-ray bloom, interference ribbons, hexagonal orbit field, five-planet orbits, wireframe cube, segmented equalizer, standing-wave grid |
| 72-81 | Fractal additions | Multibrot power 5, Lambda, Newton basins for z⁵−1, rabbit Julia, spiral Julia, power-5 Julia, dragon Julia, Lissajous morphing Julia, Mandelbar cubic, dendrite Julia |
| 82-85 | Line-art additions | Spiral galaxy, concentric wobble rings, constellation web, hexagon tunnel |

Demoscene effects run for about 28-32 seconds. The fractal-torus rare sky event also runs for
about 28-31 seconds.

The fractal gallery (`render_fractal_gallery` in `src/scene_gallery.c`) uses `fractal_escape()`
with a fixed iteration limit and palette cycling. Kinds 72-81 were appended after the gallery so
that no existing kind changed number.

---

## 6. Conway / Life (27 kinds)

- Kinds 0-19 are Birth/Survive rule variations (Conway, HighLife, Seeds, Day & Night, Maze,
  Replicator, Anneal, Coral, Gnarl, Fredkin and others). A rule grid evolves every 170 ms from a
  seeded start.
- Kinds 20-26 are seed patterns, each run with Conway's rules and a faster or slower
  generation interval:

| Kind | Seed | Behaviour |
| ---: | --- | --- |
| 20 | Gosper glider gun | Fires gliders |
| 21 | Gosper gun bank | Three by three gun arrangement |
| 22 | Pentadecathlon | Period 15 |
| 23 | Lightweight spaceship | Moves; period 192 |
| 24 | R-pentomino | Grows for hundreds of generations |
| 25 | Acorn | Grows for hundreds of generations |
| 26 | Pulsar | Period 3, 48 cells |

Seeds are drawn at about a third of the screen height, lifted toward white and drawn opaque, in
a narrow gold-to-red band (not the full rainbow). Diehard, Toad, Beacon and Glider were tried
and dropped: Diehard dies after about 130 generations, and the others were too small to read.

`dev/tools/life_check.py` simulates a candidate pattern on a torus and reports its period and
population. Every seed in the table was checked with it before it went in.

---

## 7. Hill events and the stair walker

- `hill_event` has 311 kinds. Kind 300 is the stair walker, chosen 9 times as often as each
  other kind when a hill event is picked.
- The walker is a charcoal figure in one of 20 hat designs, chosen once per occurrence. The hat
  is all black, has no band, and is tilted 14 degrees. About one figure in five carries a brown
  walking cane.
- The feet alternate, each planted on alternate treads and hovering above them, so the walk never
  touches the stairs. The walker starts standing on the top step, pauses through the 4-second
  fade-in and about one more second, then walks.
- Stairs are orange (most often), mustard, blue or green, chosen once per occurrence and darkened
  as the sun sets. The sun crosses the sky slowly, with a steady halo, spikes, rays, expanding
  rings, a ring of dots and a shaded disc. Nothing pulses or flickers.
- `stair_walk` is a separate timed effect: one run per 27.5-minute slot, starting at a random point
  in the slot and lasting 50 seconds, at top priority. Averaged with the random hill-event runs it
  comes to about one every 23 minutes before blocking. The real rate is lower and has not been
  measured over a long run.

---

## 8. Sky, ships and other scenes

- **Rare sky** has 311 kinds (`sky_event_kinds[]`). Kinds 43-50 include hot air balloons, geese,
  a meteor shower, triangle lights, a skywriting loop, a sky whale, a storm cell and an eclipse.
  Kinds 301-310 are the most recent additions: moon-whale, paper-lantern flotilla, ringed planet,
  aurora ribbons, brass skyship, constellation dragon, moon jellyfish, wind-up star clock,
  crescent observatory and phoenix.
- **Ships and battles.** Ships are polygon designs (`ship_designs[]`) painted in bands of light
  and drawn opaque, then blended back at `SHIP_OPACITY`. Nine weapons (`weapon_specs[]`): pulse,
  beam, plasma, mass driver, flak, missile, swarm, torpedo and rail. `fleet_battle` places ships
  with `fleet_pose()`, and the losing fleet loses ships one at a time. `dogfight` and
  `background_battle` share `render_dogfight()`, where a chaser fires on a leader and one volley
  hits.
- **Weather particles.** Rain streaks lean the way the drop drifts. Alien weather falls down and
  leans right for every kind, so nothing falls sideways or rises.
- **Autumn and spring.** Autumn draws up to 40 leaves at the height of the season; spring draws up
  to 36 cherry blossom petals that drift with a sway.

---

## 9. Typography and the clock

- **Digits** (`get_digit_glyph_texture()`, `get_digit_pair_gap()`, `blit_digits()`): each glyph
  measures its alpha-weighted centre of mass, average sidebearings and a 64-bin vertical edge
  profile, so single digits are optically centred and pairs are kerned against `"00"`.
- **Date** (`render_date_surface_with_spacing()`, `resolve_date_font_path()`): uses the system
  `LC_TIME` locale for weekday and month names where supported. It uses the bundled Chakra Petch
  Bold for Latin text and PangoCairo/Fontconfig fallback for other scripts. If the locale cannot be
  rendered, the clock shows `YYYY · MM · DD`. `GLUQLO_DATE_FONT` overrides the font.
- Previews: `dev/captures/date_font_choices.png`, `date_font_more_options.png`,
  `date_font_more_options_chakra_bold.png`, `date_font_languages.png` and
  `date_style_iso_preview.png`.

---

## 10. Development

### Adding an event

- **Sky or hill event:** write the function above the `NEW_SKY_EVENTS_ABOVE` or `NEW_HILL_EVENTS_ABOVE`
  marker, add it to the table above `NEW_SKY_KINDS_ABOVE` or `NEW_HILL_KINDS_ABOVE`, and bump
  `RARE_SKY_KINDS` or `HILL_EVENT_KINDS`. A `static_assert` fails the build if they disagree.
- **Scheduled effect:** write `render_xxx()` starting with `effect_window()`, add an `EffectSpec`
  in `scene_core.c`, add it to `effect_table[]`, and call the renderer from `backdrop.c`.
- **Gallery kind:** append it at the end of its band so existing kinds keep their numbers, then
  update the count constant and the `static_assert`.

### Harnesses

All of these draw offscreen, so kinds can be judged without the clock cards in the way. They need
the Xvfb virtual display (`DISPLAY=:90`).

- `dev/tools/check_event.sh sky|hill KIND [seconds]`: runs one kind on the virtual display and saves a screenshot.
- `dev/tools/draw_sky.sh FIRST LAST`: draws rare-sky kinds mid-screen at full size.
- `dev/tools/batch_sheet.sh`: contact sheet for a range of hill kinds.
- `dev/tools/draw_life.sh FIRST LAST`: Life kinds, with a labelled contact sheet.
- `dev/tools/draw_fractal.sh FIRST LAST`: fractal-gallery kinds, with a contact sheet.
- `dev/tools/life_check.py`: simulates a Life pattern and reports its period and population.

Screenshots: `xwd -root` on `DISPLAY=:90`, cropped to the 1024×768 window at (128, 16), then converted
with Pillow. ImageMagick is not installed on this machine.

Check that a binary is fresh before judging a change: a stale binary once made a change look like it
had no effect.

### Tests of the schedule

`effect_window()` can be called directly. A harness linked against `gluqlo.o` (with its `main`
renamed) can count runs over a range of scene time. This is how the stair walk slot was checked.

---

## 11. Build, release and repository workflow

### Branches and remote

- Work happens on `l-space`, the repository's default branch on GitHub. `master` is upstream's
  branch and is not used for releases.
- `release-linux-windows` was a temporary branch. It was merged into `l-space` and deleted.

### Pushing

- Push code changes to `origin l-space` after checking the build with `make`.
- Add `[skip ci]` to commit messages for code pushes, so no build starts.
- Do not push tags (`v*`) or start release builds unless a release has been requested.

### The release workflow

`.github/workflows/release.yml` builds five packages:

| Package | Runner | Status |
| --- | --- | --- |
| `linux-x86_64` | ubuntu-24.04 | Builds |
| `steamdeck-x86_64` | ubuntu-22.04 | Builds (older glibc) |
| `windows-x86_64` | windows-latest, MSYS2 UCRT64 | Builds |
| `macos-x86_64` | macos-15-intel | Has failed: Homebrew can no longer build some dependencies for Intel macOS. The release job tolerates it. |
| `macos-arm64` | macos-15 | Not yet confirmed to pass |

- **Triggers:** manual start only (`workflow_dispatch`). Pushes and tags do not start a build.
- **Release job:** runs when Linux and Windows succeed, even if a macOS job fails. It copies whichever
  archives exist to `downloads/<ref>/` on `l-space`, and creates a GitHub release when the ref is a tag.
- **Making a release:** push the tag yourself, then start the workflow on it:

      gh workflow run release.yml -R tire-regroover/gluqlo --ref vX.Y.Z

  or use **Run workflow** on the Actions page and pick the tag.

### Local Linux package

`dev/build/build_linux.sh` builds and packages the Linux archive locally, with a launcher script
in place of `patchelf`. `dev/build/build_all.sh` runs it and lists the packages that need CI.
Notes are in `dev/build/README.md`.

---

## 12. Change history

Newest first. Earlier work is described by topic, since the session log did not keep dates.

### 2026-12-15

- **Line-art additions.** Four demoscene line-art kinds (82-85) were appended: a spiral galaxy,
  concentric wobble rings, a constellation web and a hexagon tunnel. `draw_lineart.sh` was added.
- **Fractal additions.** Ten fractal kinds (demoscene 72-81) were appended. Six went in first; four more
  (dragon Julia, Lissajous morphing Julia, Mandelbar cubic and dendrite Julia) followed once the
  earlier candidates were checked on screen. Earlier candidates
  (sine, exponential and their Julia sets) were removed for being empty or chunky. The rabbit and spiral
  Julia sets are distinct but related to existing kinds. `draw_fractal.sh` was added.
- **Life seeds.** Five seeds were added (kinds 22-26 of the Life gallery, after the two Gosper guns:
  Pentadecathlon, spaceship, R-pentomino, Acorn, Pulsar), checked with `life_check.py`. Diehard, Toad,
  Beacon and Glider were dropped. Seeds were scaled up and lifted toward white. `draw_life.sh` was added.
- **Stair walker timing.** `stair_walk` was added as a timed effect: one run per 27.5-minute slot,
  priority 0. The hill event's own walker now pauses on the top step for about one second after its
  4-second fade-in.
- **Cane.** The cane shaft was lengthened to 3 units.
- **Autumn and spring.** Autumn leaves went from 16 to 40. Cherry blossoms were added (36 petals).
- **Releases.** The release workflow became manual-only. macOS jobs were enabled, and the release job
  tolerates a macOS failure. `v1.0.0` was released and then deleted (its target was `master`). `v1.1.0`
  was tagged on `a8d2c04`, and its build was still running when this was written.
- **Default branch.** Changed to `l-space` on GitHub.
- **Documentation.** `CHANGES.md` and `NOTES.md` were merged into this file.

### 2026-12-14 and earlier (summarised)

- **Hill event 300 (stair walker).** The walker was built up over many iterations: stick figure to a
  solid silhouette, hats and then a 20-design hat set, hands from fists to angular blades, black desert
  boots, a neck and collar with a yoke, a raised head, a longer coat, a flattened chest corner, the
  sun from a splatter field to a steady halo and rays, and stairs from one shade to a per-occurrence
  colour (orange, mustard, blue or green, never pink). A NaN in the hat dome that drew a black streak was
  fixed.
- **Demoscene.** Grew from 32 kinds to 72, with a fractal gallery (kinds 32-51), a line-art gallery
  (52-71) and the new fractal additions (72-77).
- **Conway / Life.** Grew from 20 rule kinds to 22, with two gun seeds.
- **Rare sky and hill events.** Rare sky reached 311 kinds and hill events 311, including 10 new rare-sky
  events (kinds 301-310) and 10 new hill events.
- **Clock and date.** Chakra Petch Bold was selected; locale-aware date text and multilingual font
  fallback were added; the optional card shadow was tried and removed.
- **Ships and weapons.** Polygon ship designs, nine weapons and the fleet, dogfight and flyby battles.
- **Weather and season.** Season and weather schedule, rain and snow that never overlap, and alien
  weather that always falls down.
- **Effect scheduling.** Groups, priorities, accept predicates and the `-effect` and `-seed` options.

---

## 13. Known issues and open items

- The bodies of the moved `sky_event_NN()`, `render_world_jump()` and `render_long_scene()` keep the
  extra indentation they had when they were branches of one large function.
- Performance: every 100 ms frame redraws all dynamic layers with SDL_gfx. `GLUQLO_PROFILE=1` logs slow
  frames.
- `long_scene` can still run alongside rare sky events and battles, because they are in different groups.
- The stair walker's real hourly rate is unmeasured, because blocking by higher-priority effects is not
  included in the estimate.
- The macOS Intel build fails in the Homebrew dependency step and is tolerated by the release job. The
  arm64 build has not yet been confirmed.
- Everything has been checked on a virtual display (Xvfb) and offscreen only, not on a real screen.
- Life seeds and fractal additions have been checked as still frames, not over a full run.
- `preview.png` is an earlier typography capture with the English date text and `DejaVu Sans Bold`.
