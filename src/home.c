#include "home.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
static HomeBin *bucket(Home *h,uint64_t key){HomeBin *b=&h->bins[key%HOME_BINS];if(!b->used||b->key!=key){memset(b,0,sizeof(*b));b->key=key;b->used=1;}return b;}
static void on_bark(const BarkEvent *e,void *context){Home *h=context;h->events[h->event_count++%HOME_EVENTS]=*e;if(e->started)bucket(h,(e->onset_us-h->started_us)/HOME_BIN_US)->dogs[e->collar].barks++;if(h->sink)h->sink(e,h->context);}
int home_init(Home *h,BarkSink sink,void *context){memset(h,0,sizeof(*h));h->sink=sink;h->context=context;h->bins=calloc(HOME_BINS,sizeof(HomeBin));h->events=calloc(HOME_EVENTS,sizeof(BarkEvent));if(!h->bins||!h->events||!activity_init(&h->activity,HOME_DOGS)||!bark_init(&h->bark,HOME_DOGS,on_bark,h)){home_free(h);return 0;}return 1;}
int home_start(Home *h,unsigned id,uint64_t start){if(h->active||!id)return 0;memset(h->bins,0,HOME_BINS*sizeof(HomeBin));memset(h->pulses,0,sizeof(h->pulses));memset(h->x,0,sizeof(h->x));memset(h->y,0,sizeof(h->y));activity_reset(&h->activity);bark_reset(&h->bark);h->id=id;h->event_count=0;h->started_us=start;h->frame=0;h->elapsed_us=0;h->active=1;return 1;}
void home_advance(Home *h,uint64_t elapsed,uint64_t detected){
 if(!h->active||elapsed<h->elapsed_us)return;
 while(h->frame*BARK_SAMPLE_US<=elapsed){uint64_t t=h->frame*BARK_SAMPLE_US;h->elapsed_us=t;unsigned second=(unsigned)(t/1000000ULL),phase=second%60;
  if(h->frame%5==0){HomeBin *b=bucket(h,t?(t-1)/HOME_BIN_US:0);unsigned moving=0;
   for(unsigned i=0;i<HOME_DOGS;i++){
    ActivityDog old=h->activity.dogs[i];double speed=(phase>=15&&phase<30)?(i==0?.8:2.4):((phase>=40+i*2&&phase<45+i*2)?1:0);double angle=i*1.4+t/1e6*.4;
    if(t){h->x[i]+=.1*speed*cos(angle);h->y[i]+=.1*speed*sin(angle);}
    activity_sample(&h->activity,i,h->frame+1,h->started_us+t,h->x[i],h->y[i]);ActivityDog *d=&h->activity.dogs[i];HomeMetric *m=&b->dogs[i];
    if(t){m->observed_s+=.1;m->quiet_s+=(d->rest_us-old.rest_us)/1e6;m->walk_s+=(d->walk_us-old.walk_us)/1e6;m->run_s+=(d->run_us-old.run_us)/1e6;m->unknown_s+=(d->unknown_us-old.unknown_us)/1e6;m->distance_m+=d->distance_m-old.distance_m;}
    if(d->kind==ACT_WALK||d->kind==ACT_RUN)moving++;
   }
   if(t&&moving>=2)b->group_s+=.1;
  }
  if(h->frame%50==0){HomeBin *b=bucket(h,t/HOME_BIN_US);for(unsigned i=0;i<HOME_DOGS;i++){HomeMetric *m=&b->dogs[i];if(i==0&&phase>=9&&phase<14){m->pulse_missing++;continue;}int good=!(i==3&&phase>=16&&phase<19);double bpm=85+7*i+(h->activity.dogs[i].kind==ACT_RUN?50:h->activity.dogs[i].kind==ACT_WALK?20:0)+second%3;if(pulse_sample(&h->pulses[i],t,bpm,good)){m->pulse_valid++;m->pulse_sum+=bpm;if(bpm>m->pulse_peak)m->pulse_peak=bpm;}else m->pulse_rejected++;}}
  uint64_t ms=(t/1000)%60000;
  for(unsigned i=0;i<HOME_DOGS;i++){int positive=(i==0&&ms>=22000&&ms<23100)||(i==2&&ms>=22040&&ms<23200)||((i==1||i==3)&&ms>=24000&&ms<24600);bark_sample(&h->bark,i,h->frame+1,h->started_us+t,detected<h->started_us+t?h->started_us+t:detected,positive?.95:.05);}
  h->frame++;
 }
}
void home_stop(Home *h){h->active=0;}
static void add(HomeMetric *a,const HomeMetric *b){a->observed_s+=b->observed_s;a->quiet_s+=b->quiet_s;a->walk_s+=b->walk_s;a->run_s+=b->run_s;a->unknown_s+=b->unknown_s;a->distance_m+=b->distance_m;a->pulse_sum+=b->pulse_sum;if(b->pulse_peak>a->pulse_peak)a->pulse_peak=b->pulse_peak;a->pulse_valid+=b->pulse_valid;a->pulse_missing+=b->pulse_missing;a->pulse_rejected+=b->pulse_rejected;a->barks+=b->barks;}
void home_summary(Home *h,uint64_t from,uint64_t to,HomeSummary *s){
 memset(s,0,sizeof(*s));uint64_t newest=h->elapsed_us/HOME_BIN_US,oldest=newest>=HOME_BINS?newest-HOME_BINS+1:0;s->oldest_us=oldest*HOME_BIN_US;
 from=from/HOME_BIN_US*HOME_BIN_US;if(from<s->oldest_us)from=s->oldest_us;if(to>h->elapsed_us)to=h->elapsed_us;else if(to<h->elapsed_us)to=to/HOME_BIN_US*HOME_BIN_US;
 s->from_us=from;s->to_us=to;if(to<=from)return;
 for(uint64_t key=from/HOME_BIN_US;key<=to/HOME_BIN_US;key++){HomeBin *b=&h->bins[key%HOME_BINS];if(!b->used||b->key!=key)continue;if(key*HOME_BIN_US==to)continue;for(unsigned i=0;i<HOME_DOGS;i++)add(&s->dogs[i],&b->dogs[i]);s->group_s+=b->group_s;}
}
void home_free(Home *h){activity_free(&h->activity);bark_free(&h->bark);free(h->bins);free(h->events);h->events=0;h->bins=0;}
