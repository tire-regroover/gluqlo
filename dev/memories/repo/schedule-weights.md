# Family schedule weights + the big Life library (2026-12-31)

## The weighting mechanism (SETTLED)
- `scheduled_visual_kind()` in `src/scene_core.c` (~line 117) picks a FAMILY by the
  `VISUAL_WEIGHT_*` enum FIRST, then a kind uniformly inside it via `(seed>>4)&0xfff`.
  A family's share of scenes = its weight / total, INDEPENDENT of its kind count.
  Adding patterns to a gallery changes WHICH of its scenes play, never HOW OFTEN.
- Weights: atmosphere 2, demoscene 20, fractal 19, life 4, retro 9, trees 7, fish 14,
  moon 8 (total 83). Life ~5% of scenes (owner: "a lot more" rare). The automata are
  seasoning, not the meal — stays true no matter how big the library grows.
- The four `effect_base_duration` mirrors CALL `scheduled_visual_kind` (no duplicated
  formula). Render dispatch + `scheduled_kind_for` already called it, so the Next box
  and Left/Right tour stay consistent automatically (sweep test green).
- Tune the weights in the one enum; nothing else needs to change.

## The Life library: 579 kinds (SETTLED, post-v1.2.9)
Bands (all appended; no kind number ever moves — see kind-index-rules.md):
- 0-96: the original gallery (rules, seeds, mirror, lib 61-85, tiled 86-96).
- lib2 97-126: 30 curated Conway patterns (`dev/tools/curate_life30.py`).
- tiled2 127-140: 14 tile-safe of the 30.
- lib3 141-440: 300 more (`dev/tools/curate_life300.py`).
- tiled3 441-578: 138 tile-safe of the 300.
- Curation filters: B3/S23, bounded (<=60x60, <=400 cells), alive at gen 300 on a torus,
  no die-outs, no still lifes. Patterns embedded as RLE strings (NO runtime zip loading).
- Tiled check (`dev/tools/life_tiled_check.py`): tile with the renderer's GAP=4, simulate
  300 gens, every cell must stay in its home tile +1 halo. Spaceships/growners rejected
  (they march into neighbours). Only tile-safe sources go in the tiled bands.
- Tiled copies use the FINE rule-kind grid (`scale/160`, min 3px cells) — same high
  resolution as the old tiled kinds 86-96, NOT the coarse seed grid.
- Dispatch: `any_tiled = tiled||tiled2||tiled3`; `base` resolves via the SOURCES lists;
  `rule_kind = base` when tiled. `gen_catalogue.py` has BAND_TILED2/LIB3/TILED3;
  `gen_effect_info.py` resolves tiled ranges 86-96 / 127-140 / 441-578 to their sources.

## Life scene durations (SETTLED) — peaks never missed, fast ones bow out
- `life_kind_duration_ms()` in `src/life_gallery.c`, wired via `effect_base_duration`.
- Seed kinds run a generation budget at their OWN ms/gen: oscillators get 2 periods + 20
  margin (periods recovered from the curation manifests — `LIFE_PEAK_GENS[]` table, NO
  re-simulation); active evolvers get 400 gens. Floor 8s, cap 90s.
- Rule kinds and tiled copies keep the base 18s.
- WHY: a fixed 18s cut slow patterns off before the interesting thing happened (a p240
  hassler needs 21.6s for ONE cycle at 90ms/gen). Fast patterns (p2 blinker) shouldn't
  overstay either. Both directions.
- Placement centers the pattern's ACTUAL ink bounds, not its declared RLE box (some
  headers carry empty margin rows/cols that would push the ink off-center).

## CA source collections
- `dev/LIFE/all.zip`: 8794 RLE (Conway). `dev/LIFE/b2s.zip`: 44 .lif (Seeds B2/S).
  Copies also in `downloads/l-space/` (committed). ~9000 patterns total; the embedded
  slice is curated/verified, not exhaustive. Credit: impossible to name everyone —
  the collection is linked in README credits.

## Release state
- v1.2.9 PUBLISHED 2026-12-31 (linux+windows; macos timed out, same as v1.2.8).
- v1.3.0 DRAFT — jumped the gun, owner will say when. The draft tag (ac4f8c7) predates
  the big library; RETAG at the current tip + rebuild before publishing so the binaries
  carry all 579 kinds. `gh release edit v1.3.0 --draft=false` republishes.
- LIFE_NEW_KINDS=97 (all post-1.2.9 life is "new"); -new plays life:97-.