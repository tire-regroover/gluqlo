// Time render_fish_photo_scene for kind 0 at several raster budgets.
#include <SDL3/SDL.h>
#include <cstdio>
#include <cstdlib>
#include "../../src/scene_gallery.h"
bool render_fish_photo_scene(RenderTarget*, int, Uint32, int, double, Uint32);
int main(int argc, char **argv) {
  if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
  int W = 1920, H = 1080;
  SDL_Window *win = SDL_CreateWindow("perf", W, H, SDL_WINDOW_HIDDEN);
  SDL_Renderer *ren = SDL_CreateRenderer(win, NULL);
  RenderTarget rt; rt.renderer = ren; rt.w = W; rt.h = H;
  const char *budgets[] = {"1200000", "600000", "280000", "100000"};
  for (int b = 0; b < 4; b++) {
    setenv("GLUQLO_FISH_PIXELS", budgets[b], 1);
    // warm
    render_fish_photo_scene(&rt, 0, 20000, 768, 1.0, 3);
    Uint64 t0 = SDL_GetTicksNS();
    const int N = 10;
    for (int i = 0; i < N; i++)
      render_fish_photo_scene(&rt, 0, 20000 + i * 100, 768, 1.0, 3);
    Uint64 t1 = SDL_GetTicksNS();
    printf("budget %7s: %.1f ms/frame (kind 0, 1920x1080)\n",
           budgets[b], (t1 - t0) / 1e6 / N);
  }
  SDL_DestroyRenderer(ren); SDL_DestroyWindow(win); SDL_Quit();
  return 0;
}
