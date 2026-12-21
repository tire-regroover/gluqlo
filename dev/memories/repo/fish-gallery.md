# Fish gallery (src/fish_gallery.c) — art pass 2026-12-21

- 21 kinds (0-20). Kind 20 = "Megapina" = bigfin squid Magnapinna (user gave the Wikipedia link as the
  concept: huge lateral fins, elbow arms hanging straight down). FISH_GALLERY_KIND_COUNT in scene_gallery.h;
  FISH_NEW_KINDS stays 20 (first unreleased kind) so -unreleased plays fish:20-.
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
- Docs: GLUQLO.md §6c hand-written (update rows + count), catalogue block via dev/tools/gen_catalogue.py.
  effect_info_data.inc needs a {"fish",20,...} row for the -showinfo overlay.