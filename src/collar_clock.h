#ifndef COLLAR_CLOCK_H
#define COLLAR_CLOCK_H
#include <stdint.h>
typedef struct {
    int64_t local_anchor, hub_anchor, local_span, hub_span;
    int valid;
} CollarClock;
int align_clock(CollarClock *,int64_t,int64_t,int64_t,int64_t);
int convert_clock(const CollarClock *,int64_t,int64_t *,int64_t *);
#endif
