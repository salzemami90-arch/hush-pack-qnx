#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include <sys/select.h>
#include <sys/utsname.h>
#include <termios.h>
#include <time.h>
#include "monitor.h"
#include "bark.h"
#include "activity.h"
#include "activity_demo.h"
#include "pulse.h"
#include "outing.h"
#include "home.h"
#include "recall.h"
#include "lost.h"
#include <inttypes.h>
#ifndef __QNXNTO__
#error Monitoring runtime must be built for QNX.
#endif
static Collar dogs[DOG_COUNT];
static BarkEngine bark;
static unsigned bark_run=0;
static uint64_t bark_started_us=0,bark_frame=0;
static unsigned fixture=0, compare_run=0;
static uint64_t first_onset[DOG_COUNT],candidate_arrival[DOG_COUNT];
static int first_report=-1;
#define BELLA_LAG_MS 2500U
static unsigned transport_ms(size_t i){
    return fixture>=4 && i==0 && compare_run==bark_run ? BELLA_LAG_MS : 0;
}
/* One shared simulated clock. A lead of one sample or less
   is deliberately unresolved. Never break a tie by collar index. */
static void print_order(void){
    int a=-1,b=-1;
    if (compare_run && compare_run==bark_run){
        for(int i=0;i<DOG_COUNT;i++){
            if(!first_onset[i])continue;
            if(a<0 || first_onset[i]<first_onset[a]){b=a;a=i;}
            else if(b<0 || first_onset[i]<first_onset[b])b=i;
        }
    }
    uint64_t gap=b<0?0:first_onset[b]-first_onset[a];
    int resolved=b>=0 && gap>BARK_SAMPLE_US;
    printf("\"comparison\":%s,\"fixture\":%u,\"elapsed_ms\":%" PRIu64 ",",
           compare_run && compare_run==bark_run?"true":"false",fixture,
           (uint64_t)(bark_frame?((bark_frame-1)*BARK_SAMPLE_US/1000):0));
    int seen=compare_run && compare_run==bark_run && first_report>=0;
    printf("\"first_report_id\":\"%s\",\"corrected\":%s,\"delay_ms\":%u,",
        seen?dogs[first_report].id:"",seen && resolved && a!=first_report?"true":"false",
        transport_ms(0));
    printf("\"order\":\"%s\",\"gap_us\":%" PRIu64 ",\"first_id\":\"%s\",",
           b<0?"pending":resolved?"ordered":"unresolved",gap,resolved?dogs[a].id:"");
}
static int bark_running=0,bark_done=0,bark_unified=0;
static unsigned run=0,seq=0,event_seq=0;
static unsigned alert_ids[128];static uint64_t alert_detected[128];
static int running=0,done=0;
static double started=0;
static const char *phase="ready";
static double now_s(void) {struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static uint64_t now_us(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000000ULL+t.tv_nsec/1000;}
static ActivityEngine activity;
static unsigned activity_run;
static Outing outing;static int unified;
static Home home;static unsigned home_run;static int home_selected;static uint64_t home_window=60000000ULL,home_from,home_to,home_written;static int home_custom;
static Recall training;
static Lost lost;static unsigned lost_run;static uint64_t lost_started;static int lost_reported;
static void lost_tick(void);
static void home_json(void);
static void home_report(const char *kind);
static void home_tick(void);
static void recall_json(void);
static void recall_event(const RecallAttempt *a);

static Collar outing_range[DOG_COUNT];
static char outing_events[256][1200];static unsigned outing_event_count;static int outing_overflow;
static const char *outing_end_reason="";
static void outing_json(int history);
static void outing_finish(const char *reason);
static void capture(const char *line){if(unified&&outing.active){if(outing_event_count<256){snprintf(outing_events[outing_event_count],1200,"%s",line);outing_events[outing_event_count][strcspn(outing_events[outing_event_count],"\r\n")]=0;outing_event_count++;}else outing_overflow=1;}}
static void outing_event(const char *type,const Collar *d){
 char line[1200];snprintf(line,sizeof(line),"{\"kind\":\"event\",\"module\":\"outing\",\"event_id\":%u,\"outing_id\":%u,\"run_id\":%u,\"type\":\"%s\",\"elapsed_s\":%.6f,\"mode\":\"%s\",\"dog_id\":\"%s\",\"dog_name\":\"%s\",\"distance\":%.4f,\"peak\":%.4f}",++event_seq,outing.id,outing.id,type,outing.elapsed_us/1e6,outing.leash?"on_leash":"free_play",d?d->id:"",d?d->name:"",d?d->distance:0,d?d->peak:0);capture(line);puts(line);
}

static Pulse pulses[DOG_COUNT];
static int activity_leash;
static double owner_x,owner_y;
static int activity_running,activity_done;
static uint64_t activity_started,activity_frame;
static void activity_json(void){
 uint64_t elapsed=unified?outing.elapsed_us:activity_frame?(activity_frame-1)*ACTIVITY_FRAME_US:0;
 printf("{\"run_id\":%u,\"running\":%s,\"done\":%s,\"elapsed_s\":%.6f,\"duration_s\":%u,\"unified\":%s,\"sample_period_ms\":100,\"rest_max_mps\":0.2,\"run_min_mps\":2.0,\"mode\":\"%s\",\"owner\":{\"x\":%.4f,\"y\":%.4f},\"dogs\":[",activity_run,activity_running?"true":"false",activity_done?"true":"false",elapsed/1e6,unified?120:24,unified?"true":"false",activity_leash?"on_leash":"free_play",owner_x,owner_y);
 for(size_t i=0;i<activity.count;i++){ActivityDog *d=&activity.dogs[i];Pulse *h=&pulses[i];const char *quality=pulse_status(h,elapsed);
  printf("%s{\"id\":\"%s\",\"name\":\"%s\",\"x\":%.4f,\"y\":%.4f,\"owner_distance_m\":%.4f,\"distance_m\":%.6f,\"speed_mps\":%.6f,\"peak_mps\":%.6f,\"status\":\"%s\",\"rest_s\":%.3f,\"walk_s\":%.3f,\"run_s\":%.3f,\"active_s\":%.3f,\"unknown_s\":%.3f,\"rejected_samples\":%" PRIu64 ",\"pulse\":{\"simulation\":true,\"quality\":\"%s\",\"bpm\":",i?",":"",dogs[i].id,dogs[i].name,d->x,d->y,hypot(d->x-owner_x,d->y-owner_y),d->distance_m,d->speed_mps,d->peak_mps,activity_name(d->kind),d->rest_us/1e6,d->walk_us/1e6,d->run_us/1e6,(d->walk_us+d->run_us)/1e6,d->unknown_us/1e6,d->rejected,quality);
  if(!strcmp(quality,"valid"))printf("%.0f",h->bpm);else printf("null");
  printf(",\"sample_age_s\":");if(h->seen)printf("%.1f",(elapsed-h->last_us)/1e6);else printf("null");
  printf(",\"average_bpm\":");if(h->count)printf("%.2f",h->sum/h->count);else printf("null");
  printf(",\"peak_bpm\":");if(h->count)printf("%.0f",h->peak);else printf("null");
  printf(",\"valid_samples\":%" PRIu64 ",\"rejected_samples\":%" PRIu64 "}}",h->count,h->rejected);
 }
 printf("]}");
}
static void activity_sample_at(uint64_t sample,uint64_t sequence){
 double prevx[DOG_COUNT],prevy[DOG_COUNT];double dt=(sample-outing.elapsed_us)/1e6;
 memcpy(prevx,outing.x,sizeof(prevx));memcpy(prevy,outing.y,sizeof(prevy));
 if(unified){outing_step(&outing,sample);owner_x=outing.ox;owner_y=outing.oy;activity_leash=outing.leash;}
 for(size_t i=0;i<activity.count;i++){
  double x,y;
  if(unified){
    RecallAttempt *a=recall_active(&training,(unsigned)i);
    if(a){double delay[]={.8,1.2,.5,1.6};outing.x[i]=prevx[i];outing.y[i]=prevy[i];
     if(a->respond&&(sample-a->called_us)/1e6>=delay[i]){double vx=owner_x-prevx[i],vy=owner_y-prevy[i],distance=hypot(vx,vy),step=fmin(distance,3*dt);if(distance>0){outing.x[i]+=vx*step/distance;outing.y[i]+=vy*step/distance;}}
    }
    x=outing.x[i];y=outing.y[i];
   }
  else if(activity_leash)activity_leash_position((unsigned)i,sample,&x,&y,&owner_x,&owner_y);
  else activity_demo_position((unsigned)i,sample,&x,&y);
  activity_sample(&activity,i,sequence,activity_started+sample,x,y);
  if(unified){RecallAttempt *a=recall_active(&training,(unsigned)i);if(a&&recall_observe(a,sample,hypot(x-owner_x,y-owner_y)))recall_event(a);}
  if(unified){Transition change=collar_read(&outing_range[i],x,y,owner_x,owner_y);if(change==LEFT_RANGE)outing_event("dog_left_range",&outing_range[i]);if(change==RETURNED)outing_event("dog_returned",&outing_range[i]);}
  if(sample%1000000ULL==0){unsigned second=(unsigned)(sample/1000000ULL);
   if(!(i==0&&second>=9&&second<14)){double bpm=90+7*i+(activity.dogs[i].kind==ACT_RUN?55:activity.dogs[i].kind==ACT_WALK?25:0)+(second%3);pulse_sample(&pulses[i],sample,bpm,!(i==3&&second>=16&&second<19));}
  }
 }
}
static void activity_tick(void){
 if(!activity_running)return;
 uint64_t elapsed=now_us()-activity_started,limit=unified?OUTING_MAX_US/ACTIVITY_FRAME_US:ACTIVITY_FRAMES;
 while(activity_frame<=limit&&activity_frame*ACTIVITY_FRAME_US<=elapsed){activity_sample_at(activity_frame*ACTIVITY_FRAME_US,activity_frame+1);activity_frame++;}
 if(!unified&&activity_frame>ACTIVITY_FRAMES){activity_running=0;activity_done=1;
  printf("{\"kind\":\"activity_report\",\"schema_version\":2,\"source\":\"QNX 8.0\",\"simulation\":true,\"qnx_completed_us\":%" PRIu64 ",\"activity\":",now_us());activity_json();puts("}");
 }
}
static void outing_json(int history){
 printf("{\"id\":%u,\"active\":%s,\"done\":%s,\"elapsed_s\":%.6f,\"mode\":\"%s\",\"gathering\":%s,\"event_count\":%u,\"events_complete\":%s,\"end_reason\":\"%s\",\"modes\":[",outing.id,outing.active?"true":"false",outing.done?"true":"false",outing.elapsed_us/1e6,outing.leash?"on_leash":"free_play",outing_gathering(&outing)?"true":"false",outing_event_count,outing_overflow?"false":"true",outing_end_reason);
 for(unsigned i=0;i<outing.mode_count;i++){uint64_t end=i+1<outing.mode_count?outing.modes[i+1].from_us:outing.elapsed_us;printf("%s{\"mode\":\"%s\",\"from_s\":%.6f,\"to_s\":%.6f}",i?",":"",outing.modes[i].leash?"on_leash":"free_play",outing.modes[i].from_us/1e6,end/1e6);}
 printf("],\"active_barks_at_end\":[");int sep=0;for(size_t i=0;i<bark.count;i++)if(!outing.active&&bark.states[i].active){printf("%s\"%s\"",sep++?",":"",dogs[i].id);}printf("]");
 if(history){printf(",\"events\":[");for(unsigned i=0;i<outing_event_count;i++)printf("%s%s",i?",":"",outing_events[i]);printf("]");}printf(",\"training\":");recall_json();printf("}");
}
static void outing_finish(const char *reason){
 if(!unified||!outing.active)return;
 uint64_t elapsed=now_us()-activity_started;if(elapsed>OUTING_MAX_US)elapsed=OUTING_MAX_US;
 if(elapsed>outing.elapsed_us)activity_sample_at(elapsed,activity_frame+1);
 for(unsigned i=0;i<training.count;i++)if(training.attempts[i].state==1||training.attempts[i].state==2){training.attempts[i].state=6;recall_event(&training.attempts[i]);}
 outing_end_reason=reason;outing_event("outing_ended",NULL);outing_end(&outing);
 activity_running=0;activity_done=1;bark_running=0;bark_done=1;
 printf("{\"kind\":\"activity_report\",\"schema_version\":3,\"source\":\"QNX 8.0\",\"simulation\":true,\"qnx_completed_us\":%" PRIu64 ",\"outing\":",now_us());outing_json(1);printf(",\"activity\":");activity_json();puts("}");
}

static void bark_event(const BarkEvent *e,void *unused){
 int is_home=unused==&home;
 if(e->started && !is_home && compare_run==bark_run && e->collar<DOG_COUNT &&
    !first_onset[e->collar]){
    if(first_report<0)first_report=(int)e->collar;
    first_onset[e->collar]=e->onset_us;
 }
 int comparison=!is_home && compare_run && compare_run==bark_run;
 uint64_t arrived=comparison && e->started?candidate_arrival[e->collar]:0;
 if(e->started){unsigned id=event_seq+1;alert_ids[id%128]=id;alert_detected[id%128]=e->detected_us;}
 char line[1200];snprintf(line,sizeof(line),"{\"kind\":\"event\",\"outing_id\":%u,\"home_id\":%u,\"module\":\"bark\",\"schema_version\":1,\"event_id\":%u,\"run_id\":%u,\"type\":\"%s\",\"dog_id\":\"%s\",\"dog_name\":\"%s\",\"episode_id\":%" PRIu64 ",\"onset_us\":%" PRIu64 ",\"end_us\":%" PRIu64 ",\"detected_us\":%" PRIu64 ",\"qnx_ms\":%" PRIu64 ",\"session_start_us\":%" PRIu64 ",\"duration_us\":%" PRIu64 ",\"voiced_us\":%" PRIu64 ",\"arrival_us\":%" PRIu64 ",\"transport_ms\":%u,\"onset_uncertainty_us\":20000,\"simulation\":true}\n",
 unified&&outing.active&&!is_home?outing.id:0,is_home?home.id:0,++event_seq,bark_run,e->started?"bark_started":"bark_ended",dogs[e->collar].id,dogs[e->collar].name,e->episode_id,e->onset_us,e->end_us,e->detected_us,e->detected_us/1000,is_home?home.started_us:bark_started_us,e->started?0:e->end_us-e->onset_us,e->voiced_us,arrived,comparison?transport_ms(e->collar):0);capture(line);fputs(line,stdout);
}
static void bark_tick(void){
 if(!bark_running)return;
 uint64_t elapsed=now_us()-bark_started_us;
 while(bark_frame*BARK_SAMPLE_US<=elapsed && bark_frame<=(bark_unified?OUTING_MAX_US/BARK_SAMPLE_US:350)){
   unsigned mode=bark_unified?0:fixture;
   uint64_t receiver_ms=bark_frame*20;
   for(size_t i=0;i<bark.count;i++){
     /* A constant-delay channel holds the entire Bella sample sequence.
        No onset reaches the detector, state or event stream early. */
     unsigned lag=mode>=4?transport_ms(i):0;
     if(receiver_ms<lag)continue;
     uint64_t source_ms=receiver_ms-lag;
     uint64_t ms=bark_unified?source_ms%8000:source_ms;
     int positive;
     if(mode>=4){
        unsigned brave=mode==5?1020:1040;
        positive=(i==0 && ms>=1000 && ms<1600) ||
                 (i==2 && ms>=brave && ms<brave+600);
     }else{
        unsigned bella_start=mode==2?2040:2000;
        unsigned brave_start=mode==1||mode==2?2000:mode==3?2020:2040;
        positive=(i==0&&((ms>=bella_start&&ms<3200&&!(ms>=2400&&ms<2480))||(ms>=5000&&ms<5600))) ||
                 (i==2&&ms>=brave_start&&ms<2900)||((i==1||i==3)&&ms>=3600&&ms<4200);
     }
     uint64_t at=now_us();
     if(!bark_unified && i<DOG_COUNT && positive && !bark.states[i].active &&
        !bark.states[i].positives)candidate_arrival[i]=at;
     bark_sample(&bark,i,source_ms/20+1,bark_started_us+source_ms*1000,at,positive?.95:.05);
   }
   ++bark_frame;
 }
 if(!bark_unified&&bark_frame>350){bark_running=0;bark_done=1;}
}
static void event(const char *name, const Collar *d) {
    printf("{\"kind\":\"event\",\"event_id\":%u,\"run_id\":%u,\"type\":\"%s\",\"qnx_ms\":%.0f,\"dog_id\":\"%s\",\"dog_name\":\"%s\",\"distance\":%.2f,\"peak\":%.2f}\n",++event_seq,run,name,now_s()*1000,d?d->id:"",d?d->name:"",d?d->distance:0,d?d->peak:0);
}
static void state(void);
static void write_bark(void) {
    BarkEngine *visible_bark=home_selected?&home.bark:&bark;
    printf("\"bark\":{\"run_id\":%u,\"running\":%s,\"done\":%s,\"sample_period_us\":20000,\"silence_gap_us\":300000,",bark_run,(home_selected?home.active:bark_running)?"true":"false",(home_selected?!home.active:bark_done)?"true":"false");
    print_order();
    printf("\"dogs\":[");
    for(size_t i=0;i<visible_bark->count;i++){BarkState *b=&visible_bark->states[i];printf("%s{\"id\":\"%s\",\"name\":\"%s\",\"active\":%s,\"episode_id\":%" PRIu64 ",\"onset_us\":%" PRIu64 ",\"last_sample_us\":%" PRIu64 "}",i?",":"",dogs[i].id,dogs[i].name,b->active?"true":"false",b->episode_id,b->onset_us,b->last_sample_us);}
    printf("]}");
}
/* Skip unrelated dashboard data on the shared serial line only while the
   independent bark demo is the sole active input. Keep full command replies
   and the final state so a receiver can always rejoin. */
static void publish_tick(void){
    if (bark_running && !bark_unified && !activity_running && !running &&
        !home_selected && !lost.active && bark_run==compare_run){
        printf("{\"kind\":\"bark_frame\",\"project\":\"hush\",\"seq\":%u,\"qnx_ms\":%.0f,",++seq,now_s()*1000);
        write_bark(); puts("}");
    } else state();
}
static void state(void) {
    printf("{\"kind\":\"state\",\"project\":\"hush\",\"seq\":%u,\"run_id\":%u,\"qnx_ms\":%.0f,\"phase\":\"%s\",\"running\":%s,\"done\":%s,\"radius\":%.1f,\"owner\":{\"x\":0,\"y\":0},\"dogs\":[",++seq,run,now_s()*1000,phase,running?"true":"false",done?"true":"false",PLAY_RADIUS);
    for(int i=0;i<DOG_COUNT;i++) {Collar *d=&dogs[i];printf("%s{\"id\":\"%s\",\"name\":\"%s\",\"x\":%.2f,\"y\":%.2f,\"distance\":%.2f,\"outside\":%s,\"peak\":%.2f,\"excursions\":%u}",i?",":"",d->id,d->name,d->x,d->y,d->distance,d->outside?"true":"false",d->peak,d->excursions);}
    printf("],");write_bark();
    printf(",\"activity\":");activity_json();printf(",\"outing\":");outing_json(0);printf(",\"home\":");home_json();printf(",\"lost\":");lost_json(stdout,&lost,1);puts("}");
}
static void positions(double t) {
    double bases_x[]={-7,5,6,-4},bases_y[]={5,7,-5,-8};
    for(int i=0;i<DOG_COUNT;i++) {
        double x=bases_x[i]+1.4*sin(t*.65+i),y=bases_y[i]+1.4*cos(t*.55+i);
        if(i==2 && run>0) {
            double d=8;
            if(t>=3 && t<10)d=8+(t-3)*24/7;
            else if(t>=10 && t<14)d=32;
            else if(t>=14 && t<21)d=32-(t-14)*24/7;
            x=.8*d;y=-.6*d;
        }
        Transition change=collar_read(&dogs[i],x,y,0,0);
        if(change==LEFT_RANGE)event("dog_left_range",&dogs[i]);
        if(change==RETURNED)event("dog_returned",&dogs[i]);
    }
}
static void recall_event(const RecallAttempt *a){
 char line[1200];snprintf(line,sizeof(line),"{\"kind\":\"event\",\"module\":\"outing\",\"event_id\":%u,\"outing_id\":%u,\"run_id\":%u,\"type\":\"recall_%s\",\"elapsed_s\":%.6f,\"dog_id\":\"%s\",\"dog_name\":\"%s\",\"attempt_id\":%u}",++event_seq,outing.id,outing.id,recall_status(a->state),outing.elapsed_us/1e6,dogs[a->dog].id,dogs[a->dog].name,a->id);capture(line);puts(line);
}
static void recall_json(void){
 printf("[");for(unsigned i=0;i<training.count;i++){RecallAttempt *a=&training.attempts[i];printf("%s{\"id\":%u,\"dog_id\":\"%s\",\"dog_name\":\"%s\",\"status\":\"%s\",\"called_s\":%.6f,\"initial_m\":%.4f,\"last_m\":%.4f,\"response_delay_s\":",i?",":"",a->id,dogs[a->dog].id,dogs[a->dog].name,recall_status(a->state),a->called_us/1e6,a->initial_m,a->last_m);if(a->response_us)printf("%.6f",(a->response_us-a->called_us)/1e6);else printf("null");printf(",\"arrival_delay_s\":");if(a->arrival_us)printf("%.6f",(a->arrival_us-a->called_us)/1e6);else printf("null");printf(",\"simulation\":true,\"fixture\":\"%s\"}",a->respond?"responds":"no_response");}printf("]");
}
static void home_metrics_json(const HomeMetric *m,unsigned i){
 printf("{\"id\":\"%s\",\"name\":\"%s\",\"observed_s\":%.3f,\"quiet_s\":%.3f,\"walk_s\":%.3f,\"run_s\":%.3f,\"unknown_s\":%.3f,\"distance_m\":%.3f,\"bark_starts\":%" PRIu64 ",\"pulse_valid\":%" PRIu64 ",\"pulse_missing\":%" PRIu64 ",\"pulse_rejected\":%" PRIu64 ",\"pulse_average_bpm\":",dogs[i].id,dogs[i].name,m->observed_s,m->quiet_s,m->walk_s,m->run_s,m->unknown_s,m->distance_m,m->barks,m->pulse_valid,m->pulse_missing,m->pulse_rejected);
 if(m->pulse_valid)printf("%.2f",m->pulse_sum/m->pulse_valid);else printf("null");printf(",\"pulse_peak_bpm\":");if(m->pulse_valid)printf("%.0f",m->pulse_peak);else printf("null");printf("}");
}
static void home_summary_json(uint64_t from,uint64_t to){
 HomeSummary summary;home_summary(&home,from,to,&summary);
 printf("{\"from_s\":%.3f,\"to_s\":%.3f,\"oldest_s\":%.3f,\"resolution_s\":10,\"group_active_s\":%.3f,\"dogs\":[",summary.from_us/1e6,summary.to_us/1e6,summary.oldest_us/1e6,summary.group_s);
 for(unsigned i=0;i<DOG_COUNT;i++){if(i)printf(",");home_metrics_json(&summary.dogs[i],i);}printf("],\"bark_events\":[");
 uint64_t first=home.event_count>HOME_EVENTS?home.event_count-HOME_EVENTS:0,total=0,emitted=0;
 for(uint64_t i=first;i<home.event_count;i++){BarkEvent *e=&home.events[i%HOME_EVENTS];uint64_t time=(e->started?e->onset_us:e->end_us)-home.started_us;if(time>=summary.from_us&&time<summary.to_us)total++;}
 for(uint64_t i=first,matched=0;i<home.event_count;i++){BarkEvent *e=&home.events[i%HOME_EVENTS];uint64_t time=(e->started?e->onset_us:e->end_us)-home.started_us;if(time<summary.from_us||time>=summary.to_us)continue;if(++matched+(uint64_t)256<=total)continue;
 printf("%s{\"dog_id\":\"%s\",\"dog_name\":\"%s\",\"type\":\"%s\",\"time_s\":%.3f,\"episode_id\":%" PRIu64 ",\"onset_uncertainty_ms\":20}",emitted++?",":"",dogs[e->collar].id,dogs[e->collar].name,e->started?"bark_started":"bark_ended",time/1e6,e->episode_id);}
 int incomplete=total>256;if(first&&summary.from_us<(home.events[first%HOME_EVENTS].onset_us-home.started_us))incomplete=1;
 printf("],\"bark_events_total_retained\":%" PRIu64 ",\"bark_events_truncated\":%s}",total,incomplete?"true":"false");
}
static void home_selected_summary(void){uint64_t from=home_custom?home_from:home.elapsed_us>home_window?home.elapsed_us-home_window:0;home_summary_json(from,home_custom?home_to:home.elapsed_us);}
static void home_json(void){
 printf("{\"id\":%u,\"active\":%s,\"elapsed_s\":%.3f,\"simulation\":true,\"summary\":",home.id,home.active?"true":"false",home.elapsed_us/1e6);home_selected_summary();printf(",\"dogs\":[");
 for(unsigned i=0;i<DOG_COUNT;i++){Pulse *p=&home.pulses[i];const char *q=pulse_status(p,home.elapsed_us);printf("%s{\"id\":\"%s\",\"name\":\"%s\",\"activity\":\"%s\",\"pulse_quality\":\"%s\",\"bpm\":",i?",":"",dogs[i].id,dogs[i].name,activity_name(home.activity.dogs[i].kind),q);if(!strcmp(q,"valid"))printf("%.0f",p->bpm);else printf("null");printf("}");}printf("]}");
}
static void home_report(const char *kind){
 printf("{\"kind\":\"%s\",\"schema_version\":1,\"source\":\"QNX 8.0\",\"simulation\":true,\"home_id\":%u,\"qnx_us\":%" PRIu64 ",\"monitoring_continues\":%s,\"summary\":",kind,home.id,now_us(),home.active?"true":"false");home_selected_summary();puts("}");
}
static void home_tick(void){
 if(!home.active)return;
 uint64_t now=now_us();home_advance(&home,now-home.started_us,now);
 uint64_t complete=home.elapsed_us/HOME_BIN_US;
 while(home_written<complete){printf("{\"kind\":\"home_bucket\",\"home_id\":%u,\"simulation\":true,\"summary\":",home.id);home_summary_json(home_written*HOME_BIN_US,(home_written+1)*HOME_BIN_US);puts("}");home_written++;}
}
static void lost_event_sink(const Lost *l,const LostEvent *e,void *context){
 (void)context;
 printf("{\"kind\":\"event\",\"module\":\"lost\",\"simulation\":true,\"event_id\":%u,\"lost_id\":%u,\"dog_id\":\"%s\",\"dog_name\":\"%s\",\"type\":\"%s\",\"at_s\":%.3f,\"packet\":%u}\n",++event_seq,l->id,lost_dog_id(l->dog),lost_dog(l->dog),e->type,e->at_us/1e6,e->packet);
}
static void lost_tick(void){
 if(lost.active)lost_advance(&lost,now_us()-lost_started);
 if(lost.done&&!lost_reported){printf("{\"kind\":\"lost_report\",\"schema_version\":1,\"source\":\"QNX 8.0\",\"simulation\":true,\"qnx_us\":%" PRIu64 ",\"lost\":",now_us());lost_json(stdout,&lost,1);puts("}");lost_reported=1;}
}
static void command(const char *line) {
    char op[16]={0};unsigned id=0;int accepted=0;const char *reason="invalid_command";
    if(sscanf(line,"%15s %u",op,&id)==2 && !strcmp(op,"CLOCK")){
        printf("{\"kind\":\"command\",\"command_id\":%u,\"accepted\":true,\"qnx_us\":%" PRIu64 ",\"reason\":\"clock_sample\"}\n",id,now_us());return;
    }
    if(!strcmp(op,"RENDER")&&id){
        unsigned alert=0;
        if(sscanf(line,"%15s %u %u",op,&id,&alert)==3&&alert&&alert_ids[alert%128]==alert){
            printf("{\"kind\":\"command\",\"command_id\":%u,\"accepted\":true,\"reason\":\"render_receipt\",\"event_id\":%u,\"qnx_roundtrip_us\":%" PRIu64 "}\n",id,alert,now_us()-alert_detected[alert%128]);return;
        }
    }
    if(lost.active&&strcmp(op,"LOSTEND")){
 printf("{\"kind\":\"command\",\"command_id\":%u,\"accepted\":false,\"reason\":\"find_goush_active\"}\n",id);state();return;
 }
    if(home.active&&strcmp(op,"HOMEEND")&&strcmp(op,"HOMEWIN")&&strcmp(op,"HOMERANGE")&&strcmp(op,"HOMESAVE")){
 printf("{\"kind\":\"command\",\"command_id\":%u,\"accepted\":false,\"reason\":\"home_monitoring_active\"}\n",id);state();return;
 }
 if(unified&&outing.active&&(!strcmp(op,"ACTSTART")||!strcmp(op,"LEASHSTART")||!strcmp(op,"BARKSTART")||!strcmp(op,"START"))){
 printf("{\"kind\":\"command\",\"command_id\":%u,\"accepted\":false,\"reason\":\"outing_running\"}\n",id);state();return;
 }
 if(!strcmp(op,"LOSTSTART")&&id){unsigned dog=0,scenario=0;reason="another_session_running";
  if(!home.active&&!activity_running&&!bark_running&&!running&&sscanf(line,"%15s %u %u %u",op,&id,&dog,&scenario)==4){lost_started=now_us();accepted=lost_start(&lost,lost_run+1,dog,scenario,lost_event_sink,NULL);if(accepted){++lost_run;lost_reported=0;home_selected=0;}reason=accepted?"ok":"invalid_search_scenario";}
 }
 if(!strcmp(op,"LOSTEND")&&id){lost_tick();accepted=lost_end(&lost,"operator_ended");reason=accepted?"ok":"no_active_search";lost_tick();}
 if(!strcmp(op,"HOMESTART")&&id){reason=(activity_running||bark_running||running)?"another_session_running":"ok";
  if(!activity_running&&!bark_running&&!running){home_selected=1;home_window=60000000ULL;home_custom=0;home_written=0;accepted=home_start(&home,++home_run,now_us());++bark_run;home_tick();}
 }
 if(!strcmp(op,"HOMEEND")&&id){reason=home.active?"ok":"home_not_running";if(home.active){home_tick();if(home.elapsed_us>home_written*HOME_BIN_US){printf("{\"kind\":\"home_bucket\",\"home_id\":%u,\"partial\":true,\"simulation\":true,\"summary\":",home.id);home_summary_json(home_written*HOME_BIN_US,home.elapsed_us);puts("}");}home_stop(&home);home_report("home_report");accepted=1;}}
 if(!strcmp(op,"HOMEWIN")&&id){unsigned seconds=0;reason="invalid_home_window";if(sscanf(line,"%15s %u %u",op,&id,&seconds)==3&&seconds>=10&&seconds<=86400&&home.id){home_window=(uint64_t)seconds*1000000ULL;home_custom=0;accepted=1;reason="ok";}}
 if(!strcmp(op,"HOMERANGE")&&id){unsigned from=0,to=0;reason="invalid_home_range";if(sscanf(line,"%15s %u %u %u",op,&id,&from,&to)==4&&from<to&&from%10==0&&to%10==0&&(uint64_t)from*1000000ULL<home.elapsed_us&&to-from<=86400){home_from=(uint64_t)from*1000000ULL;home_to=(uint64_t)to*1000000ULL;home_custom=1;accepted=1;reason="ok";}}
 if(!strcmp(op,"HOMESAVE")&&id){reason=home.id?"ok":"no_home_session";if(home.id){home_report("home_report");accepted=1;}}
 if(!strcmp(op,"RECALL")&&id){unsigned dog=0,respond=0;activity_tick();reason="recall_requires_free_play";
  if(unified&&outing.active&&!outing.leash&&sscanf(line,"%15s %u %u %u",op,&id,&dog,&respond)==4&&dog<DOG_COUNT){double distance=hypot(outing.x[dog]-outing.ox,outing.y[dog]-outing.oy);accepted=recall_begin(&training,dog,outing.elapsed_us,distance,(int)respond);reason=accepted?"ok":"already_near_or_attempt_active_or_capacity";if(accepted)recall_event(&training.attempts[training.count-1]);}
 }
 if((!strcmp(op,"OUTSTART")||!strcmp(op,"OUTLEASH"))&&id){
  reason=(activity_running||bark_running||running)?"another_session_running":"ok";
  if(!activity_running&&!bark_running&&!running){
   home_selected=0;memset(&training,0,sizeof(training));unified=1;activity_reset(&activity);memset(pulses,0,sizeof(pulses));pack_init(outing_range);++activity_run;
   outing_start(&outing,activity_run,!strcmp(op,"OUTLEASH"));outing_event_count=0;outing_overflow=0;outing_end_reason="";
   activity_running=1;activity_done=0;activity_started=now_us();activity_frame=0;owner_x=owner_y=0;
   bark_reset(&bark);++bark_run;bark_running=1;bark_done=0;bark_started_us=activity_started;bark_frame=0;bark_unified=1;
   outing_event("outing_started",NULL);activity_tick();accepted=1;
  }
 }
 if((!strcmp(op,"OUTFREE")||!strcmp(op,"OUTWALK"))&&id){
  activity_tick();bark_tick();reason="no_active_outing";
  if(unified&&outing.active){int mode=!strcmp(op,"OUTWALK"),changed=mode!=outing.leash;accepted=outing_mode(&outing,mode);reason=accepted?"ok":"mode_history_full";activity_leash=outing.leash;if(accepted&&changed&&mode){for(unsigned i=0;i<training.count;i++)if(training.attempts[i].state==1||training.attempts[i].state==2){training.attempts[i].state=6;recall_event(&training.attempts[i]);}}if(accepted&&changed)outing_event("mode_changed",NULL);}
 }
 if(!strcmp(op,"OUTEND")&&id){
  activity_tick();bark_tick();reason="no_active_outing";
  if(unified&&outing.active){outing_finish("operator_ended");accepted=1;reason="ok";}
 }
 if((!strcmp(op,"ACTSTART")||!strcmp(op,"LEASHSTART"))&&id){
        reason=activity_running?"activity_session_running":"ok";
        if(!activity_running){home_selected=0;unified=0;activity_leash=!strcmp(op,"LEASHSTART");owner_x=owner_y=0;memset(pulses,0,sizeof(pulses));activity_reset(&activity);++activity_run;activity_running=1;activity_done=0;activity_started=now_us();activity_frame=0;activity_tick();accepted=1;}
    }
    if(!strcmp(op,"BARKSTART")&&id){
        reason=bark_running?"bark_session_running":"ok";
        unsigned choice=0;
        if(sscanf(line,"%15s %u %u",op,&id,&choice)<3)choice=0;
        if(choice>5)reason="invalid_bark_fixture";
        else if(!bark_running){
            fixture=choice;first_report=-1;
            memset(candidate_arrival,0,sizeof(candidate_arrival));
            memset(first_onset,0,sizeof(first_onset));
            home_selected=0;bark_unified=0;bark_reset(&bark);++bark_run;compare_run=bark_run;bark_running=1;bark_done=0;bark_started_us=now_us();bark_frame=0;accepted=1;}
    }
    if(!strcmp(op,"START")&&id) {
        reason=running?"session_running":"ok";
        if(!running){pack_init(dogs);++run;running=1;done=0;started=now_s();phase="playing";positions(0);accepted=1;event("session_started",NULL);}
    }
    printf("{\"kind\":\"command\",\"command_id\":%u,\"accepted\":%s,\"reason\":\"%s\"}\n",id,accepted?"true":"false",reason);state();
}
int main(void) {
    struct utsname u;struct termios tty;static char output_buffer[16384];
    setvbuf(stdout,output_buffer,_IOLBF,sizeof output_buffer);pack_init(dogs);positions(0);
    if(!bark_init(&bark,DOG_COUNT,bark_event,NULL))return 3;
    if(!activity_init(&activity,DOG_COUNT))return 4;
    if(!home_init(&home,bark_event,&home))return 5;
    if(uname(&u)!=0)return 2;
    if(tcgetattr(STDIN_FILENO,&tty)==0){tty.c_lflag&=~(ECHO|ICANON);tty.c_iflag&=~(IXON|IXOFF);tty.c_cc[VMIN]=1;tty.c_cc[VTIME]=0;tcsetattr(STDIN_FILENO,TCSANOW,&tty);}
    printf("{\"kind\":\"ready\",\"project\":\"hush\",\"os\":\"%s\",\"release\":\"%s\",\"machine\":\"%s\",\"simulation\":true}\n",u.sysname,u.release,u.machine);
    char input[256];size_t used=0;double next=0;
    for(;;){
        fd_set fds;FD_ZERO(&fds);FD_SET(STDIN_FILENO,&fds);struct timeval tv={0,10000};
        if(select(STDIN_FILENO+1,&fds,NULL,NULL,&tv)>0){char data[128];ssize_t n=read(STDIN_FILENO,data,sizeof(data));for(ssize_t i=0;i<n;i++){if(data[i]=='\n'||data[i]=='\r'){if(used){input[used]=0;command(input);used=0;}}else if(used<sizeof(input)-1)input[used++]=data[i];else used=0;}}
        bark_tick();activity_tick();home_tick();lost_tick();
        if(unified&&outing.active&&(outing.elapsed_us>=OUTING_MAX_US||outing_overflow))outing_finish(outing_overflow?"event_capacity":"demo_time_limit");
        if(now_s()>=next){
            if(running){double t=now_s()-started;phase=t<3?"playing":t<10?"moving_out":t<14?"outside":"returning";positions(t);if(t>=22){running=0;done=1;phase="complete";event("session_completed",NULL);}}
            publish_tick();next=now_s()+(home.active?1:.25);
        }
    }
}
