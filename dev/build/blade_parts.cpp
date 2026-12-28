// Split fish_kelp_plant cost: stipe strokes vs blades vs bladders.
#include "../../src/fish_photo.c"
#include <cstdio>
static double ms(Uint64 a, Uint64 b){ return (b-a)/1e6; }
int main() {
  if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
  int W=1448,H=815;
  Uint8 *buf=(Uint8*)malloc((size_t)W*H*4);
  PhotoCtx p={buf,W*4,W,H,1.0,20.0,3};
  photo_seed_salt=3*0x9e3779b9u;
  const int N=10; Uint64 t0,t1;
  // full plants
  t0=SDL_GetTicksNS();
  for(int i=0;i<N;i++){ p.t=20.0+i*0.1;
    for(int k=0;k<9;k++) fish_kelp_plant(&p,p.w*(0.04+k*0.115),p.h*0.92,p.h*(0.45+rnd(k,0,750)*0.35),k,0.48);
    for(int k=0;k<6;k++) fish_kelp_plant(&p,p.w*(0.02+k*0.19),p.h*1.02,p.h*(0.40+rnd(k,0,762)*0.28),20+k,0.82);
  }
  t1=SDL_GetTicksNS();
  printf("full plants : %6.1f ms\n", ms(t0,t1)/N);
  // blades only: replicate the blade loop from fish_kelp_plant
  t0=SDL_GetTicksNS();
  for(int i=0;i<N;i++){ p.t=20.0+i*0.1;
    for(int k=0;k<15;k++){
      int id=k<9?k:20+(k-9);
      double x=k<9?p.w*(0.04+k*0.115):p.w*(0.02+(k-9)*0.19);
      double base=k<9?p.h*0.92:p.h*1.02;
      double height=k<9?p.h*(0.45+rnd(k,0,750)*0.35):p.h*(0.40+rnd(k-9,0,762)*0.28);
      double alpha=k<9?0.48:0.82;
      constexpr int NN=24; double sx[NN+1],sy[NN+1];
      double lean=(rnd(id,0,731)-0.5)*height*0.18;
      for(int j=0;j<=NN;j++){ double f=j/(double)NN;
        double sway=sin(p.t*0.34+id*1.71+f*2.4)*pow(f,1.65)*height*0.11;
        double sec=sin(p.t*0.53+id*0.9+f*5.2)*f*f*height*0.025;
        sx[j]=x+lean*f+sway+sec; sy[j]=base-height*f+sin(f*SCENE_PI)*height*0.018; }
      for(int j=0;j<9;j++){
        double f=0.16+j*0.083+(rnd(j,id,732)-0.5)*0.042;
        int node=(int)fmin(NN-1.0,fmax(0.0,floor(f*NN)));
        double q=clamp01(f*NN-node);
        double ax=sx[node]+(sx[node+1]-sx[node])*q, ay=sy[node]+(sy[node+1]-sy[node])*q;
        double side=(j&1)?1.0:-1.0; if(rnd(j,id,733)>0.82)side=-side;
        double len=height*(0.28+rnd(j,id,734)*0.22)*(1.08-f*0.30);
        double petiole=(3.0+rnd(j,id,735)*3.0)*p.u;
        double bx=ax+side*petiole, by=ay-(1.0+rnd(j,id,736)*2.0)*p.u;
        fish_kelp_blade(&p,bx,by,len,side,0.10+rnd(j,id,737)*0.50,id*1.37+j*2.17,id,j,alpha);
      }
    }
  }
  t1=SDL_GetTicksNS();
  printf("blades only : %6.1f ms\n", ms(t0,t1)/N);
  free(buf); SDL_Quit(); return 0;
}
