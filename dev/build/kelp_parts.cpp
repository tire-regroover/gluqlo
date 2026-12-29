// Break down kind-0 frame cost: water_and_bed vs kelp vs fish vs particles.
#include "../../src/fish_photo.c"
#include <cstdio>
static double ms(Uint64 a, Uint64 b){ return (b-a)/1e6; }
int main() {
  if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
  int W = 1448, H = 815; // ~1.18M px, the 1080p raster at budget 1.2M
  size_t n = (size_t)W*H*4;
  Uint8 *buf = (Uint8*)malloc(n);
  PhotoCtx p = {buf, W*4, W, H, 1.0, 20.0, 3};
  photo_seed_salt = 3 * 0x9e3779b9u;
  const int N = 10;
  Uint64 t0,t1;
  // water_and_bed (cached path)
  water_and_bed(&p, false);
  t0 = SDL_GetTicksNS();
  for (int i=0;i<N;i++){ p.t = 20.0+i*0.1; water_and_bed(&p, false); }
  t1 = SDL_GetTicksNS();
  printf("water_and_bed : %6.1f ms\n", ms(t0,t1)/N);
  // kelp plants
  t0 = SDL_GetTicksNS();
  for (int i=0;i<N;i++){ p.t = 20.0+i*0.1;
    for (int k=0;k<9;k++) fish_kelp_plant(&p, p.w*(0.04+k*0.115), p.h*0.92, p.h*(0.45+rnd(k,0,750)*0.35), k, 0.48);
    for (int k=0;k<6;k++) fish_kelp_plant(&p, p.w*(0.02+k*0.19), p.h*1.02, p.h*(0.40+rnd(k,0,762)*0.28), 20+k, 0.82);
  }
  t1 = SDL_GetTicksNS();
  printf("kelp (15)     : %6.1f ms\n", ms(t0,t1)/N);
  // 37 salmon
  t0 = SDL_GetTicksNS();
  for (int i=0;i<N;i++){ p.t = 20.0+i*0.1; double mt=p.t;
    for (int k=0;k<34;k++){ double lane=k%2;
      Salmon f={p.w*(0.08+rnd(k,0,751)*0.84)+sin(mt*0.35+k)*16*p.u, p.h*(lane?0.57:0.27)+sin(mt*0.48+k*1.3)*14*p.u,
        (13+rnd(k,0,752)*19)*p.u,(double)(k%3?-1:1),sin(mt*0.3+k)*0.04,mt*3.0+k,lane?0.62:0.86,lane?0.46:0.70,750+k,1};
      draw_salmon(&p,&f); }
    Salmon bass={p.w*0.44+sin(mt*0.24)*50*p.u,p.h*0.41,132*p.u,-1,sin(mt*0.32)*0.04,mt*2.7,0.86,0.94,760,0};
    draw_salmon(&p,&bass);
    for (int k=0;k<2;k++){ Salmon r={p.w*(0.23+k*0.52),p.h*(0.74+k*0.05),63*p.u,(double)(k?1:-1),0,mt*1.9+k,0.62,0.74,761+k,5}; draw_salmon(&p,&r); }
  }
  t1 = SDL_GetTicksNS();
  printf("salmon (37)   : %6.1f ms\n", ms(t0,t1)/N);
  t0 = SDL_GetTicksNS();
  for (int i=0;i<N;i++){ p.t=20.0+i*0.1; particles(&p,false); }
  t1 = SDL_GetTicksNS();
  printf("particles     : %6.1f ms\n", ms(t0,t1)/N);
  free(buf); SDL_Quit(); return 0;
}
