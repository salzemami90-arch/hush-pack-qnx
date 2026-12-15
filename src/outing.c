#include "outing.h"
#include <math.h>
#include <string.h>
static const double dx[]={-.8,.8,-1.2,1.2},dy[]={.7,.7,-.6,-.6};
int outing_start(Outing *o,unsigned id,int leash){
 if(o->active||!id||(leash!=0&&leash!=1))return 0;
 memset(o,0,sizeof(*o));o->active=1;o->id=id;o->leash=leash;o->mode_count=1;o->modes[0]=(OutingMode){0,leash};
 for(unsigned i=0;i<OUTING_DOGS;i++){o->x[i]=dx[i];o->y[i]=dy[i];}return 1;
}
int outing_mode(Outing *o,int leash){
 if(!o->active||(leash!=0&&leash!=1))return 0;
 if(o->leash==leash)return 1;
 if(o->mode_count==OUTING_MODES)return 0;
 o->leash=leash;o->modes[o->mode_count++]=(OutingMode){o->elapsed_us,leash};return 1;
}
int outing_step(Outing *o,uint64_t elapsed){
 if(!o->active||elapsed<o->elapsed_us||elapsed>OUTING_MAX_US)return 0;
 double dt=(elapsed-o->elapsed_us)/1e6;if(dt>.5)return 0;
 if(o->leash)o->oy+=dt;
 double t=elapsed/1e6;
 for(unsigned i=0;i<OUTING_DOGS;i++){
  double tx,ty;
  if(o->leash){tx=o->ox+dx[i];ty=o->oy+dy[i];}
  else {double radius=i==2?8+22*(.5-.5*cos(t*.3)):4+2*i;double angle=i==2?-.6435011087932844:i*1.5707963267948966+t*.25;tx=o->ox+radius*cos(angle);ty=o->oy+radius*sin(angle);}
  double vx=tx-o->x[i],vy=ty-o->y[i],distance=hypot(vx,vy),step=fmin(distance,3*dt);
  if(distance>0){o->x[i]+=vx*step/distance;o->y[i]+=vy*step/distance;}
 }
 o->elapsed_us=elapsed;return 1;
}
int outing_end(Outing *o){if(!o->active)return 0;o->active=0;o->done=1;return 1;}
int outing_gathering(const Outing *o){if(!o->leash)return 0;for(unsigned i=0;i<OUTING_DOGS;i++)if(hypot(o->x[i]-o->ox,o->y[i]-o->oy)>2)return 1;return 0;}
