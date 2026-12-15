#include "recall.h"
#include <math.h>
RecallAttempt *recall_active(Recall *r,unsigned dog){for(unsigned i=0;i<r->count;i++)if(r->attempts[i].dog==dog&&(r->attempts[i].state==1||r->attempts[i].state==2))return &r->attempts[i];return 0;}
int recall_begin(Recall *r,unsigned dog,uint64_t us,double distance,int respond){
 if(dog>=4||!isfinite(distance)||distance<=2||r->count==RECALL_MAX||recall_active(r,dog)||(respond!=0&&respond!=1))return 0;
 unsigned i=r->count++;r->attempts[i]=(RecallAttempt){.id=i+1,.dog=dog,.state=1,.respond=respond,.called_us=us,.last_us=us,.initial_m=distance,.last_m=distance};return 1;
}
int recall_observe(RecallAttempt *a,uint64_t us,double distance){
 if(!a||(a->state!=1&&a->state!=2)||us<=a->last_us||!isfinite(distance)||distance<0)return 0;
 int old=a->state;
 if(us-a->last_us>500000){a->state=7;return 1;}
 a->last_us=us;
 if(a->state==1){
  if(a->initial_m-distance>=.3&&distance<=a->last_m+.01){if(!a->candidate_us)a->candidate_us=us;if(us-a->candidate_us>=200000){a->response_us=a->candidate_us;a->state=2;}}
  else a->candidate_us=0;
 }
 if(a->state==2){if(distance<=1.5){if(!a->near_us)a->near_us=us;if(us-a->near_us>=300000){a->arrival_us=a->near_us;a->state=3;}}else a->near_us=0;}
 if((a->state==1||a->state==2)&&us-a->called_us>=10000000)a->state=a->state==1?4:5;
 a->last_m=distance;return a->state!=old;
}
void recall_cancel(Recall *r){for(unsigned i=0;i<r->count;i++)if(r->attempts[i].state==1||r->attempts[i].state==2)r->attempts[i].state=6;}
const char *recall_status(int state){switch(state){case 1:return "waiting";case 2:return "returning";case 3:return "arrived";case 4:return "no_response";case 5:return "not_arrived";case 6:return "cancelled";case 7:return "unreliable";default:return "ready";}}
