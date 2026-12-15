#ifndef HUSH_MONITOR_H
#define HUSH_MONITOR_H
#define DOG_COUNT 4
#define PLAY_RADIUS 20.0
typedef struct { const char *id, *name; double x,y,distance,peak; int outside; unsigned excursions; } Collar;
typedef enum { NO_CHANGE, LEFT_RANGE, RETURNED } Transition;
void pack_init(Collar dogs[DOG_COUNT]);
Transition collar_read(Collar *dog, double x, double y, double owner_x, double owner_y);
#endif
