#include "home.h"
#include <stdio.h>
#include <math.h>
#include <string.h>
static int passed,failed;
#define CHECK(n,c) do{int ok=(c);printf("{\"kind\":\"test\",\"suite\":\"home\",\"name\":\"%s\",\"passed\":%s}\n",n,ok?"true":"false");if(ok)passed++;else failed++;}while(0)

int main(void){Home h;HomeSummary s;CHECK("home_init",home_init(&h,0,0));CHECK("start",home_start(&h,1,1000000));CHECK("duplicate_start_rejected",!home_start(&h,2,1000000));
 home_advance(&h,10000000,11000000);home_summary(&h,0,h.elapsed_us,&s);CHECK("quiet_is_not_sleep",fabs(s.dogs[0].quiet_s-10)<.001&&s.dogs[0].walk_s==0);CHECK("observed_time_covered",fabs(s.dogs[0].observed_s-10)<.001);CHECK("boundary_pulse_not_double_counted",s.dogs[0].pulse_missing==1);
 home_advance(&h,12000000,13000000);CHECK("stale_pulse_not_live",!strcmp(pulse_status(&h.pulses[0],h.elapsed_us),"stale"));home_advance(&h,14000000,15000000);CHECK("pulse_recovers",!strcmp(pulse_status(&h.pulses[0],h.elapsed_us),"valid"));
 home_advance(&h,30000000,31000000);home_summary(&h,0,h.elapsed_us,&s);CHECK("group_activity_recorded",s.group_s>14);CHECK("ordered_bark_history",h.event_count==8&&h.events[0].collar==0&&h.events[1].collar==2&&h.events[1].onset_us-h.events[0].onset_us==40000);CHECK("four_independent_bark_counts",s.dogs[0].barks==1&&s.dogs[1].barks==1&&s.dogs[2].barks==1&&s.dogs[3].barks==1);CHECK("poor_signal_excluded",s.dogs[3].pulse_rejected==3);CHECK("distinct_activity_profiles",s.dogs[0].walk_s>14&&s.dogs[1].run_s>14);
 home_summary(&h,10000000,20000000,&s);CHECK("selected_window_only",fabs(s.dogs[0].observed_s-10)<.001&&s.from_us==10000000&&s.to_us==20000000);CHECK("selected_window_excludes_later_barks",s.dogs[0].barks==0);home_summary(&h,11000000,29000000,&s);CHECK("explicit_ten_second_resolution",s.from_us==10000000&&s.to_us==20000000);
 home_advance(&h,28800000000ULL,28801000000ULL);home_summary(&h,0,h.elapsed_us,&s);CHECK("accelerated_eight_hour_coverage",fabs(s.dogs[0].observed_s-28800)<.01);CHECK("accelerated_eight_hour_barks",s.dogs[0].barks==480);CHECK("long_run_still_active",h.active);
 uint64_t before=h.elapsed_us;home_advance(&h,before-1000000,before);CHECK("backwards_time_ignored",h.elapsed_us==before);home_stop(&h);home_advance(&h,before+1000000,before+1000000);CHECK("stop_freezes_metrics",h.elapsed_us==before);CHECK("new_session_resets",home_start(&h,2,0)&&h.elapsed_us==0);home_summary(&h,0,0,&s);CHECK("empty_window_has_no_data",s.dogs[0].observed_s==0);home_free(&h);CHECK("allocated_buffers_released",!h.bins);
 printf("{\"kind\":\"home_test_summary\",\"passed\":%d,\"failed\":%d,\"accelerated_simulated_hours\":8}\n",passed,failed);return failed?1:0;
}
