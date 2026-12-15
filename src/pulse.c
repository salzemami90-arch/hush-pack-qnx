#include "pulse.h"
#include <math.h>
#include <string.h>
int pulse_sample(Pulse *p,uint64_t us,double bpm,int good){
 if(p->seen&&us<=p->last_us){p->rejected++;return 0;}
 p->seen=1;p->last_us=us;
 /* Broad transport validity bounds, not canine clinical thresholds. */
 p->good=good&&isfinite(bpm)&&bpm>0&&bpm<=400;
 if(!p->good){p->rejected++;return 0;}
 p->bpm=bpm;p->sum+=bpm;p->count++;if(bpm>p->peak)p->peak=bpm;return 1;
}
const char *pulse_status(const Pulse *p,uint64_t now){
 if(!p->seen)return "unavailable";
 if(now<p->last_us||now-p->last_us>PULSE_STALE_US)return "stale";
 return p->good?"valid":"poor_signal";
}
