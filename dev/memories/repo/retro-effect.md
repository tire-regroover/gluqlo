# Retro effect (added 2026-12-17)

- New effect type `retro` for whole-screen classic-game homages with LONGER scenes: 90-120 s runs
  (RETRO_VISUAL_DURATION = 90000 in scene_core.c) on a 300 s cycle, GROUP_TAKEOVER priority 3.
- Scene code lives in `src/retro_gallery.c`; kind count is `RETRO_GALLERY_KIND_COUNT` in scene_gallery.h
  (plain enum constant, no static_assert needed since it's the only definition). New scenes append at the
  end; dispatch in `render_retro_gallery()`.
- Kind space: retro kinds come from the TAIL of scheduled_visual_kind() (RETRO_START = LIFE_START +
  LIFE_GALLERY_KIND_COUNT), like life. Adding kinds means bumping RETRO_GALLERY_KIND_COUNT only.
- Kind 0 = The Faery Tale Adventure (MicroIllusions 1987): top-down island, Amiga 32-colour EHB palette
  (retro_ehb table), value-noise terrain (smooth_noise), day/night cycle over 60 s, hero walks a 4-waypoint
  loop over 45 s, drifting clouds, compass rose. Night wash kept at alpha 95 so the world stays readable
  behind the clock cards (150 was too dark).
- Offscreen harness: `dev/tools/draw_retro.sh FIRST LAST [PHASE_MS]` — like draw_life.sh but needs
  SDL_VIDEODRIVER=dummy (no Xvfb), because the harness main() fails SDL_Init without it. draw_life.sh
  harnesses run fine without it only when a display exists; dummy is the safe default.
- test_kinds.sh needs Xvfb :90 running first (pgrep -f "Xvfb :90" || start it), else every kind reports
  CRASHED with "Unable to init SDL".

## -sweep semantics change (2026-12-17, commit 17a1582)  — REVERTED same day

- REVERTED (2026-12-17, after 521d32d): user asked for `-effect NAME[:KIND]` to run each showing for the
  effect's DEFAULT duration with a fixed 4 s pause between showings, and `-sweep` back to the OLD behaviour
  (SECONDS = per-kind display time). Implementation now in scene_core.c:
  - effect_cycle(): forced -> `duration + 4000` for plain -effect; forced && forced_sweep_ms>0 (sweep) ->
    old `duration + jitter + 3000`.
  - effect_run(): jitter applied EXCEPT when `forced && forced_sweep_ms == 0` (plain forced must fit the cycle).
  - sweep_window()/sweep_kind_duration()/sweep_kind global DELETED; effect_kind() is back to the original
    time-based `(scene_time() / forced_sweep_ms) % kind_count`.
  - gluqlo.c: sweep validation back to 1..600 (`forced_sweep_ms` as the guard, sweep_given removed).
- Verified with a throwaway C++ probe (link scene objects + gluqlo_nomain.o, drive scene_offset since SDL
  ticks are 0 headless): retro:2 dur=90000 pause=4000; retro:0 dur=40000 pause=4000; sweep 5 kinds 0,1,2,0.
- PROBE TRICK: scene_core.o is C++ (link with g++); EFFECT_DEMOSCENE is static (not linkable), EFFECT_RETRO
  is extern; scene_offset is extern (scene_core.h:54) and drives scene_time() when SDL_GetTicks()==0.

## (old) -sweep semantics change (2026-12-17, commit 17a1582) — SUPERSEDED

- User request: with `-sweep SECONDS`, each kind should run for its DEFAULT duration and SECONDS is the
  PAUSE between kinds (was: SECONDS was the per-kind display time).
- Implementation in scene_core.c: `sweep_window()` walks a per-kind schedule — each kind's slot is
  `sweep_kind_duration()` (effect_base_duration + seeded jitter, hashed like effect_run does) + pause.
  During the pause it returns false so the plain landscape shows. `effect_kind()` returns the static
  `sweep_kind` set by sweep_window(). Hooked at the top of effect_window() when forced && sweep && no
  forced_kind. `effect_cycle()`'s forced branch is now only used for plain `-effect NAME` (no sweep).
- `-sweep 0` now accepted (seconds < 0 check changed from < 1); gluqlo.c tracks `sweep_given` so the
  validation runs even for 0.
- Verified by frame captures on Xvfb: life kind ran ~18s (default), 2s pause (cells=0 frames), next kind;
  retro kind still on screen at 53s (90s default honoured). Analysis trick: count saturated pixels
  (s>0.5, v>0.45) — the sky dominates mean colour, so hue-bin the saturated cells instead.
- gen_catalogue.py: retro is NOT in its generated blocks (only CATALOGUE counts pick it up automatically
  from -effect list). Section 6a and the schedule-table row are hand-written.
- Committed as d342201 "retro effect: Faery Tale Adventure scene [skip ci]" on l-space.

## Kind 1 UI removal (2026-12-17, commit 74772ca)

- User asked to remove the whole bottom UI from retro:1. The `tambry_interface()` function
  (~175 lines: status window, bitmap font, inventory, compass, Talk/Look/Magic buttons, cursor)
  was deleted, and `draw_retro_tambry` now sets `world_h = h` (no split) and no longer calls
  the bar. The world fills the screen; sky/water/sand band fractions are unchanged relative to
  world_h, so they just stretch taller.
- The 5x7 bitmap font glyphs table went with it — if a future scene needs bitmap text, the
  glyph patterns are in git history (commit 74772ca^).

## Kind 1 ground fixes (2026-12-17, commit 4cf2f6e)

- User: "the ground and the hills moving is strange" -> removed scroll_x/scroll_y entirely;
  the diamond lattice is now fixed (row index = screen row, no world_row0 offset) and only
  the hero walks.
- User: "the corners of the tiles look like hills" -> that's the dark SE edge line in
  tambry_diamond meeting at corners. Left in place for now (user stopped testing); if it
  still bothers them, remove the edge line or match it to the fill colour.
- User: "blue water after the grass before the beach" -> the triangular gaps between diamond
  top corners below the sand strip showed the dark background. Fix: draw a grass-coloured
  base box (retro_ehb(22, shade*0.95)) over the whole ground area BEFORE the diamonds, then
  draw the sand strip AFTER the base fill (first attempt drew the base over the sand and
  erased the beach — order matters: base fill, then sand, then diamonds).
- Verification trick: render at two phases, diff with PIL, and classify boundary-row pixels
  into grass/sand/BLUE buckets to count background gaps.

## Kind 2: storybook cinematic (2026-12-17, commit 94d5153)

- User: keep kinds 0-1 as reference (likely removed eventually), change the art style going
  forward. New prompt: 1987 Amiga fantasy RPG cinematic, ~15 s, warm storybook palette,
  dithered shading, NO gradients/AA/3D, 320x200 play area on top + 640x200 text bar below,
  4 scripted beats, one continuous scroll, text only in the bar.
- Kind 2 = draw_retro_cinematic: book_colour() role-based palette (day/dusk pairs, global
  `shift` blend = the "palette swap" lighting), book_dither() 4x4 Bayer between two entries,
  book_knight/villager/cottage/tree sprites with thick outlines, book_text_bar with 5x7 font
  + typewriter reveal + Look/Talk/Magic/Items icons + cursor.
- CRITICAL SDL lesson: SDL_CreateSoftwareRenderer BUFFERS draws; the surface stays black
  until SDL_RenderPresent(renderer) flushes them. Isolated with a minimal test (draw box,
  save BMP: black; add RenderPresent: colour lands). Always RenderPresent before reading
  a software-rendered surface.
- Low-res scaling: render into a small SDL_Surface, SDL_CreateTextureFromSurface on the MAIN
  renderer, SDL_SetTextureScaleMode(NEAREST) + BLENDMODE_NONE, SDL_RenderTexture with src
  rect = lo size, dst = full play area. Fade via SDL_SetTextureColorMod. Do NOT touch
  surface->pixels directly (RenderTarget has no pixels/pitch members).
- Per-kind lengths: retro_kind_duration_ms(kind) in retro_gallery.c {40s, 40s, 15s}, default
  90s for kinds without an entry. Wired into effect_base_duration (normal scheduling, seed-
  derived kind) AND sweep_kind_duration (no jitter for retro). RETRO_VISUAL_DURATION enum
  removed. scene_gallery.h RETRO_GALLERY_KIND_COUNT = 3.
- Grass tiles: hard lit/dark triangle halves read as a harlequin zigzag; softened with a
  mid-tone seam line. Text bar font: cell = panel_h/18 (was /12, messages overflowed).
- The cinematic loops via fmod(time, 15) so -effect retro:2 shows it repeatedly.

## Kind 2 rebuilt on a framebuffer (2026-12-17, commit 1a6ea01)

- User rejected the SDL-primitives version entirely ("i don't like anything about it") and
  supplied a detailed framebuffer spec as a BASIS (not to follow exactly, ignore the gcc/
  standalone-main parts). Rebuilt kind 2 from scratch:
  - CPU-side `cine_framebuffer[320*200]` uint32 RGBA8888, `cine_put/cine_fill` helpers.
  - 64-entry indexed palette `cine_palette[64]` built from an rgb table; every pixel is an
    index. Roles: sky day/amber/indigo, grass 4 tones, path, water, thatch, wall, wood,
    window, mail/tabard/skin/plume, bar colours.
  - 2x2 checkerboard `cine_dither(a, b, amount)` for all shading; no gradients.
  - Sprites as pixel maps: knight 16x32 (2-frame walk), villager 12x24 (greeting arm).
  - Hardcoded 5x7 bitmap font `cine_font[96][7]` (ASCII 32-127), text only in the bottom
    20-px bar, typewriter reveal + blinking block cursor, wraps to a second line.
  - Sky band = 5 dithered stripes; palette INDICES swap day->amber->indigo (no lerp).
  - Ground: 16x16 diamond tiles scrolling with cam; lit top half + dithered bottom half
    (hard two-tone halves read as harlequin; dither the bottom half).
  - Upload: SDL_CreateTexture(STREAMING, 320x200) + SDL_UpdateTexture + RenderTexture with
    NEAREST scale mode; fade via SDL_SetTextureColorMod. Texture created per frame (cheap
    enough; could cache if profiling complains).
- CRITICAL packing lesson: SDL_PIXELFORMAT_RGBA8888 reads a uint32 as (R<<24)|(G<<16)|(B<<8)|A.
  Packing as 0xAABBGGRR (the intuitive "RGBA in a uint32" order) renders PINK. First render
  came out all magenta; fixed by ((r<<24)|(g<<16)|(b<<8)|0xff).
- PALETTE SIZE: `cine_palette` was hardcoded [64]. When adding CP_* colours, the enum (CP_COUNT) and
  the rgb[CP_COUNT][3] table must stay equal-length AND <= the array size. Now enlarged to cine_palette[96]
  (2026-12-17) after adding sun/moon/worm/cat colours pushed CP_COUNT to 69. Adding colours past the array
  size => -Warray-bounds + -Waggressive-loop-optimizations warnings. Keep enum order == rgb row order.
- SCENE PROPS (2026-12-17): sun (light<2, gold disc+rays, top-right ~x250 y6) and moon (night, pale disc
  +craters+bite, top-left ~x66 y6) drawn right after cine_draw_sky. cine_draw_clutter `what` widened to %9u:
  cases 5 daisies, 6 tall weeds (sway), 7 gold+blue cluster, 8 worm-in-hole (CP_WORM, wiggles); default=tuft.
  cine_cat(x,y) orange sitting cat drawn beside the door cottage (pr->d==156) in BOTH depth passes.
  NOTE: clutter draws BEFORE the props_list pass, so a worm/flower landing under a cottage is covered —
  acceptable, but don't expect every one visible every frame.
- The old SDL-primitives kind-2 block (book_* functions) was deleted with sed lines 604-1288;
  it's in git history at 94d5153 if the palette/beat structure is ever needed.

## Kind 2 matched to reference shots (2026-12-17, commit aa55fe8)

- Real Faery Tale Adventure screenshots live in dev/captures/faery/ (key: 3120329-faerytaleadventure001.png).
  LESSON: ask for reference art BEFORE building — the invented look was rejected twice.
- The reference look (what the palette/roles now encode):
  - Grass: vivid green (36,168,44) + dense single-pixel light speckle (88,208,96), world-fixed
    hash lattice ~1-in-11. NOT muted earth tones.
  - Roofs: big FLAT rectangles seen from above, straw panel grid (6x8 px cells) with dark
    shingled eaves strip at the bottom. NOT triangles. Walls = thin front strip with door.
  - Road: packed rounded brown cobbles winding diagonally, widening toward the camera.
  - UI bar: parchment tan (232,214,178), notched border, dark text, stone compass rose with
    red 4-point star at right. NOT a dark strip.
  - Hero: front-view 12x24, red shirt (208,56,40), dark hair, grey pants, orange boots.
    cine_hero() replaced cine_knight(); villager is 10x20, no dir param now.
- Palette roles renamed (CP_GRASS_LIT/MID->CP_GRASS/SPECK, CP_THATCH->CP_ROOF*, CP_MAIL/TABARD->
  CP_SHIRT/PANTS/BOOTS, CP_BAR_*->CP_PARCH*/CP_MENU_*): grep ALL uses incl. dusk_map + slot tables.
- Text "cut off" was twice a false alarm — captures at beat_time 1.5-2.0s caught the 20-chars/s
  typewriter mid-word. Capture near the END of a beat to judge text.
- Hero shadow must hug his feet (knight_y+0..1); an offset of +22 left it floating.

## Kind 2 refined to match screenshots + 90 s (2026-12-17)

- maxresdefault.jpg is the best layout reference: straight VERTICAL cobble road centre-screen, cottages flanking
  it, full UI bar. cine_draw_path rewrote: road = fixed world column at CINE_W/2, camera tracks world y
  (cam_y = -scroll), cobbles/props stream toward viewer. Props: py = yc + (scroll - sc) per prop.
- Cottages per maxres: cream waffle-grid roof (7x6 px cells, brown lines, dark back ridge) + stacked brown
  shingle rows (the front slope) + thin wall. Roof palette brightened to tan (224,188,132).
- UI bar 20->44 px (CINE_BAR_H): parchment panel (188 px wide, 3-line wrap + stat line "Str: 8 Lek: 6..."),
  5x2 button grid rows<3 blue else green, stone compass r=17: diamond slab, red star arms, diagonal black
  points, N/E/S/W letters.
- 15 s -> 90 s, 6 beats: 0-12 walk, 12-26 town appears, 26-42 door+villager, 42-58 second exchange,
  58-74 turn north (castle silhouette, window glow), 74-90 night + stars. scroll = t*8, hold 208 during
  dialogue (26-58), resume after 58. light: 0 day <12, 1 amber <42, 2 indigo after.
- cine_draw_ground/cine_draw_path now honour `light` (grass/water darken at night) — previously (void)light,
  night grass stayed day-bright. Hero named Julian in narration (game's protagonist).
- cine_draw_pond deleted (unused after the rewrite).

## Kind 2 horizon/hero/scenery refinement (2026-12-17)

- Trees "floated from the sky": added `static int cine_clip_y0` global, checked in cine_put
  (`y < cine_clip_y0` -> skip). Set to ground_y0 around prop drawing, 0 otherwise. Props now
  pop in over the horizon. ground_y0 = CINE_SKY_H+10 = 30.
- Tree-on-roof overlap: draw trees/rocks FIRST, then cottages (cottages occlude). Reordered
  the two loops inside the clip block.
- Road recoloured to reference: dark-grey cobbles (CP_STONE bed, CP_STONE_LIT tops) + light-grey
  stone curbs on both edges. Not brown. dusk_map now remaps CP_STONE/CP_STONE_LIT.
- Hero = Julian: added a short sword at his left side, drawn AFTER the body in cine_hero (grip
  CP_WOOD rows 10-12, blade CP_STONE_LIT rows 13-21, at x+12). Kept the 12x24 body (a full
  sprite-table rewrite via replace_string_in_file FAILED on whitespace — appended instead).
- Narration matched to game: beat0 "Julian started the journey in his home village of Tambry.
  It was morning." Beats: 0-14 morning(home), 14-28 road+town, 28-44 door, 44-60 exchange2,
  60-76 turn north, 76-90 night. light: 0 morning/day <28, 1 amber <60, 2 indigo after.
- scroll: time<14 slow (time*1.2, lingering at start), 14-28 fast (*9), 28-60 hold 143, >60 *9.
- Cottages: added smoke param (cine_cottage now 7 args) — chimney + drifting puff column keyed
  off SDL_GetTicks()/180. 3 houses spread so none overlap: {sc,yc,x,w,h} = {143,58,24,50,40},
  {120,26,96,44,34}, {150,40,-70,48,38}. villager x uses road_cx+houses[0].x+.. (was +20).
- Harness renders 640x480 = 2x the 320x200 buffer; crop at 2x logical coords to zoom a sprite.

## Kind 2 instant pop-in / no overlaps / more scenery (2026-12-17)

- "Pop in over the horizon" = the prop must appear FULLY FORMED in one frame, body straddling
  the horizon, not grow out of it. Gate: hide while `feet - height < CINE_SKY_H`; clip at
  CINE_SKY_H (not ground_y0) so canopies overlap the horizon + water band but never the sky.
- Overlaps must be STRUCTURAL, not hash-random luck. Depth maps 1:1 to screen rows, so:
  cottages same-side need depth spacing > height (used >=46); trees depth spacing > tree height
  (used 40). Buildings in inner bands (gap 40-52 from road centre), trees in OUTER screen lanes
  (x=6/26 left, mirrored right) so the two never collide. Draw trees first, cottages after.
  (An earlier "clash skip" loop starved the verges of trees — fixed by separating lanes/bands.)
- Door cottage depth must put its feet on the hero's row (feet = ground_y0 + scroll - d; with the
  hold scroll=252 and hero_feet=ground_y0+96 -> d=156). Otherwise a cottage slid under the hero
  and he + the villager stood ON A ROOF during dialogue. Track door_feet/door_x from the table.
- Steady pace: scroll = time*9 (no slow lingering at the start), hold 252 for 28-60, then +9.
- 15 cottages spread over the whole route + ~18 trees/verge. Narration rewritten to match the
  on-screen scenery and the game's own opening line.
- Reusable check: capture at each beat END (typewriter) and zoom the door area at 5x.

### Pop-in height and slide-off-bottom (later, same day)

- User: pop in "a bit higher" AND "move off the bottom, don't disappear partway down".
- Added `CINE_POP_Y = 8` (above the sky band) used for BOTH the visibility gate and the clip
  (`cine_clip_y0 = CINE_POP_Y`). Props now materialise higher on the horizon.
- Bottom cull changed from `feet > CINE_PLAY_H + N` (a hard pop-out mid-screen) to
  `feet - height >= CINE_PLAY_H` so a prop travels fully down and off. It needs a SOLID bar
  backdrop or it peeks through the compass/panel gaps: `cine_draw_text_bar` now fills the whole
  bar rect with CP_STONE_DARK before drawing the panel/buttons/compass.

### Sword + variety (same day)

- 1-px blade read as a "cane". Sword now: gold pommel+guard (CP_WINDOW_GLOW), wood grip,
  crossguard bar sx-2..sx+2 with outline tips, 2-px blade (CP_WHITE edge + CP_STONE back +
  CP_OUTLINE outer), tapering point. Zoom at 7x to confirm.
- cine_tree(x,y,size,kind): 0 round broadleaf (short trunk size/2), 1 fir = ONE solid triangle
  (stacked tier triangles rendered as thin spikes — don't), 2 oak = 3 overlapping blobs via
  CINE_LEAF macro. Kind cycles k%3, spacing 46 > tallest tree.
- cine_cottage(...,style): 0 cream waffle thatch, 1 red townhouse (vertical ribs every 4px +
  2 course lines), 2 stone (grey slate grid, wall_h = h/2, TWO window rows, no timber beam).
  New palette: CP_ROOF_RED/RED_LIT/RED_DARK inserted after CP_ROOF_LINE — keep the rgb table
  rows aligned with the enum or every colour after them shifts!
- Building table now 13 entries alternating the three styles, depth spacing >=46 same-side.
- CINE_POP_Y lowered to 2 (top of sky band) so props pop in higher.

### Amiga Topaz font + date plate + scroller width (2026-12-17, commit 2064010)

- UI font FINAL STATE (2026-12-17, after several rounds): the VERY FIRST event font = commit 7a5e1bce, restored
  verbatim into `dev/tools/cine_font_5x7.inc` (cine_font[96][7], low 5 bits, 0x10>>col), drawn CRISP NATIVE 5x7
  (advance 5px, no supersampling — supersample attempts were tried and reverted: dithered = illegible,
  box-filter into 6-wide = dotty). The lowercase g is {00,00,0F,09,09,0F,01} (bowl + 1px stub = "cut off at the
  bottom"); a descender tail is drawn BELOW the g only in the message loop (cine_draw_text_bar), not in the font.
  Panel pw=188, buttons bx0=190 bw=34.
  NOTE: the Topaz experiment files (gen_cine_font.py, cine_font_topaz.inc, topaz6x7.png) are DELETED (26be86c).
  Do NOT reintroduce Topaz or any bundled TTF unless asked.
- cine_message_font()/cine_text_line() TTF helpers deleted; bar is all-bitmap so app and offscreen harnesses match.
- Compass rose REPLACED with the date readout: "%A," / "%d %B" (strftime, localtime_safe, cached by tm_yday) —
  same format as the main date line MINUS %Y, drawn straight on the dark bar in CP_PARCH ink (no plate behind it,
  removed at user request), centred horizontally in its region and vertically in the bar. heading param (void).
- Chat moved ONTO the road mid-screen (hero stays at road_cx-6, villager faces him at road_cx+14, same row);
  dropped door_x/door_feet walk-to-door logic. Town row: houses at depths 150/156/200/202 flank the meeting.
- Rivers (creek + north-bridge moat): add a STILL outer shore (steady CP_PATH_DARK band) that does not ride the
  water wobble. The moat must NOT span full CINE_W (it slashed over houses/trees) — clamp to road width bx-40..+40.
- Duck: cine_duck sprite paddles across the creek, x = 40 + (SDL_GetTicks()/100*2)%(CINE_W-80), bobs 1px.
- Apple gate was `side<0 && k==6 && kind==0` (kind is hash-random -> often no apple). Fix: force `if(side<0&&k==6)kind=0;`
  so the orchard tree is always a broadleaf, then drop the kind check. (Confirmed via subagent: fx_hash seed 12499 k=6 -> %3==0 anyway.)
- Castle: `body = night?CP_SKY_INDIGO:CP_STONE_DARK` made it flip light->dark on approach. Fix: always CP_STONE_DARK,
  (void)night; only windows glow at night.
- FADE: kind 2 no longer forces fade=1.0 in scene_core nor does its own black env ramp. It now uses SDL_BLENDMODE_BLEND
  + SetTextureAlphaMod(fade) so it blends over the backdrop at the scheduler's fade (eases to landscape, not black).
- DEPTH ORDER (2026-12-17): hero must not walk ON TOP of buildings. The building loop is SPLIT by the hero's row
  (hero_feet_row = ground_y0+96): buildings with feet<=row drawn BEFORE hero, feet>row (nearer) drawn AFTER hero
  so they occlude him. Two passes over blds[] with the continue inverted. Trees stay before both.
- GROUND BANDS (creek+bridge, moat): surfaces the hero walks OVER, so ALWAYS draw them in the FAR pass (before
  him) and SKIP in the near pass — do NOT depth-sort them against the hero or they paint out his legs once their
  row slips below his. Far-pass loop: handle is_creek/is_moat with `continue` BEFORE the feet>hero_feet_row check.
  Near-pass loop: `if (pr->is_creek || pr->is_moat) continue;`.
- SHADOWS: character ground shadows use CP_OUTLINE (neutral near-black), NOT CP_GRASS_SHADOW (green, read wrong).
  Villager sprite top = hero_feet-22, boots end at sprite ROW 16 -> his feet are at vill_top+16; draw his shadow
  at vill_top+17 (tracks vill_x as he steps back). Don't hardcode hero_feet-2 for him (that floats ~4px below).
- BEE: single, one-time pass, flies RIGHT-to-LEFT (bx = CINE_W+6 - bt*(CINE_W+20), t 6..24s) so it enters from off
  the right and exits off the left edge (never vanishes mid-screen). Head on the leading (left) side.
- MOAT (2nd river): must be FULL SCREEN WIDTH and, crucially, part of the back-to-front depth sort (like the
  creek), NOT a standalone block after the props pass — otherwise it overpaints nearer tree trunks. Extracted
  into cine_draw_moat(scroll,light,time,beat,night) and pushed into props_list at depth 470 (is_moat flag),
  rendered from both sorted passes. cine_in_river() returns 1 for the whole moat band so props stay out of it.
- DUCK: the grey CP_STONE waterline row under the body read as "legs" — removed it; keep the white silhouette
  only (hull, neck, domed head, orange bill, eye). No shading below the surface.
- CASTLE: solid colour, no dither. body = near>0.55 ? CP_STONE : CP_STONE_DARK (dark far -> pale near), trim
  CP_STONE_LIT/CP_STONE. Buildings taper: blds[] ends at depth 202 (last houses at meeting), props at 204; the
  road to the distant castle is bare trees only.
- NOODLE (demoscene:56): user wanted the ORIGINAL TOAST look, not thin strands. 3 noodles, each drawn like the
  old toast slab (filledTrigon brown crust + gold top, thickLine outlines, end caps), stacked off = (n-1)*th*1.9,
  phase n*0.7. Mushroom unchanged on middle strand. NOODLES=3.
- SCROLLER (kind 24) in scene_core.c draw_demoscene_glyph_scroller: was 3 fixed copies from the right -> covered only
  part of a wide screen. Fix: `repeats = surface->w/message_width + 2`, start_x = -scroll + repeat*message_width.
  Verify offscreen: no harness; run under Xvfb :90 `./gluqlo -effect demoscene:24 -r 1280x800`, grab root with
  `xwd -root` | xwdtopnm | pnmtopng (no `import`/no numpy installed), then PIL-count cyan pixels per x-decile.

### Player narration, village density, no black fade (2026-12-17)

- LATER REVERTS (same day): the dissolve-in (`cine_alpha`) was removed at user request — props appear fully
  formed the instant they fit, no fade. The ACTION-header/gold-satchel icon panel was reverted to the
  two-column TEXT verb buttons (labels[] grid from e5f48fb). Keep both stable unless asked again.
  Text-button block lives between markers "// --- action-button grid" and "// --- stone compass rose".
- Pop-line saga settled: the "too high" complaint was the DISSOLVE scatter bleeding into the sky, not the
  position. With the dissolve gone, buildings CINE_POP_Y=2 (top of sky band, they straddle the horizon) and
  trees CINE_POP_Y_T=12 read right. Don't lower them to the water band again.

- Narration is second person now ("You start your journey in your home village..."). Keep it that way.
- Stats: "Brv:8 Lck:6 Knd:5 Vit:4 Wlth:12" at 5px tracking (6px truncated Wlth).
- g glyph = {0E,11,11,1F,01,0E} (bowl+stem+hook). The 0F/01/1E variant rendered as "3". q = {00,0F,11,11,0F,01,01}.
  Verify glyphs by capturing at beat END and zooming the panel 3x, not by reasoning about bits.
- cine_put dissolve: static float cine_alpha; hash-scatter skip when <1. Props set
  cine_alpha=(top-CINE_POP_Y_T)/14 before drawing, reset 1.0 after. Buildings clip CINE_POP_Y=2,
  trees CINE_POP_Y_T=7 (user: trees were slightly too high).
- kind 2 never fades to black: render_retro_event forces fade=1.0 for kind 2 only.
- retro_event_kind(ticks) (returns kind or -1) replaced retro_event_active: date line (clock_render.c)
  and birds (backdrop.c) suppressed only for kind 2.
- Village: 19 buildings, first 12 crowd the route (paired depths like {-120L,-120R}); side lane at
  depth -60 branches left; barricade (logs + X-sign) at depth 300 drawn when beat>=4; hero has a
  black belt (rows 14-15 + gold buckle). Oak replaced by "elm": superellipse profile crown
  (0.55+0.45*sin(u*2.83)), light windward side, dark skirt.
- Action panel = reference layout: green ACTION header, gold satchel + grey pause big buttons,
  4 small icon buttons (hand/finger/note/horn), blue status bar with coin + "20".
- Big old code blocks that won't match replace_string_in_file: swap by index anchors with a
  python heredoc (src.index markers) — worked where repeated edits failed.

### Chat scene, creek, clutter, icons, live compass, birds/date suppressed (2026-12-17)

- Stop-and-chat: hero walks off the road to the door over 3 s (28-31), stands planted idle
  (frame 0) through 60, walks back to the road over 2.5 s then resumes. Never drift on a roof.
- Live compass: cine_draw_text_bar takes `heading` (0=N, 90=E at door); needle = sin/cos arms,
  white tip + CP_OUTLINE_SOFT tail over the fixed red rose. Hero heading computed in the beat logic.
- Verb buttons: 5x2 icons (satchel/wand/coin/mouth/eye/hand/gift/boot/heart/question), 5x5 px
  per button, no text. CP_YELLOW_UNUSED typo caught at build — always grep new CP_ names.
- Creek at world depth 110 (crossed ~17-24 s): wavy water band + mud banks + shimmer dashes,
  plank bridge with rail posts drawn AFTER the road so it covers it. Depth math: wy =
  ground_y0 + (-cam_y - creek_d) — sign gotcha, cam_y = -scroll.
- Clutter lattice: 40 props 23 px apart in depth, lanes road_cx+-(30..58), kinds rock/shrub/
  stump/dirt/flowers/tuft — all <11 px tall so they can't touch trees (lane 6/26) or buildings.
  Bee only when light != 2. New palette: CP_FLOWER_RED/YELLOW/BLUE/PINK, CP_BEE_GOLD (insert
  BEFORE CP_MENU_* in enum AND rgb table — keep rows aligned!).
- Horizon fade: cine_draw_haze = 2-row sandy shore dither + 5-row grass->sky-low dithered haze.
- Fir rebuild: 3 stacked shaded triangles on a trunk, tier bottom = outline row; the old single
  triangle with `if (dy > hgt*2/3) span = base` made the green rectangle at the base.
- Birds hidden during retro: `bool retro_event_active(Uint32)` in scene_core.c (effect_window on
  EFFECT_RETRO), declared in scene_core.h, gates the bird loop in backdrop.c.
- Date hidden during retro, clock stays: render_clock gates the date_texture_cache blit on
  !retro_event_active(now) (now = scene_time()). Verified live on Xvfb: cards up, no date line.
- test_kinds.sh cwd gotcha: terminal cwd had drifted to /tmp/cine; use absolute script paths.

## Kind 3: The Crossroads Outside Elvenwood (added 2026-12-18, commit 9105be3/rebased 138f361)

- Same framebuffer/UI/props as kind 2, but a HORIZONTAL road: road is a band of fixed rows, camera pans in
  world x (cam_x), so mud/ruts/puddles stream SIDEWAYS not toward viewer. 90s, 6 beats, draw_retro_crossroads
  appended before render_retro_gallery. RETRO_KIND_COUNT / RETRO_GALLERY_KIND_COUNT = 4; durations[] gains 90000.
- New `cr_*` helpers/prefix (CRP(i)=pal?pal[i]:i remap macro; cr_blob/cr_line primitives). Sprites: cr_woman
  (seated/stand/offering/walk + distant silhouette), cr_mare (standing/rearing/galloping, blobs+lines, OUTLINED
  so pale coat separates), cr_birch/cr_wheel/cr_cart_wreck/cr_satchel/cr_watch/cr_lamp/cr_signpost/cr_fir/cr_village.
- Palette: NEW wet-evening roles appended AFTER CP_CAT (CP_RAIN..CP_LAMP, then CP_WETGRASS/_LIT/_DARK).
  cine_palette grew 96->128. NEVER insert before CP_CAT (shifts kind 2 rows). Keep enum order == rgb rows.
- MOOD: dusk from frame 1 — use CP_WETGRASS tones for verge/thicket, NOT day CP_GRASS (first build was neon-green
  day = rejected). Sky = cr_draw_sky (cloud deck + amber break + drifting heads), two-layer rain (dim behind,
  bright front), cr_draw_sheen wet sparkle.
- SHARED-ASSET edits (both defaulted so kind 2 unchanged): cine_hero gained `int sword_up` (raised-blade pose,
  early-return branch); cine_draw_text_bar gained `const char *stats` (NULL => Tambry stats).
- GATES: framed screens now kinds 2 AND 3. backdrop.c bird loop + clock_render.c date line changed from
  `== 2` to `>= 2` / `< 2`. Verified live: date suppressed, birds gone, clock cards stay.
- CAUTION: insert_edit_into_file on a HUGE multi-function block got MISAPPLIED (split/dup, deleted kind 2 tail).
  Restored via `git checkout -- file`, re-did small edits with replace_string_in_file, and spliced the big block
  into a scratch file then python-inserted before the `void render_retro_gallery(RenderTarget` marker. That worked.
- Harness: /tmp/draw_retro gets deleted when restoring; rebuild with the objcopy+g++ line from draw_retro.sh.
  Capture: `SDL_VIDEODRIVER=dummy /tmp/draw_retro 3 3 OUT PHASE`. Zoom: PIL crop at 2x logical then NEAREST.
  Float-close-up watch disc over the road looked like a stray clock -> removed; watch lives in her hand (pose 2).

## Kind 1: Twilight Approach to Tambry (added 2026-12-17, commit adbed31)

- User wanted the game's ACTUAL presentation, not an abstracted island: dual-resolution split
  (top 2/3 low-res world, bottom 1/3 high-res interface bar), oblique diamond-tile ground,
  sunset transition, walk toward the coastal town of Tambry.
- Iso grid geometry that works: diamond half_w = tile_w/2, half_h = tile_h/2, rows spaced
  tile_h/2 apart with alternate rows offset tile_w/2 — rows every HALF tile height, else
  triangular gaps show the background (looked like a harlequin checkerboard).
- Grass texture: alternate world rows two-tone (0.90/1.0) + subtle noise (0.95+0.08n). Big
  per-tile noise variation reads as a checkerboard; keep it subtle.
- Status text: 5x7 bitmap font (glyphs table), cell = panel_h/24 (panel_h/16 was too big —
  only 4 glyphs fit). Scroll = fmod(time*24, text_w), glyphs clipped to panel bounds.
- Interface layout at w fractions: status 0..0.46, inventory 0.48..0.62, compass cx 0.675,
  buttons 0.74..w-pad. Cursor over Talk (first button).
- Sunset: day_t = fmod(time/75,1); sunset=smooth_step(0,0.75,day_t), night=smooth_step(0.75,1,day_t);
  shade = 1-0.45*sunset multiplies all world colours. Sun drawn half-sunk at the sky/water line.
- Horizon bands: sky 0-10% (gradient day blue -> dusk orange), water 10-24% (deep blue, ripples
  + bubbles), sand 24-27%, then diamond grass.
- Iteration loop gotcha: the terminal tool strips `cd X &&` prefixes intermittently, so builds
  ran in the wrong cwd and the harness binary went stale while looking fresh. Fix: use absolute
  paths everywhere (make -C /workspaces/gluqlo, link to a NEW binary name each time), and verify
  with `stat` timestamps or by measuring rendered pixel sizes.
- test_kinds.sh retro 0 1: both kinds pass. Live capture behind cards: interface bar sits below
  the clock cards, world above — composition works.
