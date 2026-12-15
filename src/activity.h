#ifndef HUSH_ACTIVITY_H
#define HUSH_ACTIVITY_H
#include <stddef.h>
#include <stdint.h>
#define ACTIVITY_REST_MAX_MPS 0.2
#define ACTIVITY_RUN_MIN_MPS 2.0
#define ACTIVITY_MAX_MPS 12.0
#define ACTIVITY_MAX_GAP_US 500000ULL
typedef enum { ACT_UNKNOWN, ACT_REST, ACT_WALK, ACT_RUN } ActivityKind;
typedef struct {
 double x,y,distance_m,speed_mps,peak_mps;
 uint64_t last_us,last_seq,rest_us,walk_us,run_us,unknown_us,rejected;
 int seeded;ActivityKind kind;
} ActivityDog;
typedef struct {ActivityDog *dogs;size_t count;} ActivityEngine;
int activity_init(ActivityEngine *e,size_t count);
void activity_reset(ActivityEngine *e);
void activity_free(ActivityEngine *e);
int activity_sample(ActivityEngine *e,size_t dog,uint64_t seq,uint64_t sampled_us,double x,double y);
const char *activity_name(ActivityKind kind);
#endif
