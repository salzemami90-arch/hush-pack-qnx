#include <stdio.h>
#include <math.h>
#include "bark.h"
#ifndef __QNXNTO__
#error Bark tests must run inside QNX.
#endif
static BarkEvent events[256];static unsigned count;
static void sink(const BarkEvent *e,void *unused){(void)unused;events[count++]=*e;}
int main(void){
 unsigned passed=0,failed=0;BarkEngine e;
#define CHECK(label,expr) do{int ok=(expr);printf("{\"kind\":\"bark_test\",\"name\":\"%s\",\"pass\":%s}\n",label,ok?"true":"false");if(ok)++passed;else++failed;}while(0)
 CHECK("dynamic_64_collars",bark_init(&e,64,sink,NULL));
 if(!e.states)return 1;
 CHECK("invalid_identity_rejected",bark_sample(&e,64,1,0,0,.9)==-1);
 CHECK("invalid_score_rejected",bark_sample(&e,0,1,0,0,NAN)==-1);
 CHECK("future_sample_rejected",bark_sample(&e,0,1,2,1,.9)==-1);
 bark_sample(&e,0,1,0,100,.9);
 CHECK("one_frame_is_not_bark",count==0&&!e.states[0].active);
 bark_sample(&e,0,2,20000,21000,.9);
 CHECK("second_frame_confirms_onset",count==1&&events[0].started&&events[0].onset_us==0&&events[0].detected_us==21000);
 CHECK("duplicate_sequence_rejected",bark_sample(&e,0,2,40000,40000,.9)==-1);
 CHECK("out_of_order_timestamp_rejected",bark_sample(&e,0,3,10000,40000,.9)==-1);
 bark_sample(&e,0,3,40000,40000,.9);
 CHECK("continuous_frames_do_not_duplicate",count==1);
 bark_sample(&e,0,4,60000,60000,0);bark_sample(&e,0,5,80000,80000,.9);
 CHECK("short_pause_same_episode",count==1&&e.states[0].active&&e.states[0].episode_id==events[0].episode_id);
 bark_sample(&e,0,6,100000,100000,0);bark_sample(&e,0,7,399999,399999,0);
 CHECK("silence_below_300ms_still_active",count==1&&e.states[0].active);
 bark_sample(&e,0,8,400000,401000,0);
 CHECK("silence_confirms_end_once",count==2&&!events[1].started&&!e.states[0].active&&events[1].end_us==100000);
 CHECK("duration_excludes_confirmation_wait",events[1].end_us-events[1].onset_us==100000);
 CHECK("voiced_duration_excludes_pause",events[1].voiced_us==80000);
 bark_sample(&e,0,9,420000,420000,0);
 CHECK("no_duplicate_stop",count==2);
 bark_sample(&e,0,10,440000,440000,.9);bark_sample(&e,0,11,460000,461000,.9);
 CHECK("later_bark_new_episode",count==3&&events[2].episode_id!=events[0].episode_id&&events[2].onset_us==440000);
 bark_sample(&e,63,1,440000,460000,.9);bark_sample(&e,63,2,460000,470000,.9);
 CHECK("64th_collar_independent",count==4&&events[3].collar==63&&e.states[0].active);
 CHECK("equal_onsets_not_distinct_physical_order",events[2].onset_us==events[3].onset_us&&events[2].episode_id!=events[3].episode_id);
 bark_reset(&e);count=0;
 bark_sample(&e,0,1,0,0,.9);bark_sample(&e,0,2,20000,20000,0);bark_sample(&e,0,3,40000,40000,.9);
 CHECK("single_spikes_filtered",count==0);
 bark_sample(&e,0,4,100000,100000,.9);
 CHECK("missing_frames_reset_pending_onset",count==0);
 CHECK("other_collars_reset",!e.states[63].active);
 bark_free(&e);
 CHECK("allocated_registry_released",e.states==NULL&&e.count==0);
 printf("{\"kind\":\"bark_test_summary\",\"passed\":%u,\"failed\":%u}\n",passed,failed);return failed?1:0;
}
