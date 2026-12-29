// Old vs new water_and_bed at the EXACT harness raster for kind 2, 1280x800.
#include "../../src/fish_photo.c"
#include <cstdio>
int main() {
  if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
  int W=1280,H=800;
  double output_pixels=W*(double)H;
  double reference=fmin(0.75,sqrt(100000.0/output_pixels));
  double budget=1200000.0;
  double resolution=fmin(1.0,sqrt(budget/output_pixels));
  int rw=(int)(W*resolution),rh=(int)(H*resolution);
  double geometry_unit=800/768.0*(reference/resolution);
  double geometry_floor=0.4*(reference/resolution);
  double u=geometry_unit<geometry_floor?geometry_floor:geometry_unit;
  Uint32 seed=12345u+2*77u;
  printf("raster %dx%d u=%.4f seed=%u\n",rw,rh,u,seed);
  Uint8 *buf=(Uint8*)malloc((size_t)rw*rh*4);
  PhotoCtx p={buf,rw*4,rw,rh,u,35.0,seed};
  photo_seed_salt=seed*0x9e3779b9u;
  water_and_bed(&p,true);
  // diff pixel (292,478) at 1280x800 -> raster coords
  int x=(int)(292*resolution),y=(int)(478*resolution);
  Uint8*q=buf+y*rw*4+x*4;
  printf("new @(%d,%d): %d %d %d\n",x,y,q[0],q[1],q[2]);
  free(buf); SDL_Quit(); return 0;
}
