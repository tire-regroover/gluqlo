# Default sky colour

The default (no-event) sky must read as night-sky blue, not violet. User complaint
2026-12-16: "the sky is too purple by default". Follow-up 2026-12-17 (after v1.1.5b):
"a little bit too dull" — blue intensity raised again.

- All base colours live in `render_backdrop()` in `src/backdrop.c`:
  vertical gradient (`blend_channel(3,16/9,42/34,96, sky_blend)`), nebula band,
  cloud band, three ridge layers.
- 2026-12-16 (v1.1.5b, commit c03cea4): gradient 3-18/8-38/24-76, nebula red 24-62
  green 58-104 blue 150-214, cloud 74/104/152, far ridge 22/38/66.
- 2026-12-17 (commit b3873ed): gradient 3-16/9-42/34-96, nebula 22-58/62-112/168-236,
  cloud 70/104/168. Clear-sky average on the draw_backdrop sheet went (15,32,58) ->
  (14,34,69). Green kept slightly up so the blue reads as sky, not navy.
- 2026-12-17 (more striking): gradient 2-13/8-40/44-126, nebula 18-48/58-106/190-255,
  cloud 60/98/196 +40 fine, far ridge 20/37/80. Clear-sky avg -> ~(21,45,95). Blue raised
  hard, red pulled down a touch; green held ~40 so it stays sky blue not navy/purple.
  Verified on draw_backdrop sheet (6 panels), bottom-left purple is the red-sunset weather
  palette (intentional, untouched).
- 2026-12-17 (forest hills): REVERTED same day. Every greener ridge read olive (blue trailing
  green) or grey-teal (blue ~= green); user said the old shade was better. Restored the
  bluer-sky-pass values: far 20/37/80, middle 20/31/39, near 9/17/25.
- 2026-12-17 (accepted): the fix that worked was NOT re-greening — just drop RED a hair per
  ridge: far 18/37/80, middle 15/31/39, near 6/17/25 (noise coefficients trimmed to match).
  Green leads red enough to lose the brown, green/blue untouched so no olive/teal. LEARNED:
  for ridge hue complaints nudge the offending channel a little, don't retune the whole set.
- The purple came from the nebula: red 62-151 with blue 145-226. Now red 24-62,
  green 58-104, blue 150-214 (blue/teal).
- Weather tints are layered on top in `src/backdrop.c` (`season_tint`, `weather.palette`
  from `get_scene_weather()` in `src/scene_core.c`). The red sunset palette (row index 1
  of `weather_levels`) is intentional — leave it.
- Preview harness: `dev/tools/draw_backdrop.sh` renders 6 points of the season/weather
  schedule offscreen (SDL dummy driver) to `/tmp/kindtest/out/sheet_backdrop.png`.
  Link it WITHOUT `gluqlo.o`/`clock_render.o` (clock_render needs globals defined in
  gluqlo.c; scene_core needs scene_gallery.o + life_gallery.o). ImageMagick is not
  installed in this codespace; the script falls back to PIL.
- `GLUQLO.md` §13 claims every harness needs Xvfb. Only check_event.sh / run_kinds.sh /
  test_kinds.sh really do (they grab the root window). The draw_*.sh harnesses just need
  `SDL_Init(VIDEO)` to succeed, so `SDL_VIDEODRIVER=dummy` is enough — draw_backdrop.sh
  sets it.
