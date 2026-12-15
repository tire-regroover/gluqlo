// Draw single line-art gallery kinds offscreen, with no clock cards in the way, so the
// patterns can be judged on their own.
//   build/run: dev/tools/draw_lineart.sh FIRST LAST   (writes
//   /tmp/kindtest/out/lineartharness-N.png)
#include "../../src/gluqlo.h"
#include "../../src/scene_gallery.h"
#include <stdlib.h>

int main(int argc, char **argv) {
  int first = argc > 1 ? atoi(argv[1]) : 0;
  int last = argc > 2 ? atoi(argv[2]) : first;
  const char *dir = argc > 3 ? argv[3] : "/tmp/kindtest/out";
  // Time the board so a few generations have run; generation length varies by kind.
  Uint32 phase = argc > 4 ? (Uint32)atoi(argv[4]) : 6000u;
  if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
  for (int kind = first; kind <= last; kind++) {
    const int w = 640, h = 480;
    SDL_Surface *surface = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA8888);
    SDL_Renderer *sw_renderer = SDL_CreateSoftwareRenderer(surface);
    SDL_SetRenderDrawColor(sw_renderer, 5, 9, 22, 255);
    SDL_RenderClear(sw_renderer);
    RenderTarget rt = {sw_renderer, w, h};
    render_demoscene_gallery(&rt, kind, phase, 768, 1.0, 12345u + kind * 77u);
    SDL_RenderPresent(sw_renderer);
    char name[256];
    snprintf(name, sizeof name, "%s/lineartharness-%d.bmp", dir, kind);
    SDL_SaveBMP(surface, name);
    SDL_DestroyRenderer(sw_renderer);
    SDL_DestroySurface(surface);
  }
  SDL_Quit();
  return 0;
}
