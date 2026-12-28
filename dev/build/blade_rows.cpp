#include "../../src/fish_photo.c"
#include <cstdio>
int main(){
  if(!SDL_Init(SDL_INIT_VIDEO))return 1;
  int W=1448,H=815;
  Uint8*buf=(Uint8*)malloc((size_t)W*H*4);
  PhotoCtx p={buf,W*4,W,H,1.0,20.0,3};
  photo_seed_salt=3*0x9e3779b9u;
  // one representative blade
  int id=3,blade=4;
  double x=p.w*(0.04+3*0.115),base=p.h*0.92,height=p.h*(0.45+rnd(3,0,750)*0.35);
  constexpr int NN=24; double sx[NN+1],sy[NN+1];
  double lean=(rnd(id,0,731)-0.5)*height*0.18;
  for(int j=0;j<=NN;j++){double f=j/(double)NN;
    double sway=sin(p.t*0.34+id*1.71+f*2.4)*pow(f,1.65)*height*0.11;
    double sec=sin(p.t*0.53+id*0.9+f*5.2)*f*f*height*0.025;
    sx[j]=x+lean*f+sway+sec; sy[j]=base-height*f+sin(f*SCENE_PI)*height*0.018;}
  double f=0.16+4*0.083+(rnd(4,id,732)-0.5)*0.042;
  int node=(int)fmin(NN-1.0,fmax(0.0,floor(f*NN)));
  double q=clamp01(f*NN-node);
  double ax=sx[node]+(sx[node+1]-sx[node])*q, ay=sy[node]+(sy[node+1]-sy[node])*q;
  double side=(4&1)?1.0:-1.0;
  double len=height*(0.28+rnd(4,id,734)*0.22)*(1.08-f*0.30);
  double petiole=(3.0+rnd(4,id,735)*3.0)*p.u;
  double bx=ax+side*petiole, by=ay-(1.0+rnd(4,id,736)*2.0)*p.u;
  double rise=0.10+rnd(4,id,737)*0.50, phase=id*1.37+4*2.17;
  // replicate blade geometry
  constexpr int N=20;
  double xs[N+1],ys[N+1],left[N+1],right[N+1];
  double half_max=len*(0.052+rnd(blade,id,726)*0.022);
  double turns=5.0+rnd(blade,id,727)*4.0;
  double minx=1e9,maxx=-1e9,miny=1e9,maxy=-1e9,pad=0;
  for(int i=0;i<=N;i++){double s=i/(double)N;
    double wave=sin(s*6.4+phase-p.t*0.58),ripple=sin(s*14.2+phase*1.7-p.t*0.81);
    xs[i]=bx+side*len*(0.82*s+0.10*sin(s*SCENE_PI))+wave*len*0.105*s+ripple*len*0.028*s;
    ys[i]=by-len*(rise*s+0.07*sin(s*SCENE_PI))+sin(s*7.2+phase-p.t*0.66)*len*0.048*s;
    double taper=pow(fmax(0.0,sin(s*SCENE_PI)),0.62)*(1.0-s*0.22);
    double twist=phase*0.7+s*turns-p.t*0.38;
    double projected=0.42+0.58*fabs(cos(twist));
    double half=half_max*taper*projected;
    left[i]=half*(1.0+0.16*sin(s*24.0+phase)+0.07*sin(s*51.0+id));
    right[i]=half*(1.0+0.15*sin(s*21.0+phase+1.8)+0.08*sin(s*47.0+blade));
    pad=fmax(pad,fmax(left[i],right[i]));
    minx=fmin(minx,xs[i]);maxx=fmax(maxx,xs[i]);miny=fmin(miny,ys[i]);maxy=fmax(maxy,ys[i]);}
  printf("blade bbox: x %.0f..%.0f (w=%.0f) y %.0f..%.0f (h=%.0f) pad=%.1f half_max=%.1f\n",
         minx,maxx,maxx-minx,miny,maxy,maxy-miny,pad,half_max);
  double m=half_max*2.0+2.0;
  double by0[N],by1[N];
  for(int i=0;i<N;i++){by0[i]=fmin(ys[i],ys[i+1])-m;by1[i]=fmax(ys[i],ys[i+1])+m;}
  int y0=(int)fmax(0.0,floor(miny-pad-2.0)),y1=(int)fmin(p.h-1.0,ceil(maxy+pad+2.0));
  int hist[21]={0};
  for(int y=y0;y<=y1;y++){int n=0;for(int i=0;i<N;i++)if(y>=by0[i]&&y<=by1[i])n++;hist[n]++;}
  printf("active-segments-per-row histogram:\n");
  for(int n=0;n<=20;n++)if(hist[n])printf("  %2d segs: %d rows\n",n,hist[n]);
  free(buf);SDL_Quit();return 0;
}
