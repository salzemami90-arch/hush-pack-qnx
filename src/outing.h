#ifndef HUSH_OUTING_H
#define HUSH_OUTING_H
#include <stdint.h>
#define OUTING_MAX_US 120000000ULL
#define OUTING_MODES 64
#define OUTING_DOGS 4
typedef struct {uint64_t from_us;int leash;} OutingMode;
typedef struct {
 unsigned id;int active,done,leash;uint64_t elapsed_us;
 double ox,oy,x[OUTING_DOGS],y[OUTING_DOGS];
 OutingMode modes[OUTING_MODES];unsigned mode_count;
} Outing;
int outing_start(Outing *o,unsigned id,int leash);
int outing_mode(Outing *o,int leash);
int outing_step(Outing *o,uint64_t elapsed);
int outing_end(Outing *o);
int outing_gathering(const Outing *o);
#endif
