#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "bark.h"
int bark_init(BarkEngine *e,size_t count,BarkSink sink,void *context) {
    if(!e||!count||count>SIZE_MAX/sizeof(BarkState))return 0;
    *e=(BarkEngine){.count=count,.sink=sink,.context=context};
    e->states=calloc(count,sizeof(BarkState));return e->states!=NULL;
}
void bark_reset(BarkEngine *e){memset(e->states,0,e->count*sizeof(BarkState));}
void bark_free(BarkEngine *e){free(e->states);*e=(BarkEngine){0};}
static void emit(BarkEngine *e,size_t index,int start,uint64_t detected) {
    BarkState *s=&e->states[index];
    BarkEvent event={.collar=index,.episode_id=s->episode_id,.onset_us=s->onset_us,
      .end_us=start?0:s->silence_us,.detected_us=detected,.voiced_us=s->voiced_us,.started=start};
    if(e->sink)e->sink(&event,e->context);
}
int bark_sample(BarkEngine *e,size_t index,uint64_t seq,uint64_t sample,uint64_t detected,double score) {
    if(!e||index>=e->count||!isfinite(score)||score<0||score>1||detected<sample)return -1;
    BarkState *s=&e->states[index];
    if(s->seen&&(seq<=s->last_seq||sample<=s->last_sample_us))return -1;
    /* Missing frames invalidate a pending onset; no invented samples are inserted. */
    if(s->seen&&sample-s->last_sample_us>BARK_SAMPLE_US*2&&!s->active)s->positives=0;
    s->seen=1;s->last_seq=seq;s->last_sample_us=sample;
    if(score>=.7) {
        if(!s->active) {
            if(!s->positives)s->candidate_us=sample;
            ++s->positives;
            if(s->positives>=2) {
                s->active=1;s->onset_us=s->candidate_us;s->episode_id=++e->next_episode;
                s->voiced_us=s->positives*BARK_SAMPLE_US;s->last_voiced_us=sample;s->silent=0;
                emit(e,index,1,detected);
            }
        } else {s->voiced_us+=BARK_SAMPLE_US;s->last_voiced_us=sample;s->silent=0;}
    } else {
        s->positives=0;
        if(s->active) {
            if(!s->silent){s->silent=1;s->silence_us=sample;}
            if(sample-s->silence_us>=BARK_SILENCE_US){s->active=0;emit(e,index,0,detected);}
        }
    }
    return 0;
}
