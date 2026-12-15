#include "lost.h"
#include <string.h>
#include <math.h>
#include <inttypes.h>
const char *lost_dog(unsigned d){static const char *n[]={"Goush","Bella","Estella","Brave","Blessy"};return d<5?n[d]:"Unknown";}
const char *lost_dog_id(unsigned d){static const char *n[]={"goush-virtual","collar-01","collar-02","collar-03","collar-04"};return d<5?n[d]:"unknown";}
const char *lost_scenario(unsigned s){static const char *n[]={"clear_sky","blocked_sky","delayed_report"};return s<3?n[s]:"unknown";}
static void event(Lost *l,const char *type,const LostFix *f){
 if(l->event_count==LOST_HISTORY){l->overflow=1;l->active=0;l->done=1;l->end_reason="event_capacity";return;}
 LostEvent *e=&l->events[l->event_count++];*e=(LostEvent){l->elapsed_us,type,f?f->packet:0,f?f->sampled_us:0};if(l->sink)l->sink(l,e,l->context);
}
int lost_receive(Lost *l,unsigned session,const LostFix *f){
 if(!l->active)return 0;
 const char *reject=0;
 if(session!=l->id)reject="wrong_session_rejected";
 else if(!f||!f->packet||!isfinite(f->x)||!isfinite(f->y)||!isfinite(f->accuracy_m)||f->accuracy_m<=0||f->accuracy_m>1000||fabs(f->x)>1000000||fabs(f->y)>1000000||(f->source!=1&&f->source!=2))reject="invalid_fix_rejected";
 else if(f->sampled_us>l->elapsed_us)reject="future_fix_rejected";
 else if(l->has_fix&&f->packet==l->fix.packet)reject="duplicate_fix_rejected";
 else if(l->has_fix&&f->sampled_us<=l->fix.sampled_us)reject="older_fix_rejected";
 if(reject){l->rejected++;event(l,reject,f);return 0;}
 l->fix=*f;l->has_fix=1;l->received_us=l->elapsed_us;l->accepted++;event(l,"location_received",f);return 1;
}
int lost_start(Lost *l,unsigned id,unsigned dog,unsigned scenario,LostSink sink,void *context){
 if(l->active||!id||dog>=5||scenario>=3)return 0;
 memset(l,0,sizeof(*l));l->id=id;l->dog=dog;l->scenario=scenario;l->active=1;l->cell_available=1;l->end_reason="";l->sink=sink;l->context=context;
 event(l,"search_demo_started",0);LostFix f={1,0,12,10,4,1};lost_receive(l,id,&f);return 1;
}
int lost_end(Lost *l,const char *reason){if(!l->active)return 0;event(l,"observation_ended",0);l->active=0;l->done=1;l->end_reason=reason;return 1;}
const char *lost_quality(const Lost *l){if(!l->has_fix)return "unknown";if(!l->active)return "historical";return l->elapsed_us-l->fix.sampled_us<=LOST_FRESH_US?"recent_report":"last_known";}
void lost_advance(Lost *l,uint64_t elapsed){
 if(!l->active||elapsed<l->elapsed_us)return;
 l->elapsed_us=elapsed>LOST_MAX_US?LOST_MAX_US:elapsed;
 /* Scheduled synthetic measurements; delivery times are actual processing times
    in this simulation's monotonic timeline, so stalls remain visible as delay. */
 while(l->active&&l->step<9){
  static const uint64_t at[]={2000000,4000000,6000000,12000000,16000000,18000000,20000000,22000000,28000000};
  if(l->elapsed_us<at[l->step])break;
  switch(l->step++){
   case 0:{LostFix f={2,2000000,24,14,5,1};lost_receive(l,l->id,&f);break;}
   case 1:l->cell_available=0;event(l,"cellular_link_lost",0);break;
   case 2:l->satellite=1;event(l,"satellite_send_requested",0);break;
   case 3:
    if(l->scenario==1){l->satellite=3;event(l,"satellite_timeout",0);}
    else if(l->scenario==0){LostFix f={3,6000000,44,24,8,2};l->satellite=2;lost_receive(l,l->id,&f);event(l,"satellite_delivery_confirmed",&f);}
    else event(l,"satellite_still_waiting",0);
    break;
   case 4:
    if(l->scenario==2){LostFix f={3,6000000,44,24,8,2};l->satellite=2;lost_receive(l,l->id,&f);event(l,"satellite_delivery_confirmed",&f);}
    else if(l->scenario==0){l->satellite=1;event(l,"satellite_send_requested",0);}
    break;
   case 5:
    if(l->scenario==0){LostFix f={4,16000000,66,30,8,2};l->satellite=2;lost_receive(l,l->id,&f);event(l,"satellite_delivery_confirmed",&f);}break;
   case 6:if(l->scenario!=1){LostFix f={5,5000000,38,18,8,2};lost_receive(l,l->id,&f);}break;
   case 7:if(l->scenario!=1){l->cell_available=1;event(l,"cellular_link_restored",0);LostFix f={6,22000000,32,18,5,1};lost_receive(l,l->id,&f);}break;
   case 8:lost_end(l,"demo_completed");break;
  }
 }
}
void lost_json(FILE *o,const Lost *l,int history){
 static const char *sat[]={"idle","awaiting_delivery","delivered","failed"};
 fprintf(o,"{\"id\":%u,\"dog_id\":\"%s\",\"dog_name\":\"%s\",\"scenario\":\"%s\",\"simulation\":true,\"active\":%s,\"done\":%s,\"elapsed_s\":%.3f,\"duration_s\":28,\"freshness_threshold_s\":5,\"cellular\":\"%s\",\"satellite\":\"%s\",\"quality\":\"%s\",\"accepted\":%u,\"rejected\":%u,\"events_complete\":%s,\"end_reason\":\"%s\",\"recovered_dog\":false,\"fix\":",l->id,lost_dog_id(l->dog),lost_dog(l->dog),lost_scenario(l->scenario),l->active?"true":"false",l->done?"true":"false",l->elapsed_us/1e6,l->cell_available?"available":"unavailable",sat[l->satellite],lost_quality(l),l->accepted,l->rejected,l->overflow?"false":"true",l->end_reason?l->end_reason:"");
 if(!l->has_fix)fprintf(o,"null");else fprintf(o,"{\"packet\":%u,\"x\":%.2f,\"y\":%.2f,\"accuracy_m\":%.1f,\"sampled_s\":%.3f,\"received_s\":%.3f,\"age_s\":%.3f,\"delivery_delay_s\":%.3f,\"source\":\"%s\"}",l->fix.packet,l->fix.x,l->fix.y,l->fix.accuracy_m,l->fix.sampled_us/1e6,l->received_us/1e6,(l->elapsed_us-l->fix.sampled_us)/1e6,(l->received_us-l->fix.sampled_us)/1e6,l->fix.source==1?"cellular":"satellite");
 if(history){fprintf(o,",\"events\":[");for(unsigned i=0;i<l->event_count;i++){const LostEvent *e=&l->events[i];fprintf(o,"%s{\"type\":\"%s\",\"at_s\":%.3f,\"packet\":%u,\"sampled_s\":%.3f}",i?",":"",e->type,e->at_us/1e6,e->packet,e->sampled_us/1e6);}fprintf(o,"]");}fprintf(o,"}");
}
