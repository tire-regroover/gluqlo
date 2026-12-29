# Fish gallery (src/fish_gallery.c) — art pass + documentary pass 2026-12-21 (v1.2.1)

## NEBULA ROLLED BACK 2026-12-29 (owner: "roll back the changes, damn it")
- ALL nebula/backdrop noise changes REVERTED to b31d332^ exactly: quarter-res
  base, NEAREST upscale, cubic smooth_noise fade, no domain warp. Verified
  `git diff b31d332^ -- src/backdrop.c src/scene_core.c` == empty.
- LESSON: the owner did NOT want the nebula "fixed" — every attempt (linear
  upscale, quintic fade, full-res, warp) made it worse to their eye. DO NOT
  touch backdrop.c nebula rendering or smooth_noise again without an explicit
  new request. The plus-signs/squares complaints were about OTHER things or
  were withdrawn; the original look is the approved look.
- Cucumber tentacle colours: old br*1.3+55 / br*1.4+70 clipped red to 255 ->
  detached orange speck on sand. Now br*1.05+12 arms / br*1.12+18 shields.

## TIDE POOL LEGIBILITY 2026-12-29 (owner: "not clear enough, swirls don't look great")
- caustic_net REWRITTEN: connected light web = two families of phase-modulated
  wavy ridges (sin(u*a + sin(v*b+t)*1.3 + t)), bright = r1^3*0.6 + r2^3*0.6,
  drawn as continuous soft boxes on a cell*0.12 grid. Old crest-marching =
  tangled swirls; a dot-interference attempt = polka dots (rejected). The
  ridge-net reads as sun-through-ripples. Used by kelp/tide/eel/cucumber_tr.
- SURGE now a VISIBLE wash: front = smooth_step(0,0.34,sp) crosses L->R in
  ~8s of each 24s; soft 3-strip feathered band (tail/core/lead, no hard edge)
  + foam dashes. Animals react as front reaches their x (caught = surge *
  (1-smooth_step(0,~140u,|x-fx|))): grass bends +26u*f, sculpin nudged +16u /
  pressed +4u / pectorals *1.5 / breathe -0.10, blenny peek *= 1-wash_here,
  shrimp carried +34u / lifted -14u / curl +0.4.
- Proof: dev/captures/fish/tidepool/sheet_wash2.png (front at 1/3/5/7/12s).

## DEPRECATION TRIPWIRE 2026-12-29 (owner approved: "let's do it then")
- All 10 kept-for-reference photo compositions are marked
  [[maybe_unused, deprecated("kept for reference only — this kind renders the
  painted vector scene by owner request; re-wiring it needs an explicit owner
  decision")]]: reef_night, jelly, tide_pool, whale_fall, octopus, vent,
  turtle, eel_garden, ice, megapina_rov (_scene each).
- MECHANISM: [[deprecated]] fires ONLY at call sites, so unused = silent
  (build stays 0 warnings). Re-wiring one into the dispatch immediately
  warns with the owner-decision message -> zero-warning rule forces the
  conversation. Verified both directions (scratch re-wire of kind 9 warns).
- RULE: these are REFERENCE compositions, NOT dead code — do not delete them
  as cleanup. Removing the attribute is itself the explicit owner decision.
- Library-warning policy unchanged: fix ALL warnings our build emits
  (including SDL/SDL_ttf usage), never suppress with pragmas/-Wno-.

## GOD RAYS + KELP STALKS 2026-12-28 (owner: beams shouldn't all be the same)
- god_rays() now takes a per-scene `salt` (last arg). Call sites: kelp 100,
  sardine 200, barracuda 300, reef_night 400, shark 500, tide 600, salmon 700,
  octopus 800, squid 900, sargasso 1000, wreck 1100, plankton 1200, turtle
  1300, eel 1400, ice 1500+lead, dave 1600, cucumber_ca 1700, cucumber_tr 1800.
  Seeded via frnd(ray, salt+11..17): lean DIRECTION (dir=±1 from salt+16),
  lean_base 30-80u (salt+17), per-ray lean +0-40u (salt+13), spacing jitter
  ±0.09 (salt+14), sway phase (salt+15). frnd folds F.seed -> per-run too.
- Photo rays seeded (rnd folds photo_seed_salt): water_and_bed salts 1900-02
  (slant 0.22-0.42, space 70-100, phase +0-6); open_water 1910-12 (slant
  0.18-0.38, space 80-114); cucumber_ca 1920-22 (slant 0.16-0.34, space
  74-104). Rays added OUTSIDE the bed cache so seeding doesn't break it.
  light_shaft (whale fall) is VERTICAL, left alone.
- KELP STALKS: fish_kelp_plant stipe stroke width now height*(0.005+(1-f)*
  0.008) — sized from plant HEIGHT not p->u (which is ~0.33px, made the old
  0.55-1.85u stalk a thread). Base ~0.013*height, tip ~0.005*height.
- Proof: dev/captures/fish/rays/ (2 seeds, ~90% pixels differ), kelp_stalk/.

## OWNER REVIEW PASS 2026-12-28 (batch, all verified)
- WHALE FALL kind 9: REVERTED to painted line art (owner liked it). Photo
  whale_fall_scene marked [[maybe_unused]], removed from photo dispatch.
  Skeleton RE-ROLLED per run seed (salts 140-154): nseg 14-20, span, arc_h,
  skew, rib_scale, skull_s/tilt, fluke_spread, rib_start/end, per-rib survival
  (frnd<0.20 = lost), neural-spine breaks. Osedax ride the seeded spine arc.
  Proof: dev/captures/fish/whale_random/ (2 seeds differ, 1.4% subpixels).
- DAVE kind 22: name tags + title card + dave_text/dave_text_w font REMOVED
  (owner: "get rid of the text labels"). Characters carry the scene.
- CALIFORNIA CUCUMBER kind 23: hermit crab rebuilt (was 2 ellipses + 3 strokes
  = an orange speck). Now: spiral whelk shell (4 whorls + growth lines +
  aperture), cephalothorax, 2 eyestalks, 2 antennae, big left claw w/ gape,
  small right claw, 3 jointed stepping legs, contact shadow. u = w*0.006
  (scene-relative, NOT p->u which is ~0.33px here), hy = floor_y + 55% of the
  sediment band so it's IN FRONT of the cucumber, never overlapping.
- BOTH CUCUMBERS 23/24: feeding made visible. Sand load = ellipse_material
  cluster (1.8u) + 2 grains, rides the RETRACTING shield (reach fades
  0.55-0.90 so the arm shortens with the tip), wiped into mouth at 0.88-0.97.
  Old load was a single blend() pixel at p->u=0.33 -> invisible.
- RESOLUTION REVERTS: kinds 1 (sardine), 11 (reef squid), 13 (sargasso),
  14 (wreck) back on the OLD 280k budget (owner: native 1.2M reads worse for
  these). budget = (kind==1||11||13||14) ? 280000 : 1200000. Others keep 1.2M.
  GLUQLO_FISH_PIXELS still overrides.
- RESOLUTION REVIEW IN PROGRESS (owner 2026-12-28): "some looked better high
  res and some lower, we'll go over them each". Per-kind A/B at 280k vs 1.2M,
  owner picks. Photo kinds still on 1.2M (not yet reviewed): 0 kelp, 2
  barracuda, 5 angler, 6 sharks, 8 salmon, 9 whale (now VECTOR), 15 plankton,
  19 trench, 20 megapina, 23/24 cucumbers. To A/B a kind: capture with
  GLUQLO_FISH_PIXELS=280000 vs =1200000 (env overrides the per-kind default).
- NOISE PLUS-SIGNS: value-noise cubic fade left 2nd-derivative creases at
  lattice points = fuzzy plus shapes in nebula band + broad water noise.
  FIX: quintic fade 6t^5-15t^4+10t^3 in BOTH scene_core.c smooth_noise AND
  fish_photo.c noise. Backdrop quarter-res upscale NEAREST->LINEAR (melts the
  4px blocks). Owner confirmed the artifact in sky AND water scenes.

## CPU FIX 2026-12-28: kelp forest lag (user: "like it's using the cpu")
- USER CONFIRMED on real desktop: "it's much better now" (a613885 + 6088720).
- water_and_bed() re-rasterized the FULL water+bed (Worley, grain, noise) every
  frame; kelp blades scanned all 20 segments per pixel. 347 ms/frame @1080p.
- FIX: BedBase cache (2 slots, keyed w/h/reef/u/seed) stores the static base px
  PLUS per-pixel caustic gain cob[3] = base_cobble_colour * 0.16 * (1-haze) * edge
  (ZERO on gap<0.035 lines — the original caustic was inside the else branch).
  Animated pass: copy base, add ray*(1-edge) [rays went into WATER before the bed
  edge-mix] + cob*caustic. caustic=pow8(cs), ray=pow18 (integer squaring, no libm).
  Kelp blades: hoist vx/vy/l2/slen per segment, cull by padded box (half_max*2+2)
  + row-active list + row span. ~3x faster: 120 ms @1.2M budget, 43 ms @280k.
- PIXEL-VERIFIED vs git HEAD renderer (dev/build/fish_photo_old.c): kinds 0/2/14
  at 3 phases, max channel diff 1/255. Probes: dev/build/kelp_perf.cpp (frame ms
  at 4 budgets), kelp_parts.cpp (component split). Link gluqlo_nomain.o + all .o
  EXCEPT fish_photo.o when including fish_photo.c; -Isrc for the old copy.
- LESSON: nearest-segment cull boxes must be padded by the FULL blade half-width
  (half_max*2), not per-segment width — a narrow box flips ties at blade edges
  (62 pixels diff>8). Lookup tables for sin/cos/exp also flipped edge pixels;
  the safe wins are caching + hoisting + conservative culls, NOT approximating
  the shading math.

## OVERHAUL 2026-12-27 (tag pre-fish-overhaul-2 = before; final split SETTLED)
- 25 kinds now (0-24; 23/24 = sea cucumbers, 180 s). 15/25 render via src/fish_photo.c
  per-pixel materials: kinds 0-2, 5, 6, 8, 9, 11, 13-15, 19, 20, 23, 24.
- USER REVERTED to painted vector art: 3, 4 (d303c0c) then 7, 10, 12, 16, 17, 18, 21
  (4e0811a). Do NOT re-procedural these; their photo compositions stay in fish_photo.c
  marked [[maybe_unused]]. Kind 22 (Bancho) also stays vector. All reverts verified
  pixel-identical vs a fresh build of the tag (mean diff 0.0000).
- Seed is LIVE: photo_seed_salt folds -seed into every phash (cobbles/spots/grain/flora).
- Texture cache keyed by renderer+size (cross-renderer bleed fix f87cd7e); a small LRU
  of streaming textures, not create/destroy per frame.
- draw_fish.sh links the PREBUILT src/fish_photo.o — ALWAYS `make` before capturing.
- Wreck palette darkened to wet steel (~66,74,82 top band) after side-by-side review.
  Evidence: dev/captures/fish-overhaul/ (before/after sheets, revert sheets).
- WARNING RULE: anonymous `enum { N = ... }` + float math triggers
  -Wdeprecated-enum-float-conversion on newer g++; use `constexpr int N`. Tree is
  warning-free.
- CAPTURE GOTCHA: dev/captures/fish-species-review/before-all was shot with a STALE
  binary — not a true baseline. For real before/after, build the tag in a git worktree
  and capture fresh.
- Menu test gotchas fixed (d4715e7): 5 DOWNs from ROW_KIND to ROW_PLAY_ALL
  (ROW_CUSTOM_TIMING was inserted); typed menu.time/pause need menu.custom_timing=true.

- 23 kinds (0-22). Kind 20 = "Megapina" = bigfin squid Magnapinna (user gave the Wikipedia link as the
  concept: huge lateral fins, elbow arms hanging straight down), now HUNTING: prey drifts into the arm
  curtain, two whips close, mantle flush. Kind 21 = the same hunt through an ROV camera with a nav HUD
  (depth/heading/temp/alt, compass tape, brackets, REC + timecode). Both run 180 s via
  fish_kind_duration_ms() (scene_core.c effect_base_duration calls it for EFFECT_FISH).
  Kind 22 = "Bancho, David and Duff", the one whimsical scene (Dave the Diver, Bancho in a giant sushi
  roll, Duff the dolphin) — user asked for it by name; everything else stays cold/real.
  FISH_GALLERY_KIND_COUNT in scene_gallery.h; FISH_NEW_KINDS stays 20 until v1.2.1 ships, then move to 23.
- Documentary behaviour helpers: swim_effort/swim_distance/swim_beat (burst-and-coast), hover_dart
  (hesitation), turn_face (edge-on turn, never mirror in place), squid_jet. Terrain: floor_h/
  floor_undulate (no straight sea floors). Light: soft_glow (vertex-gradient quad).
- ROV HUD lesson: 3x5 bitmap glyphs must be drawn as scaled SDL_FRects (HUD_RECT macro), NOT pixelRGBA —
  single pixels vanish when F.u > 1 and the HUD reads as noise.
- Pure-function gallery: F ctx {s,u,fade,t,seed}, fa(a)=alpha*fade, frnd(i,salt) hash. No persistent state.
- NEVER wrap a moving animal's position mid-screen: cycle range must extend off both edges
  (x = w*(-0.15 + f*1.3)). Fixed: salmon leaper, barracuda striker, squid, vent crab. User complaint:
  "fish should never disappear suddenly".
- fish() sprite: FP(ox,oy) macro rotates the WHOLE body with pitch (old version only moved the tail
  anchor -> detached tail). Dark back / mid flank / pale belly stacked ellipses, forked tail, dorsal+anal+
  pectoral fins, lateral sheen, gill line, dark eye+glint. shark() countershaded + gills + 2nd dorsal + eye.
- Atmosphere helpers: depth_fog(r,g,b,a) two bottom bands; surface_shimmer() wavering bright line at 3.5% h.
  god_rays() uses SDL_RenderGeometry vertex-alpha quads. LESSON: weapon_glow at large radius reads as HARD
  DISCS (3 stacked circles) — for big light pools use a vertex-gradient quad instead (whale fall shaft).
- Wreck (kind 14) rebuilt as a real canted trawler: WP(ox,oy) macro rotates hull points by cant; polygon
  hull from trigons, planking strakes, rust waterline, deckhouse/wheelhouse/funnel, broken mast + rigging +
  net, torn stern ribs, anchor chain, kelp, porthole glow. First pass too dark (46,52,58 hull) — brightened
  to (64,72,80)+ and added a god_rays moonlight shaft. User: "the wreck just looks like an oval".
- Whale fall: vertebrae knobs + neural spines + 3-segment curved ribs + rostrum skull + bacterial mat +
  light shaft. Reef night: brain-coral grooves + lit crowns + staghorn + sea fan + moray head with jaw.
- Weather suppression: fish_event_fade(ticks) in scene_core.c (0..1 scheduler fade). backdrop.c scales
  weather/sun/stars/leaves/blossoms/rain/snow/warm-overlay by sky_visibility=1-fade; GROUP_SKY battles +
  rare sky gated on fish_event_kind<0; foreground particles (sky_events_02.c) fade too. Card rain/snow
  kept (they're on the cards, not the sky).
- Harness: dev/tools/draw_fish.sh FIRST LAST [PHASES] [WxH] (copy of draw_trees.sh, compiles fish_gallery.c
  only, SDL dummy). OUT=dev/captures/fish. test_kinds.sh fish 0 20 3 needs Xvfb :90.
- Xvfb capture gotcha: backgrounding gluqlo inside a sync terminal command gets it killed when the command
  ends -> black frames. Run gluqlo with mode=async (persistent terminal), then grab root from a separate
  sync command, then kill_terminal.
- Docs: GLUQLO.md §6c hand-written (update rows + count), catalogue block via dev/tools/gen_catalogue.py,
  overlay metadata via dev/tools/gen_effect_info.py (both have --check). Run both after kind changes.
- CLI added with this pass: -info NAME[:KIND] (print kinds+descs, exit), -no-info-desc, i toggles the
  overlay / d toggles descriptions, -new (private reel, currently "fish"), and default-form flags for
  full menu parity (-window -flip -24h -noleadingzero -clock -date -hide-info -noshuffle, -seed random,
  -time 0; -pause/-time/-shuffle accepted without -effect).
- USER FEEDBACK 2026-12-21 (after v1.2.1): likes the pass, kelp sway especially nice. BUT the sardines
  (kind 1 bait ball) were BETTER BEFORE the documentary pass — rework later. Fish graphics still need
  improvement generally. DO NOT work on these yet; user explicitly deferred them.
  effect_info_data.inc needs a {"fish",20,...} row for the -showinfo overlay.
- Realism-pass direction (2026-12-21, largely delivered by the 2026-12-27 overhaul):
  hyperrealism-leaning for ALL sea life; kelp = gold standard; anglerfish tone keep;
  barracuda must look/behave like cuda; wreck gets murk; sardine ball rework; kind 22 =
  Dave the Diver ode (Dave diver + Duff gun mechanic = fat white guys, Bancho sushi chef =
  wiry buff black man). LEFT/RIGHT scene tour shipped 2026-12-23.
- weapon_glow needs a named Uint8[3] array, NOT a compound literal with runtime values
  (C++ build). soft_glow for big light pools: stacked circles read as HARD DISCS — use a
  vertex-gradient quad instead.