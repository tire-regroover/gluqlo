# v1.2.6 "Externalized: The Font Within"

The font's design leaves the C tables and becomes a real TrueType font — then
moves *into* the binary, so the clock carries its own voice wherever it runs.
Plus a new moon gallery, the fish documentary overhaul, and a Next box that
finally tells the truth.

## The font, externalized and within
- The retro scenes (Faery Tale bar, Batman '89 panel, all four intruder alerts)
  now render from **LSpaceCine5x7.ttf**, embedded in the binary — no font file
  to install, no path to find, nothing to go missing.
- Pixel-exact by construction: 7 pt at a pinned 72 dpi, hinting off, one font
  pixel = one screen pixel. Every glyph is gated against the original bitmap
  tables at build time (`make test`); a drifted font fails the build.
- The old compiled tables retire to test oracle. English and French verified
  on a real Wayland desktop.

## Moon gallery — 12 honest lunar studies (moon:0–11)
- Phase-correct disc: true-ellipse terminator, maria, lit crater rims, Tycho
  rays, limb darkening, libration, earthshine.
- Full moon over sea, phase cycle, harvest moon, torn cloud banks, earthshine
  + Venus, supermoon over city, wolf moon, lunar eclipse, moonrise time-lapse,
  tidal moon, bats over a ruined abbey, cold moon over a frozen lake.
- Photographic pass: gradient skies/seas/ridges, true radial halos, one camera
  grade (horizon cooling, vignette, film grain) across all 12.

## Fish — the documentary overhaul
- 25 kinds now, including two sea cucumbers (180 s each).
- 15 kinds render through the per-pixel material renderer: implicit shaded
  surfaces, species-specific anatomy, seeded materials (`-seed` reshuffles
  cobbles, spots, grain and flora), painted sediment floors, lit kelp.
- The painted scenes stay painted by request: reef night, jelly drift, tide
  pool, octopus den, vents, turtle, eel garden, ice dive, Megapina ROV —
  verified pixel-identical to their originals.
- Barracuda holds station; the wreck sits in proper murk; one camera grade
  over every kind.

## Fixes
- **Next box names the next main scene** — the same one Right arrow plays.
  Battles and sky layers can no longer hijack the preview.
- Left/Right traverse forced `-effect` lists in order (including shuffle).
- Menu tests repaired; whole tree compiles warning-free.

## For future contributors (human or AI)
- `AGENTS.md` at the repo root + `dev/memories/` — the project's portable,
  committed knowledge base: house rules, gotchas, decisions.

**Full Changelog**: https://github.com/tire-regroover/gluqlo/compare/v1.2.5...v1.2.6