#include "collar_clock.h"
#include <math.h>
/* Two beacon pairs. The simulated host timestamp error is bounded by
   500 us per beacon. Reject a reset or a fit outside the model. */
int align_clock(CollarClock *c,int64_t l0,int64_t h0,int64_t l1,int64_t h1){
    if(!c)return 0;
    *c=(CollarClock){0};
    if(l0<0||h0<0||l1<=l0||h1<=h0||h1-h0<1000000)return 0;
    if(fabs((double)(l1-l0)/(double)(h1-h0)-1.0)>.002)return 0;
    *c=(CollarClock){l1,h1,l1-l0,h1-h0,1};
    return 1;
}
int convert_clock(const CollarClock *c,int64_t local,int64_t *stamp,int64_t *uncertainty){
    if(!c||!stamp||!uncertainty||!c->valid||local<c->local_anchor)return 0;
    int64_t elapsed=local-c->local_anchor;
    if(elapsed>12000000||c->hub_anchor>INT64_MAX-13000000)return 0;
    double scale=(double)elapsed/(double)c->local_span;
    *stamp=c->hub_anchor+llround(scale*c->hub_span);
    *uncertainty=(int64_t)ceil(500.0+1000.0*scale)+3;
    return 1;
}
