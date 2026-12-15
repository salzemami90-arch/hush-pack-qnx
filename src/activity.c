#include "activity.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
int activity_init(ActivityEngine *e,size_t n){
 memset(e,0,sizeof(*e));if(!n||n>4096)return 0;
 e->dogs=calloc(n,sizeof(*e->dogs));if(!e->dogs)return 0;e->count=n;return 1;
}
void activity_reset(ActivityEngine *e){if(e->dogs)memset(e->dogs,0,e->count*sizeof(*e->dogs));}
void activity_free(ActivityEngine *e){free(e->dogs);memset(e,0,sizeof(*e));}
const char *activity_name(ActivityKind k){return k==ACT_REST?"resting":k==ACT_WALK?"walking":k==ACT_RUN?"running":"unknown";}
int activity_sample(ActivityEngine *e,size_t i,uint64_t seq,uint64_t us,double x,double y){
 if(i>=e->count)return 0;
 ActivityDog *d=&e->dogs[i];
 if(!isfinite(x)||!isfinite(y)||fabs(x)>1e6||fabs(y)>1e6||!seq||(d->seeded&&(seq<=d->last_seq||us<=d->last_us))){d->rejected++;return 0;}
 if(!d->seeded){d->seeded=1;d->x=x;d->y=y;d->last_us=us;d->last_seq=seq;return 1;}
 uint64_t dt=us-d->last_us;double distance=hypot(x-d->x,y-d->y),speed=distance*1e6/dt;
 d->x=x;d->y=y;d->last_us=us;d->last_seq=seq;
 if(dt>ACTIVITY_MAX_GAP_US||speed>ACTIVITY_MAX_MPS){d->unknown_us+=dt;d->speed_mps=0;d->kind=ACT_UNKNOWN;d->rejected++;return 0;}
 d->speed_mps=speed;if(speed>d->peak_mps)d->peak_mps=speed;
 if(speed<=ACTIVITY_REST_MAX_MPS){d->kind=ACT_REST;d->rest_us+=dt;}
 else{d->distance_m+=distance;if(speed<ACTIVITY_RUN_MIN_MPS){d->kind=ACT_WALK;d->walk_us+=dt;}else{d->kind=ACT_RUN;d->run_us+=dt;}}
 return 1;
}
