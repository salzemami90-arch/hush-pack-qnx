#include "pulse.h"
#include "activity.h"
#include "activity_demo.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
static int passed,failed;
#define CHECK(n,c) do{int ok=(c);printf("{\"kind\":\"test\",\"suite\":\"wellness\",\"name\":\"%s\",\"passed\":%s}\n",n,ok?"true":"false");if(ok)passed++;else failed++;}while(0)
int main(void){Pulse p={0},other={0};
 CHECK("no_sample_unavailable",!strcmp(pulse_status(&p,0),"unavailable"));
 CHECK("valid_first_sample",pulse_sample(&p,0,100,1)&&p.count==1);
 CHECK("duplicate_rejected",!pulse_sample(&p,0,200,1)&&p.count==1);
 CHECK("fresh_at_boundary",!strcmp(pulse_status(&p,PULSE_STALE_US),"valid"));
 CHECK("stale_after_boundary",!strcmp(pulse_status(&p,PULSE_STALE_US+1),"stale"));
 CHECK("recovered_after_gap",pulse_sample(&p,4000000,120,1)&&!strcmp(pulse_status(&p,4000000),"valid"));
 CHECK("poor_signal_not_counted",!pulse_sample(&p,5000000,250,0)&&p.count==2&&!strcmp(pulse_status(&p,5000000),"poor_signal"));
 CHECK("nan_rejected",!pulse_sample(&p,6000000,NAN,1));
 CHECK("zero_rejected",!pulse_sample(&p,7000000,0,1));
 CHECK("invalid_transport_value",!pulse_sample(&p,8000000,401,1));
 CHECK("average_only_valid_samples",p.sum/p.count==110&&p.peak==120);
 CHECK("backwards_time_rejected",!pulse_sample(&p,7000000,90,1));
 CHECK("independent_collars",pulse_sample(&other,0,80,1)&&other.count==1&&p.count==2);
 memset(&p,0,sizeof(p));CHECK("reset_clears_history",p.count==0&&!strcmp(pulse_status(&p,0),"unavailable"));
 ActivityEngine e;CHECK("leash_registry",activity_init(&e,4));double ox=0,oy=0;int near=1;
 for(unsigned f=0;f<=ACTIVITY_FRAMES;f++)for(unsigned i=0;i<4;i++){double x,y;activity_leash_position(i,f*ACTIVITY_FRAME_US,&x,&y,&ox,&oy);activity_sample(&e,i,f+1,f*ACTIVITY_FRAME_US,x,y);if(hypot(x-ox,y-oy)>1.5)near=0;}
 CHECK("owner_walks_24_metres",ox==0&&oy==24);
 CHECK("all_collars_stay_near_owner",near);
 for(unsigned i=0;i<4;i++){char label[64];snprintf(label,sizeof(label),"collar_%u_walks_with_owner",i);CHECK(label,fabs(e.dogs[i].distance_m-24)<1e-6&&e.dogs[i].walk_us==24000000&&e.dogs[i].unknown_us==0);}
 activity_free(&e);
 printf("{\"kind\":\"wellness_test_summary\",\"passed\":%d,\"failed\":%d}\n",passed,failed);return failed?1:0;
}
