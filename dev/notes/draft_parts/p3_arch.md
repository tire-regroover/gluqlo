## 3. How it works

### 3.1 Rendering pipeline

The clock is two flip cards drawn with SDL3 and SDL_gfx. `render_digits` does the flip,
`render_clock` drives each frame, and a minute change runs a 260 ms flip. `render_backdrop` builds a
cached base (sky, nebula, clouds, three ridge layers) and draws the dynamic layers every frame, in
this order:

1. Season and weather tint.
2. Atmosphere, demoscene, weather, alien weather, world jump.
3. Sun, stars and birds — four background flocks of ten, left to right in V-formation, each on its
   own flap rhythm and start offset so they never arrive together (`src/backdrop.c`).
4. Fleet battle, background battle, flyby, dogfight, rare sky, long scene, hill event, stair walk.
5. Autumn leaves, cherry blossoms, rain, snow, warm overlay.

After the cards, `render_clock` draws card-local rain and snow, the foreground event and the screen
fade.

**Orientation crossfade (Android).** Every visible frame is snapshotted just before present
(`SDL_RenderReadPixels`). On resize, `orientation_transition_begin()` runs before `layout_clock()`:
for 300 ms the old frame is drawn letterboxed at its old aspect, fading out over the new layout with
a smoothstep curve while the main loop switches to `SDL_WaitEventTimeout(…, 16)`. Capture pauses
while hidden; unavailable readback falls back to the instant switch. Desktop keeps the instant
switch — no continuous capture cost (`src/clock_render.c`).

### 3.2 Scheduled effects

Each scheduled effect is an `EffectSpec` in `src/scene_core.c`: name, cycle, gate, duration, fades,
group, priority, optional `accept` predicate. Effects are pure functions of scene time
(`scene_time()` = SDL ticks + a per-launch offset):

1. Pick a slot: `ticks / cycle`.
2. Hash the slot into a seed.
3. Gate on `seed % N` — a slot runs only when the result is 0, so gate N means about one slot in N;
   gate 0 means every slot.
4. Run the `accept` predicate, if any.
5. Fade in and out over the window.

There is no state. Each launch starts at a different point in the season, weather and effect
schedule (`scene_offset`); `-seed N` makes it reproducible and `-effect` starts at slot 0. Because a
slot's outcome depends only on its number, the future is already decided — the info overlay's
**Next** box (§2.4) simply reads it.

**Groups and priority.** Effects in the same group never overlap; a lower-priority effect skips its
whole slot if a higher-priority one runs during it. Lower number wins.

- `GROUP_TAKEOVER`: world jump and stair walk (0) → alien weather (1) → long scene (2) → atmosphere,
  demoscene, life, retro, trees (3) → hill event (4).
- `GROUP_SKY`: fleet battle → background battle → rare sky → dogfight → battle flyby.

**Accept predicates** (`rare_sky_accept`, `atmosphere_accept`, `demoscene_accept`, `life_accept`,
`retro_accept`, `trees_accept`) make quiet slots genuinely empty so they do not block other effects.