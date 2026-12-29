// Dump the intermediate terms at (292,478) from the OLD single pass.
#include "fish_photo_old.c"
#include <cstdio>
int main() {
  if (!SDL_Init(SDL_INIT_VIDEO)) return 1;
  int rw=1280,rh=800; double u=0.3255; Uint32 seed=12499;
  photo_seed_salt=seed*0x9e3779b9u;
  bool reef=true; double t=35.0;
  double horizon=rh*0.56;
  int x=292,y=478;
  double depth=y/(double)rh;
  double z=clamp01((y-horizon)/(rh-horizon));
  double haze=(1.0-z)*0.25;
  double edge=smooth(horizon-12.0*u,horizon+24.0*u,y);
  double cell=10.0;
  double inv_cx=1.0/(cell*u),inv_cy=1.0/(cell*u*0.72);
  double vy=(y-horizon)*inv_cy;
  int iy=(int)floor(vy);
  double px_row[3][512],py_row[3][512],id_row[3][512];
  int cx0=(int)floor(-inv_cx)-1,cxn=(int)floor(rw*inv_cx)+2;
  for(int yy=0;yy<3;yy++){int cy=iy+yy-1;
    for(int cx=cx0;cx<=cxn;cx++){int k=cx-cx0;
      px_row[yy][k]=cx+0.16+rnd(cx,cy,51)*0.68;
      py_row[yy][k]=cy+0.16+rnd(cx,cy,52)*0.68;
      id_row[yy][k]=rnd(cx,cy,53);}}
  double vx=x*inv_cx; int ix=(int)floor(vx);
  double best=1e9,second=1e9,by=0,id=0; int kx=ix-cx0;
  for(int yy=0;yy<3;yy++)for(int xx=-1;xx<=1;xx++){int k=kx+xx;
    if(k<0||k>cxn-cx0)continue;
    double dx=vx-px_row[yy][k],dy=(vy-py_row[yy][k])*1.18;
    double dd=dx*dx+dy*dy;
    if(dd<best){second=best;best=dd;by=dy;id=id_row[yy][k];}
    else if(dd<second)second=dd;}
  best=sqrt(best);second=sqrt(second);
  double gap=second-best;
  double grain=noise(x/(2.3*u),y/(2.3*u),57)-0.5;
  double caustic_y=sin(y/(31.0*u)-t*0.23);
  double cs=sin(x/(27.0*u)+sin(y/(19.0*u)+t*0.4))*caustic_y;
  double caustic=cs>0?pow(cs,8.0):0;
  printf("y=%d horizon=%.1f z=%.3f haze=%.3f edge=%.3f gap=%.4f caustic=%.4f\n",
         y,horizon,z,haze,edge,gap,caustic);
  double nz=sqrt(fmax(0.0,1.0-best*best*1.35));
  double lit=0.60+nz*0.31-by*0.14+grain*0.15+caustic*0.16;
  double r=(55+id*65)*lit,g=(91+id*59)*lit,b=(91+id*51)*lit;
  printf("cobble pre-haze: %.1f %.1f %.1f (lit=%.3f)\n",r,g,b,lit);
  SDL_Quit(); return 0;
}
