// Count pixels: scanned vs covered, and time the nearest-seg scan alone.
#include "../../src/fish_photo.c"
#include <cstdio>
static long scanned=0, covered=0;
// copy of fish_kelp_blade with counters and a no-shade mode
static void blade_count(PhotoCtx *p, double ax, double ay, double len, double side,
                        double rise, double phase, int id, int blade, double alpha, int shade) {
  constexpr int N = 20;
  double xs[N+1], ys[N+1], left[N+1], right[N+1];
  double minx=1e9,maxx=-1e9,miny=1e9,maxy=-1e9,pad=0;
  double half_max=len*(0.052+rnd(blade,id,726)*0.022);
  double turns=5.0+rnd(blade,id,727)*4.0;
  for(int i=0;i<=N;i++){ double s=i/(double)N;
    double wave=sin(s*6.4+phase-p->t*0.58), ripple=sin(s*14.2+phase*1.7-p->t*0.81);
    xs[i]=ax+side*len*(0.82*s+0.10*sin(s*SCENE_PI))+wave*len*0.105*s+ripple*len*0.028*s;
    ys[i]=ay-len*(rise*s+0.07*sin(s*SCENE_PI))+sin(s*7.2+phase-p->t*0.66)*len*0.048*s;
    double taper=pow(fmax(0.0,sin(s*SCENE_PI)),0.62)*(1.0-s*0.22);
    double twist=phase*0.7+s*turns-p->t*0.38;
    double projected=0.42+0.58*fabs(cos(twist));
    double half=half_max*taper*projected;
    left[i]=half*(1.0+0.16*sin(s*24.0+phase)+0.07*sin(s*51.0+id));
    right[i]=half*(1.0+0.15*sin(s*21.0+phase+1.8)+0.08*sin(s*47.0+blade));
    pad=fmax(pad,fmax(left[i],right[i]));
    minx=fmin(minx,xs[i]);maxx=fmax(maxx,xs[i]);miny=fmin(miny,ys[i]);maxy=fmax(maxy,ys[i]); }
  int x0=(int)fmax(0.0,floor(minx-pad-2.0)),x1=(int)fmin(p->w-1.0,ceil(maxx+pad+2.0));
  int y0=(int)fmax(0.0,floor(miny-pad-2.0)),y1=(int)fmin(p->h-1.0,ceil(maxy+pad+2.0));
  double variant=rnd(blade,id,728);
  double vx[N],vy[N],l2[N],slen[N],bx0[N],bx1[N],by0[N],by1[N];
  double m=half_max*2.0+2.0;
  for(int i=0;i<N;i++){ vx[i]=xs[i+1]-xs[i];vy[i]=ys[i+1]-ys[i];
    l2[i]=vx[i]*vx[i]+vy[i]*vy[i]+1e-9; slen[i]=sqrt(l2[i]);
    bx0[i]=fmin(xs[i],xs[i+1])-m;bx1[i]=fmax(xs[i],xs[i+1])+m;
    by0[i]=fmin(ys[i],ys[i+1])-m;by1[i]=fmax(ys[i],ys[i+1])+m; }
  for(int y=y0;y<=y1;y++){
    int act[N],nact=0;
    for(int i=0;i<N;i++) if(y>=by0[i]&&y<=by1[i]) act[nact++]=i;
    if(!nact)continue;
    int rxa=x1+1,rxb=x0-1;
    for(int a=0;a<nact;a++){int i=act[a];
      int ia=(int)fmax((double)x0,floor(bx0[i])),ib=(int)fmin((double)x1,ceil(bx1[i]));
      if(ia<rxa)rxa=ia; if(ib>rxb)rxb=ib; }
    for(int x=rxa;x<=rxb;x++){
      scanned++;
      double best=1e9,along=0,signed_side=0; int seg=0;
      for(int a=0;a<nact;a++){int i=act[a];
        if(x<bx0[i]||x>bx1[i])continue;
        double q=clamp01(((x-xs[i])*vx[i]+(y-ys[i])*vy[i])/l2[i]);
        double dx=x-(xs[i]+vx[i]*q),dy=y-(ys[i]+vy[i]*q);
        double d2=dx*dx+dy*dy;
        if(d2<best){best=d2;seg=i;along=q;signed_side=(dx*-vy[i]+dy*vx[i])/slen[i];} }
      if(best>=1e9)continue;
      double s=(seg+along)/N;
      double wl=left[seg]+(left[seg+1]-left[seg])*along, wr=right[seg]+(right[seg+1]-right[seg])*along;
      double width=signed_side>0?wl:wr;
      if(best>(width+0.75)*(width+0.75))continue;
      double dist=sqrt(best);
      double cover=1.0-smooth(width-0.65,width+0.75,dist);
      if(cover<=0)continue;
      covered++;
      if(!shade)continue;
      double ny=clamp01(fabs(signed_side)/(width+0.35))*(signed_side<0?-1:1);
      double nz=sqrt(fmax(0.0,1.0-ny*ny));
      double twist=phase*0.7+s*turns-p->t*0.38;
      double fold=0.5+0.5*cos(twist+ny*1.8);
      double corrugation=sin(ny*7.5+twist*0.65+sin(s*18.0)*0.3);
      double light=0.46+nz*0.30+fold*0.22+corrugation*0.09-ny*0.10;
      double edge=smooth(0.68,1.0,fabs(ny));
      double rib=exp(-ny*ny/0.035)*(1.0-edge);
      double grain=(rnd(x,y,729+blade)-0.5)*3.0;
      double r=(88+variant*38)*light+edge*20-rib*7+grain;
      double g=(83+variant*30)*light+edge*24-rib*5+grain;
      double b=(29+variant*18)*light+edge*10-rib*2+grain*0.5;
      blend(p,x,y,r,g,b,cover*alpha*0.90*(1.0-edge*0.48));
    }
  }
}
static double ms(Uint64 a,Uint64 b){return (b-a)/1e6;}
int main(){
  if(!SDL_Init(SDL_INIT_VIDEO))return 1;
  int W=1448,H=815;
  Uint8*buf=(Uint8*)malloc((size_t)W*H*4);
  PhotoCtx p={buf,W*4,W,H,1.0,20.0,3};
  photo_seed_salt=3*0x9e3779b9u;
  for(int shade=0;shade<2;shade++){
    scanned=covered=0;
    Uint64 t0=SDL_GetTicksNS();
    const int N=10;
    for(int i=0;i<N;i++){ p.t=20.0+i*0.1;
      for(int k=0;k<15;k++){
        int id=k<9?k:20+(k-9);
        double x=k<9?p.w*(0.04+k*0.115):p.w*(0.02+(k-9)*0.19);
        double base=k<9?p.h*0.92:p.h*1.02;
        double height=k<9?p.h*(0.45+rnd(k,0,750)*0.35):p.h*(0.40+rnd(k-9,0,762)*0.28);
        double alpha=k<9?0.48:0.82;
        constexpr int NN=24; double sx[NN+1],sy[NN+1];
        double lean=(rnd(id,0,731)-0.5)*height*0.18;
        for(int j=0;j<=NN;j++){double f=j/(double)NN;
          double sway=sin(p.t*0.34+id*1.71+f*2.4)*pow(f,1.65)*height*0.11;
          double sec=sin(p.t*0.53+id*0.9+f*5.2)*f*f*height*0.025;
          sx[j]=x+lean*f+sway+sec; sy[j]=base-height*f+sin(f*SCENE_PI)*height*0.018;}
        for(int j=0;j<9;j++){
          double f=0.16+j*0.083+(rnd(j,id,732)-0.5)*0.042;
          int node=(int)fmin(NN-1.0,fmax(0.0,floor(f*NN)));
          double q=clamp01(f*NN-node);
          double ax=sx[node]+(sx[node+1]-sx[node])*q, ay=sy[node]+(sy[node+1]-sy[node])*q;
          double side=(j&1)?1.0:-1.0; if(rnd(j,id,733)>0.82)side=-side;
          double len=height*(0.28+rnd(j,id,734)*0.22)*(1.08-f*0.30);
          double petiole=(3.0+rnd(j,id,735)*3.0)*p.u;
          double bx=ax+side*petiole, by=ay-(1.0+rnd(j,id,736)*2.0)*p.u;
          blade_count(&p,bx,by,len,side,0.10+rnd(j,id,737)*0.50,id*1.37+j*2.17,id,j,alpha,shade);
        }
      }
    }
    Uint64 t1=SDL_GetTicksNS();
    printf("shade=%d: %.1f ms/frame, scanned=%ld covered=%ld (%.1f%%)\n",
           shade, ms(t0,t1)/N, scanned/N, covered/N, 100.0*covered/scanned);
  }
  free(buf);SDL_Quit();return 0;
}
