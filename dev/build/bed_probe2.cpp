// Compare old single-pass water_and_bed vs new cached at the same pixel.
#define main old_main_unused
#include "fish_photo_old.c"
#undef main
#include <cstdio>
// old water_and_bed is static in the included file; call it directly.
int main() {
  if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
  int rw=1280,rh=800; double u=0.3255; Uint32 seed=12499;
  Uint8 *buf=(Uint8*)malloc((size_t)rw*rh*4);
  PhotoCtx p={buf,rw*4,rw,rh,u,35.0,seed};
  photo_seed_salt=seed*0x9e3779b9u;
  water_and_bed(&p,true);
  int x=292,y=478;
  Uint8*q=buf+y*rw*4+x*4;
  printf("old @(%d,%d): %d %d %d\n",x,y,q[0],q[1],q[2]);
  free(buf); SDL_Quit(); return 0;
}
