// New cached path: dump cob/csc and the animated addition at (292,478).
#include "../../src/fish_photo.c"
#include <cstdio>
int main() {
  if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
  int rw=1280,rh=800; double u=0.3255; Uint32 seed=12499;
  Uint8 *buf=(Uint8*)malloc((size_t)rw*rh*4);
  PhotoCtx p={buf,rw*4,rw,rh,u,35.0,seed};
  photo_seed_salt=seed*0x9e3779b9u;
  water_and_bed(&p,true);
  int x=292,y=478;
  BedBase *b=NULL;
  for(int i=0;i<2;i++) if(bed_cache[i].px&&bed_cache[i].w==rw) b=&bed_cache[i];
  size_t idx=(size_t)y*rw+x;
  printf("cob: %.1f %.1f %.1f  csc: %.4f\n",
         b->cob[idx*3],b->cob[idx*3+1],b->cob[idx*3+2],b->csc[idx]);
  Uint8*q=buf+y*rw*4+x*4;
  printf("final: %d %d %d\n",q[0],q[1],q[2]);
  free(buf); SDL_Quit(); return 0;
}
