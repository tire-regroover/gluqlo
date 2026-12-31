# Retro kind 11: Pelham 1-2-3 (added 2026-12-29)

Factorio rail logistics x The Taking of Pelham 1 2 3 (1974). Reference art in
`dev/captures/pelham/` (owner-dropped: two Factorio network shots, one desert
close-up, one B&W 1974 press photo). Palette roles appended AFTER the C64 block
(CP_RAIL_*, CP_PEL_*); cine_palette grew to [224]. Enum order == rgb rows, as always.

## The no-glitch rule (owner, repeated 4x)
Trains and characters must NEVER render as scattered parts ("legs out here and the
body over here"). Implementation: the consist is ONE rigid body — every car is
sampled from the SAME arc-length parameterisation (`pel_point(s - offset)`) at a
fixed spacing behind the head, and every sprite is drawn from a single origin with
fixed offsets. The ONLY permitted disassembly is the deliberate run-over gag
(beat 5: runner struck, scatters, reassembles, tips his cap).

## Structure (src/retro_gallery.c, appended before render_retro_gallery)
- `pel_loop[]` closed rounded loop + `pel_spur[]` dead-end spur in world coords;
  `pel_init/pel_seg/pel_total/pel_point(s,&x,&y,&dx,&dy)` arc-length sampler (wraps).
- `pel_car(ox,oy,dx,dy,L,W,kind,camx,camy)`: rigid vehicle box from one origin.
- `pel_track(pts,n,camx,camy)`: ballast+sleepers+rails streamed along arc length.
- `pel_bust_blue/pel_bust_motorman`: monochrome busts, one origin each; pose 1 = sneeze.
- `pel_grain`: film grain + occasional vertical scratch over the BW cuts.
- `pel_bar`: SPLIT bar — Factorio stop panel left (STOP PELHAM 1-2-3, WAIT countdown,
  cargo chips, signal lamps), MTA dispatch right (train ID, occupied-block strip,
  $1M T-minus clock, local date).
- 90 s, 6 beats: 0 wait+run (grass), 1 BW cab cut (gun), 2 desert run (camera tracks
  head: camx=hx-160, camy=hy-78), 3 NO PATH hostage wagon on the spur, 4 BW cut
  (sneeze), 5 run home + runner gag. Duration entry 90000 appended.
- Counts: RETRO_KIND_COUNT 12, RETRO_GALLERY_KIND_COUNT 12. RETRO_NEW_KINDS stays 9
  (it marks the FIRST new index, not the count).

## Gotchas hit (so future-me doesn't)
- A new scene MUST call `cine_build_palette()` at entry — without it every index is
  black and the harness renders the clear colour (cost one confused black capture).
- `make clean` DELETES committed test binaries dev/tools/test_{cine_ttf,fling_physics,
  scene_step} -> `git checkout --` them after a clean build or `make test` breaks.
- Adding a kind without a GLUQLO.md §6a row makes test_effect_info assert-fail
  ("Unknown kind"): document the row FIRST, then `python3 dev/tools/gen_effect_info.py`,
  then --check both generators.
- Dark sprites on dark grass vanish: the runner needed light-shirt BW4 + 3px parts.
- Sand speckle must be single-pixel (h2%41/%53), not block patches — the desert ref
  is fine-grained. Grass keeps 4px patches + fine speckle.
- Harness: rebuild /tmp/draw_retro with the draw_retro.sh objcopy+g++ line (it gets
  cleaned from /tmp); `SDL_VIDEODRIVER=dummy /tmp/draw_retro 11 11 OUT PHASE 640x480`.

## OWED REWORK (owner asked 2026-12-31, NOT done — parked)
- The train must become a SUBWAY train in a DENSE URBAN CITY — the whole scenery
  rebuilt. Currently it's the pastoral Factorio mashup (olive grassland, desert sand,
  teal pond, catenary poles). The no-glitch rigid-consist rule and the arc-length
  sampler stay; the WORLD around the track changes to urban subway. Use subagents.
- The cab cuts (Mr Blue, motorman, sneeze) and the split bar are the film half — keep.

## Owner asides parked for later
- *Motorman* by David Ohle is a book the owner likes — candidate future source
  material; explicitly "save that for later", not this task.
