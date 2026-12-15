#ifndef HUSH_HOME_H
#define HUSH_HOME_H
#include "activity.h"
#include "pulse.h"
#include "bark.h"
#define HOME_BIN_US 10000000ULL
#define HOME_BINS 8640
#define HOME_DOGS 4
#define HOME_EVENTS 16384
typedef struct {double observed_s,quiet_s,walk_s,run_s,unknown_s,distance_m,pulse_sum,pulse_peak;uint64_t pulse_valid,pulse_missing,pulse_rejected,barks;} HomeMetric;
typedef struct {uint64_t key;int used;double group_s;HomeMetric dogs[HOME_DOGS];} HomeBin;
typedef struct {uint64_t from_us,to_us,oldest_us;double group_s;HomeMetric dogs[HOME_DOGS];} HomeSummary;
typedef struct {
 unsigned id;int active;uint64_t started_us,frame,elapsed_us;double x[HOME_DOGS],y[HOME_DOGS];
 BarkEvent *events;uint64_t event_count;ActivityEngine activity;Pulse pulses[HOME_DOGS];BarkEngine bark;HomeBin *bins;BarkSink sink;void *context;
} Home;
int home_init(Home *h,BarkSink sink,void *context);
int home_start(Home *h,unsigned id,uint64_t started);
void home_advance(Home *h,uint64_t elapsed,uint64_t detected);
void home_stop(Home *h);
void home_summary(Home *h,uint64_t from,uint64_t to,HomeSummary *s);
void home_free(Home *h);
#endif
