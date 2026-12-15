#include "lost.h"
#include <stdio.h>
#include <math.h>
#include <string.h>
static int passed,failed;
#define CHECK(n,c) do{int ok=(c);printf("{\"kind\":\"test\",\"suite\":\"lost\",\"name\":\"%s\",\"passed\":%s}\n",n,ok?"true":"false");if(ok)passed++;else failed++;}while(0)
int main(void){Lost l={0};
 CHECK("no_data_is_unknown",!strcmp(lost_quality(&l),"unknown"));
 CHECK("invalid_dog",!lost_start(&l,1,5,0,0,0));CHECK("invalid_scenario",!lost_start(&l,1,0,3,0,0));CHECK("zero_session",!lost_start(&l,0,0,0,0,0));
 CHECK("start_goush",lost_start(&l,1,0,0,0,0)&&l.has_fix&&l.active&&!strcmp(lost_dog(l.dog),"Goush"));
 CHECK("duplicate_start",!lost_start(&l,2,1,0,0,0)&&l.id==1);
 lost_advance(&l,2000000);CHECK("cellular_update",l.fix.packet==2&&l.fix.source==1);
 LostFix f=l.fix;CHECK("duplicate_packet",!lost_receive(&l,1,&f));
 f.packet=10;f.sampled_us=1000000;CHECK("old_fix",!lost_receive(&l,1,&f)&&l.fix.packet==2);
 f.sampled_us=3000000;CHECK("future_fix",!lost_receive(&l,1,&f));f.sampled_us=2000000;
 CHECK("wrong_session",!lost_receive(&l,9,&f));f.x=NAN;CHECK("invalid_coordinate",!lost_receive(&l,1,&f));f.x=1;f.accuracy_m=0;CHECK("no_valid_accuracy",!lost_receive(&l,1,&f));f.accuracy_m=4;f.source=3;CHECK("unknown_source",!lost_receive(&l,1,&f));
 lost_advance(&l,4000000);CHECK("cellular_loss_preserves_position",!l.cell_available&&l.fix.x==24&&l.fix.sampled_us==2000000);
 lost_advance(&l,6000000);CHECK("request_is_not_delivery",l.satellite==1&&l.fix.source==1);
 lost_advance(&l,7000000);CHECK("freshness_boundary",!strcmp(lost_quality(&l),"recent_report"));lost_advance(&l,7000001);CHECK("age_uses_measurement_time",!strcmp(lost_quality(&l),"last_known"));
 lost_advance(&l,12000000);CHECK("satellite_delivery",l.satellite==2&&l.fix.source==2&&l.received_us==12000000);CHECK("delivered_old_location_still_old",l.fix.sampled_us==6000000&&!strcmp(lost_quality(&l),"last_known"));
 lost_advance(&l,18000000);CHECK("newer_satellite_fix",l.fix.packet==4&&!strcmp(lost_quality(&l),"recent_report"));
 unsigned rejected=l.rejected;lost_advance(&l,20000000);CHECK("late_packet_cannot_move_marker_back",l.rejected==rejected+1&&l.fix.x==66&&l.fix.packet==4);
 lost_advance(&l,22000000);CHECK("cellular_recovery",l.cell_available&&l.fix.source==1&&l.fix.packet==6);
 lost_advance(&l,21000000);CHECK("backwards_clock_ignored",l.elapsed_us==22000000);
 lost_advance(&l,28000000);CHECK("ends_without_claiming_found",l.done&&!l.active&&!strcmp(l.end_reason,"demo_completed"));CHECK("finished_data_historical",!strcmp(lost_quality(&l),"historical"));
 lost_advance(&l,40000000);CHECK("stop_freezes",l.elapsed_us==28000000);CHECK("no_delivery_after_stop",!lost_receive(&l,1,&f));CHECK("second_stop_rejected",!lost_end(&l,"operator_ended"));
 CHECK("blocked_case_starts",lost_start(&l,2,1,1,0,0));lost_advance(&l,12000000);CHECK("timeout_not_success",l.satellite==3&&l.fix.packet==2&&l.accepted==2);lost_advance(&l,28000000);CHECK("blocked_case_keeps_last_known",!l.cell_available&&l.fix.x==24&&l.received_us==12000000); /* catch-up receives scheduled cellular fix at processing time */
 CHECK("delayed_case_starts",lost_start(&l,3,2,2,0,0));lost_advance(&l,12000000);CHECK("waiting_keeps_old_fix",l.satellite==1&&l.fix.packet==2);lost_advance(&l,16000000);CHECK("delayed_delivery_preserves_sample_time",l.fix.sampled_us==6000000&&l.received_us==16000000&&!strcmp(lost_quality(&l),"last_known"));
 CHECK("operator_stop",lost_end(&l,"operator_ended")&&!strcmp(l.end_reason,"operator_ended"));
 lost_start(&l,4,4,0,0,0);l.event_count=LOST_HISTORY;LostFix bad={0,0,0,0,0,0};lost_receive(&l,4,&bad);CHECK("history_overflow_explicit",l.overflow&&!l.active&&!strcmp(l.end_reason,"event_capacity"));
 printf("{\"kind\":\"lost_test_summary\",\"passed\":%d,\"failed\":%d}\n",passed,failed);return failed?1:0;
}
