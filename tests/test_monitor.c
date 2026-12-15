#include <math.h>
#include <stdio.h>
#include <string.h>
#include "monitor.h"
#ifndef __QNXNTO__
#error These acceptance tests must execute on QNX.
#endif
int main(void) {
    Collar d[DOG_COUNT]; unsigned passed=0,failed=0;
#define CHECK(label, expr) do { int ok=(expr); printf("{\"kind\":\"test\",\"name\":\"%s\",\"pass\":%s}\n",label,ok?"true":"false"); if(ok)++passed;else++failed; } while(0)
    pack_init(d);
    CHECK("four_independent_identifiers", strcmp(d[0].id,d[1].id) && strcmp(d[2].id,d[3].id));
    CHECK("requested_names", !strcmp(d[0].name,"Bella") && !strcmp(d[1].name,"Estella") && !strcmp(d[2].name,"Brave") && !strcmp(d[3].name,"Blessy"));
    CHECK("euclidean_distance", collar_read(&d[0],3,4,0,0)==NO_CHANGE && fabs(d[0].distance-5)<0.0001);
    CHECK("owner_position_used", collar_read(&d[0],13,14,10,10)==NO_CHANGE && fabs(d[0].distance-5)<0.0001);
    CHECK("boundary_inside", collar_read(&d[2],12,16,0,0)==NO_CHANGE && !d[2].outside);
    CHECK("brave_leaves", collar_read(&d[2],20.1,0,0,0)==LEFT_RANGE && d[2].outside);
    CHECK("other_collars_unchanged", !d[0].outside && !d[1].outside && !d[3].outside);
    CHECK("no_repeated_leave_peak_recorded", collar_read(&d[2],32,0,0,0)==NO_CHANGE && d[2].excursions==1 && d[2].peak==32);
    CHECK("second_collar_independent", collar_read(&d[3],0,-25,0,0)==LEFT_RANGE && d[3].outside && d[2].outside);
    CHECK("brave_return_event", collar_read(&d[2],19,0,0,0)==RETURNED && !d[2].outside && d[2].peak==32);
    CHECK("blessy_remains_outside", d[3].outside);
    CHECK("no_duplicate_return", collar_read(&d[2],8,0,0,0)==NO_CHANGE);
    CHECK("second_excursion", collar_read(&d[2],21,0,0,0)==LEFT_RANGE && d[2].excursions==2 && d[2].peak==21);
    printf("{\"kind\":\"test_summary\",\"passed\":%u,\"failed\":%u}\n",passed,failed);
    return failed?1:0;
}
