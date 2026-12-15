#ifndef HUSH_LOST_H
#define HUSH_LOST_H
#include <stdint.h>
#include <stdio.h>
#define LOST_HISTORY 64
#define LOST_MAX_US 28000000ULL
#define LOST_FRESH_US 5000000ULL
/* All positions and transport outcomes in this module are synthetic. */
typedef struct {unsigned packet;uint64_t sampled_us;double x,y,accuracy_m;int source;} LostFix;
typedef struct {uint64_t at_us;const char *type;unsigned packet;uint64_t sampled_us;} LostEvent;
struct Lost;
typedef void (*LostSink)(const struct Lost *,const LostEvent *,void *);
typedef struct Lost {
 unsigned id,dog,scenario,step;int active,done,cell_available,satellite,has_fix,overflow;
 uint64_t elapsed_us,received_us;LostFix fix;
 unsigned accepted,rejected,event_count;LostEvent events[LOST_HISTORY];
 const char *end_reason;LostSink sink;void *context;
} Lost;
const char *lost_dog(unsigned dog);
const char *lost_dog_id(unsigned dog);
const char *lost_scenario(unsigned scenario);
int lost_start(Lost *l,unsigned id,unsigned dog,unsigned scenario,LostSink sink,void *context);
int lost_receive(Lost *l,unsigned session,const LostFix *f);
void lost_advance(Lost *l,uint64_t elapsed_us);
int lost_end(Lost *l,const char *reason);
const char *lost_quality(const Lost *l);
void lost_json(FILE *out,const Lost *l,int history);
#endif
