// Draw single trees-gallery kinds offscreen, with no clock cards in the way.
//   usage: draw_trees FIRST LAST OUTDIR PHASE_MS[,PHASE_MS...] [WIDTHxHEIGHT]
//   writes OUTDIR/treesharness-KIND-PHASE.bmp
#include "../../src/gluqlo.h"
#include "../../src/scene_gallery.h"
#include <stdlib.h>

int main(int argc, char **argv) {
  int first = argc > 1 ? atoi(argv[1]) : 0;
  int last = argc > 2 ? atoi(argv[2]) : first;
  const char *dir = argc > 3 ? argv[3] : "/tmp/kindtest/out";
  const char *phases = argc > 4 ? argv[4] : "20000";
  int w = 1024, h = 768;
  if (argc > 5) sscanf(argv[5], "%dx%d", &w, &h);
  if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
  for (int kind = first; kind <= last; kind++) {
    char list[256];
    snprintf(list, sizeof list, "%s", phases);
    for (char *tok = strtok(list, ","); tok; tok = strtok(NULL, ",")) {
      Uint32 phase = (Uint32)atoi(tok);
      SDL_Surface *surface = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA8888);
      SDL_Renderer *sw_renderer = SDL_CreateSoftwareRenderer(surface);
      SDL_SetRenderDrawColor(sw_renderer, 5, 9, 22, 255);
      SDL_RenderClear(sw_renderer);
      RenderTarget rt = {sw_renderer, w, h};
      Uint64 t0 = SDL_GetTicksNS();
      render_trees_gallery(&rt, kind, phase, w < h ? w : h, 1.0, 12345u + kind * 77u);
      SDL_RenderPresent(sw_renderer);
      double ms = (SDL_GetTicksNS() - t0) / 1e6;
      char name[512];
      snprintf(name, sizeof name, "%s/treesharness-%d-%u.bmp", dir, kind, phase);
      SDL_SaveBMP(surface, name);
      printf("kind %d phase %u: %.1f ms\n", kind, phase, ms);
      SDL_DestroyRenderer(sw_renderer);
      SDL_DestroySurface(surface);
    }
  }
  SDL_Quit();
  return 0;
}
