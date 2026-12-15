#ifndef HUSH_PULSE_H
#define HUSH_PULSE_H
#include <stdint.h>
#define PULSE_STALE_US 2500000ULL
typedef struct {double bpm,sum,peak;uint64_t last_us,count,rejected;int seen,good;} Pulse;
int pulse_sample(Pulse *p,uint64_t us,double bpm,int good);
const char *pulse_status(const Pulse *p,uint64_t now);
#endif
