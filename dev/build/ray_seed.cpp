// Same scene, two seeds: the diagonal rays must differ.
#include <SDL3/SDL.h>
#include <cstdio>
#include "../../src/scene_gallery.h"
void render_fish_gallery(RenderTarget*, int, Uint32, int, double, Uint32);
int main(int argc, char**argv) {
  if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
  int kind = argc>1?atoi(argv[1]):0;
  int W=1280,H=800;
  SDL_Window*win=SDL_CreateWindow("w",W,H,SDL_WINDOW_HIDDEN);
  SDL_Renderer*ren=SDL_CreateRenderer(win,NULL);
  RenderTarget rt; rt.renderer=ren; rt.w=W; rt.h=H;
  Uint32 seeds[2]={12345u, 98765u};
  for(int i=0;i<2;i++){
    SDL_SetRenderDrawColor(ren,0,0,0,255); SDL_RenderClear(ren);
    render_fish_gallery(&rt,kind,20000,768,1.0,seeds[i]);
    SDL_RenderPresent(ren);
    SDL_Surface*s=SDL_RenderReadPixels(ren,NULL);
    char path[128]; snprintf(path,sizeof path,"dev/captures/fish/rays/k%d_seed%u.bmp",kind,seeds[i]);
    SDL_SaveBMP(s,path); SDL_DestroySurface(s);
  }
  SDL_DestroyRenderer(ren); SDL_DestroyWindow(win); SDL_Quit(); return 0;
}
