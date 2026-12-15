#include "activity_demo.h"
#include <math.h>
static double span(double t,double from,double to){return fmax(0,fmin(t,to)-from);}
double activity_demo_path(unsigned i,uint64_t us){double t=us/1e6;
 switch(i){case 0:return span(t,0,6)+3*span(t,18,24);case 1:return span(t,8,20);case 2:return span(t,0,4)+3*span(t,4,20);default:return 3*span(t,6,12)+span(t,12,18);}
}
void activity_demo_position(unsigned i,uint64_t us,double *x,double *y){double radius=4+2*i,angle=i*1.5707963267948966+activity_demo_path(i,us)/radius;*x=radius*cos(angle);*y=radius*sin(angle);}

void activity_leash_position(unsigned i,uint64_t us,double *x,double *y,double *ox,double *oy){
 static const double dx[]={-0.8,0.8,-1.2,1.2},dy[]={0.7,0.7,-0.6,-0.6};
 *ox=0;*oy=us/1e6;*x=*ox+dx[i%4];*y=*oy+dy[i%4];
}
