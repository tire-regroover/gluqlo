# Default sky colour

The default (no-event) sky must read as night-sky blue, not violet. User complaint
2026-12-16: "the sky is too purple by default".

- All base colours live in `render_backdrop()` in `src/backdrop.c`:
  vertical gradient (`blend_channel(3,18/8,38/24,76, sky_blend)`), nebula band,
  cloud band, three ridge layers.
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
