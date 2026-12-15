#ifndef HUSH_RECALL_H
#define HUSH_RECALL_H
#include <stdint.h>
#define RECALL_MAX 32
typedef struct {unsigned id,dog;int state,respond;uint64_t called_us,last_us,response_us,arrival_us,candidate_us,near_us;double initial_m,last_m;} RecallAttempt;
typedef struct {RecallAttempt attempts[RECALL_MAX];unsigned count;} Recall;
/* state: 1 waiting, 2 returning, 3 arrived, 4 no response, 5 not arrived, 6 cancelled, 7 unreliable */
int recall_begin(Recall *r,unsigned dog,uint64_t us,double distance,int respond);
RecallAttempt *recall_active(Recall *r,unsigned dog);
int recall_observe(RecallAttempt *a,uint64_t us,double distance);
void recall_cancel(Recall *r);
const char *recall_status(int state);
#endif
