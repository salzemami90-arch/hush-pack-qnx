#include "outing.h"
#include <stdio.h>
#include <math.h>
static int passed,failed;
#define CHECK(n,c) do{int ok=(c);printf("{\"kind\":\"test\",\"suite\":\"outing\",\"name\":\"%s\",\"passed\":%s}\n",n,ok?"true":"false");if(ok)passed++;else failed++;}while(0)
int main(void){Outing o={0};
 CHECK("no_mode_change_before_start",!outing_mode(&o,1));
 CHECK("no_end_before_start",!outing_end(&o));
 CHECK("invalid_initial_mode_rejected",!outing_start(&o,1,2));
 CHECK("start_on_leash",outing_start(&o,1,1)&&o.active&&o.mode_count==1);
 CHECK("duplicate_start_rejected",!outing_start(&o,2,0)&&o.id==1);
 CHECK("invalid_mode_rejected",!outing_mode(&o,-1));
 CHECK("duplicate_mode_is_idempotent",outing_mode(&o,1)&&o.mode_count==1);
 for(unsigned i=1;i<=20;i++)outing_step(&o,i*100000ULL);
 CHECK("owner_moves_without_teleport",fabs(o.oy-2)<1e-9&&fabs(o.y[0]-2.7)<1e-9);
 double x=o.x[0],y=o.y[0];
 CHECK("switch_preserves_positions",outing_mode(&o,0)&&o.x[0]==x&&o.y[0]==y&&o.modes[1].from_us==2000000);
 CHECK("switch_preserves_session_and_time",o.id==1&&o.elapsed_us==2000000&&o.mode_count==2);
 outing_step(&o,2100000);
 CHECK("movement_bounded_after_switch",hypot(o.x[0]-x,o.y[0]-y)<=.30000001);
 CHECK("backwards_step_rejected",!outing_step(&o,2000000)&&o.elapsed_us==2100000);
 CHECK("large_step_rejected",!outing_step(&o,3000000)&&o.elapsed_us==2100000);
 for(unsigned i=22;i<=100;i++)outing_step(&o,i*100000ULL);
 CHECK("owner_stays_during_free_play",fabs(o.oy-2)<1e-9);
 x=o.x[2];y=o.y[2];
 CHECK("switch_back_preserves_positions",outing_mode(&o,1)&&o.x[2]==x&&o.y[2]==y);
 CHECK("gathering_is_explicit",outing_gathering(&o));
 outing_step(&o,10100000);
 CHECK("no_jump_when_rejoining",hypot(o.x[2]-x,o.y[2]-y)<=.30000001);
 while(o.mode_count<OUTING_MODES)outing_mode(&o,!o.leash);
 CHECK("mode_capacity_preserves_state",!outing_mode(&o,!o.leash)&&o.mode_count==OUTING_MODES);
 CHECK("end_freezes_session",outing_end(&o)&&o.done&&!o.active);
 CHECK("ended_cannot_move_or_switch",!outing_step(&o,10200000)&&!outing_mode(&o,0));
 CHECK("end_is_not_duplicated",!outing_end(&o));
 CHECK("next_session_resets_history",outing_start(&o,2,0)&&o.elapsed_us==0&&o.mode_count==1&&!o.done);
 for(unsigned i=1;i<=1200;i++)outing_step(&o,i*100000ULL);
 CHECK("exact_demo_limit",o.elapsed_us==OUTING_MAX_US);
 CHECK("beyond_limit_rejected",!outing_step(&o,OUTING_MAX_US+1));
 printf("{\"kind\":\"outing_test_summary\",\"passed\":%d,\"failed\":%d}\n",passed,failed);return failed?1:0;
}
