// Render the default backdrop (sky + hills + weather tint) offscreen at a few
// points of the season/weather schedule, so sky colour can be checked without
// running the screensaver on a display.
//   build/run: dev/tools/draw_backdrop.sh   (writes /tmp/kindtest/out/backdrop-N.bmp)
#include "../../src/gluqlo.h"
#include "../../src/backdrop.h"
#include "../../src/scene_core.h"
#include "../../src/gfx_primitives.h"
#include "../../src/ships_battles.h"
#include "../../src/hill_events.h"
#include "../../src/sky_events.h"
#include <stdlib.h>

int main(int argc, char **argv) {
  const char *dir = argc > 1 ? argv[1] : "/tmp/kindtest/out";
  if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
  // Ticks land on different weather slots (weather_duration = 65 s) and seasons.
  static const Uint32 ticks[] = {1000, 40000, 130000, 260000, 420000, 700000};
  for (size_t i = 0; i < sizeof(ticks) / sizeof(ticks[0]); i++) {
    SDL_Surface *surface = SDL_CreateSurface(960, 600, SDL_PIXELFORMAT_RGBA8888);
    SDL_Renderer *sw_renderer = SDL_CreateSoftwareRenderer(surface);
    RenderTarget rt = {sw_renderer, 960, 600};
    invalidate_backdrop();
    render_backdrop(&rt, ticks[i]);
    SDL_RenderPresent(sw_renderer);
    char name[256];
    snprintf(name, sizeof name, "%s/backdrop-%zu.bmp", dir, i);
    SDL_SaveBMP(surface, name);
    SDL_DestroyRenderer(sw_renderer);
    SDL_DestroySurface(surface);
  }
  SDL_Quit();
  return 0;
}
