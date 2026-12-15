#include <math.h>
#include "monitor.h"
void pack_init(Collar d[DOG_COUNT]) {
    const char *ids[]={"collar-01","collar-02","collar-03","collar-04"};
    const char *names[]={"Bella","Estella","Brave","Blessy"};
    for(int i=0;i<DOG_COUNT;i++) d[i]=(Collar){.id=ids[i],.name=names[i]};
}
Transition collar_read(Collar *d, double x, double y, double ox, double oy) {
    d->x=x; d->y=y; d->distance=hypot(x-ox,y-oy);
    if (d->distance>PLAY_RADIUS) {
        if (!d->outside) { d->outside=1; d->peak=d->distance; ++d->excursions; return LEFT_RANGE; }
        if(d->distance>d->peak) d->peak=d->distance;
    } else if(d->outside) { d->outside=0; return RETURNED; }
    return NO_CHANGE;
}
