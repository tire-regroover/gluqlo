// Draw single retro-gallery kinds offscreen, with no clock cards in the way, so the
// scenes can be judged on their own.
//   build/run: dev/tools/draw_retro.sh FIRST LAST   (writes
//   /tmp/kindtest/out/retroharness-N.png)
#include "../../src/gluqlo.h"
#include "../../src/scene_gallery.h"
#include <stdlib.h>

int main(int argc, char **argv) {
  int first = argc > 1 ? atoi(argv[1]) : 0;
  int last = argc > 2 ? atoi(argv[2]) : first;
  const char *dir = argc > 3 ? argv[3] : "/tmp/kindtest/out";
  // Time the scene so the day/night cycle and the hero's walk have progressed.
  Uint32 phase = argc > 4 ? (Uint32)atoi(argv[4]) : 20000u;
  // Optional WxH (default 640x480) so previews can match the README size.
  int w = 640, h = 480;
  if (argc > 5) sscanf(argv[5], "%dx%d", &w, &h);
  if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
  // The retro scenes draw their text from the embedded TTF, so SDL_ttf must
  // be up just like in the real app.
  if (!TTF_Init()) return 1;
  for (int kind = first; kind <= last; kind++) {
    SDL_Surface *surface = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA8888);
    SDL_Renderer *sw_renderer = SDL_CreateSoftwareRenderer(surface);
    SDL_SetRenderDrawColor(sw_renderer, 5, 9, 22, 255);
    SDL_RenderClear(sw_renderer);
    RenderTarget rt = {sw_renderer, w, h};
    render_retro_gallery(&rt, kind, phase, 768, 1.0, 12345u + kind * 77u);
    SDL_RenderPresent(sw_renderer);
    char name[256];
    snprintf(name, sizeof name, "%s/retroharness-%d.bmp", dir, kind);
    SDL_SaveBMP(surface, name);
    SDL_DestroyRenderer(sw_renderer);
    SDL_DestroySurface(surface);
  }
  TTF_Quit();
  SDL_Quit();
  return 0;
}
