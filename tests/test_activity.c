#include "activity.h"
#include "activity_demo.h"
#include <stdio.h>
#include <math.h>
static int passed,failed;
#define CHECK(n,c) do{int ok=(c);printf("{\"kind\":\"test\",\"suite\":\"activity\",\"name\":\"%s\",\"passed\":%s}\n",n,ok?"true":"false");if(ok)passed++;else failed++;}while(0)
int main(void){ActivityEngine e;CHECK("reject_zero_registry",!activity_init(&e,0));CHECK("runtime_registry_64",activity_init(&e,64));
 CHECK("first_sample_adds_no_distance",activity_sample(&e,0,1,0,0,0)&&e.dogs[0].distance_m==0&&e.dogs[0].kind==ACT_UNKNOWN);
 CHECK("walking_from_positions",activity_sample(&e,0,2,100000,.1,0)&&e.dogs[0].kind==ACT_WALK&&fabs(e.dogs[0].distance_m-.1)<1e-9);
 CHECK("running_from_positions",activity_sample(&e,0,3,200000,.4,0)&&e.dogs[0].kind==ACT_RUN&&e.dogs[0].run_us==100000);
 CHECK("stationary_is_rest",activity_sample(&e,0,4,300000,.4,0)&&e.dogs[0].kind==ACT_REST&&e.dogs[0].rest_us==100000);
 CHECK("duplicate_cannot_double_count",!activity_sample(&e,0,4,300000,.4,0)&&fabs(e.dogs[0].distance_m-.4)<1e-9);
 CHECK("reversed_timestamp_rejected",!activity_sample(&e,0,5,200000,.5,0));
 CHECK("nan_rejected",!activity_sample(&e,0,5,400000,NAN,0));
 CHECK("infinite_rejected",!activity_sample(&e,0,5,400000,0,INFINITY));
 CHECK("missing_interval_is_unknown_not_rest",!activity_sample(&e,0,6,1300000,.4,0)&&e.dogs[0].unknown_us==1000000&&e.dogs[0].rest_us==100000);
 CHECK("teleport_not_added_to_distance",!activity_sample(&e,0,7,1400000,100,0)&&fabs(e.dogs[0].distance_m-.4)<1e-9);
 CHECK("valid_sample_after_rebase",activity_sample(&e,0,8,1500000,100.1,0)&&e.dogs[0].kind==ACT_WALK);
 CHECK("invalid_collar_rejected",!activity_sample(&e,64,1,0,0,0));
 CHECK("64th_collar_independent",activity_sample(&e,63,1,0,0,0)&&activity_sample(&e,63,2,100000,0,0)&&e.dogs[63].rest_us==100000&&e.dogs[63].distance_m==0);
 activity_reset(&e);CHECK("new_session_resets_all_counters",!e.dogs[0].seeded&&e.dogs[0].distance_m==0&&e.dogs[63].rest_us==0);
 for(unsigned f=0;f<=ACTIVITY_FRAMES;f++)for(unsigned i=0;i<4;i++){double x,y;activity_demo_position(i,f*ACTIVITY_FRAME_US,&x,&y);activity_sample(&e,i,f+1,f*ACTIVITY_FRAME_US,x,y);}
 uint64_t rest[]={12,12,4,12},walk[]={6,12,4,6},run[]={6,0,16,6};double distances[]={24,12,52,24};
 for(unsigned i=0;i<4;i++){ActivityDog *d=&e.dogs[i];char n[80];
 snprintf(n,sizeof(n),"collar_%u_exact_time_partition",i+1);CHECK(n,d->rest_us==rest[i]*1000000&&d->walk_us==walk[i]*1000000&&d->run_us==run[i]*1000000&&d->unknown_us==0);
 snprintf(n,sizeof(n),"collar_%u_measured_path_distance",i+1);CHECK(n,fabs(d->distance_m-distances[i])<.02);
 }
 CHECK("same_outing_different_activity",e.dogs[2].run_us>e.dogs[1].run_us&&e.dogs[2].rest_us<e.dogs[1].rest_us);
 CHECK("distance_travelled_not_owner_distance",e.dogs[2].distance_m>50&&fabs(hypot(e.dogs[2].x,e.dogs[2].y)-8)<1e-8);
 activity_free(&e);CHECK("registry_released",e.dogs==NULL&&e.count==0);
 printf("{\"kind\":\"activity_test_summary\",\"passed\":%d,\"failed\":%d}\n",passed,failed);return failed?1:0;
}
