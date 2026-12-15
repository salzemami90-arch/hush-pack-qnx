#ifndef HUSH_ACTIVITY_DEMO_H
#define HUSH_ACTIVITY_DEMO_H
#include <stdint.h>
#define ACTIVITY_FRAME_US 100000ULL
#define ACTIVITY_FRAMES 240
/* Fixture profile, not an assessment of these real dogs. */
double activity_demo_path(unsigned dog,uint64_t sample_us);
void activity_demo_position(unsigned dog,uint64_t sample_us,double *x,double *y);
void activity_leash_position(unsigned dog,uint64_t sample_us,double *x,double *y,double *owner_x,double *owner_y);
#endif
