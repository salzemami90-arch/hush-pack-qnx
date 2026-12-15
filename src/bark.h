#ifndef HUSH_BARK_H
#define HUSH_BARK_H
#include <stdint.h>
#include <stddef.h>
#define BARK_SAMPLE_US 20000ULL
#define BARK_SILENCE_US 300000ULL
/* Registry size is supplied at runtime, independent of the four demo identities. */
typedef struct {
    uint64_t last_seq,last_sample_us,candidate_us,onset_us,last_voiced_us,silence_us,episode_id,voiced_us;
    unsigned positives;
    int seen,active,silent;
} BarkState;
typedef struct {
    size_t collar;
    uint64_t episode_id,onset_us,end_us,detected_us,voiced_us;
    int started;
} BarkEvent;
typedef void (*BarkSink)(const BarkEvent *,void *);
typedef struct {BarkState *states;size_t count;uint64_t next_episode;BarkSink sink;void *context;} BarkEngine;
int bark_init(BarkEngine *,size_t,BarkSink,void *);
void bark_reset(BarkEngine *);
void bark_free(BarkEngine *);
int bark_sample(BarkEngine *,size_t,uint64_t,uint64_t,uint64_t,double);
#endif
