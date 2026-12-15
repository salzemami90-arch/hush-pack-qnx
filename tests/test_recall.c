#include "recall.h"
#include <stdio.h>
#include <math.h>
#include <string.h>
static int passed,failed;
#define CHECK(n,c) do{int ok=(c);printf("{\"kind\":\"test\",\"suite\":\"recall\",\"name\":\"%s\",\"passed\":%s}\n",n,ok?"true":"false");if(ok)passed++;else failed++;}while(0)

int main(void){Recall r={0};
 CHECK("reject_near_dog",!recall_begin(&r,0,0,1,1));CHECK("reject_invalid_dog",!recall_begin(&r,4,0,5,1));CHECK("reject_nan",!recall_begin(&r,0,0,NAN,1));
 CHECK("start_cue",recall_begin(&r,0,1000000,5,1));RecallAttempt *a=recall_active(&r,0);CHECK("duplicate_cue_rejected",!recall_begin(&r,0,1000000,5,1));
 CHECK("duplicate_time_ignored",!recall_observe(a,1000000,4));
 recall_observe(a,1100000,4.6);CHECK("response_requires_confirmation",a->state==1);recall_observe(a,1200000,4.2);recall_observe(a,1300000,3.8);CHECK("response_start_retains_first_movement",a->state==2&&a->response_us==1100000);
 recall_observe(a,1400000,1.4);recall_observe(a,1500000,1.3);CHECK("arrival_requires_confirmation",a->state==2);recall_observe(a,1600000,1.2);recall_observe(a,1700000,1.1);CHECK("arrival_retains_entry_time",a->state==3&&a->arrival_us==1400000);
 CHECK("finished_attempt_not_active",!recall_active(&r,0));CHECK("another_attempt_allowed",recall_begin(&r,0,2000000,6,0));a=recall_active(&r,0);for(unsigned i=1;i<=100;i++)recall_observe(a,2000000+i*100000,6);CHECK("no_response_timeout",a->state==4&&!a->response_us);
 CHECK("second_dog_independent",recall_begin(&r,1,0,10,1));a=recall_active(&r,1);recall_observe(a,100000,9.6);recall_observe(a,200000,9.2);recall_observe(a,300000,8.8);for(unsigned i=4;i<=100;i++)recall_observe(a,i*100000,8.8);CHECK("movement_without_arrival_is_not_success",a->state==5&&a->arrival_us==0);
 CHECK("third_dog_attempt",recall_begin(&r,2,0,5,1));a=recall_active(&r,2);CHECK("sample_gap_is_unreliable",recall_observe(a,600000,1)&&a->state==7&&a->arrival_us==0);
 CHECK("fourth_dog_attempt",recall_begin(&r,3,0,5,1));recall_cancel(&r);CHECK("cancel_is_not_success",r.attempts[r.count-1].state==6);
 while(r.count<RECALL_MAX){recall_begin(&r,0,0,5,1);recall_cancel(&r);}CHECK("bounded_history_preserved",!recall_begin(&r,0,0,5,1)&&r.count==RECALL_MAX);
 printf("{\"kind\":\"recall_test_summary\",\"passed\":%d,\"failed\":%d}\n",passed,failed);return failed?1:0;
}
