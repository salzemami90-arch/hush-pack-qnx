#define _QNX_SOURCE 1
#include "bark.h"
#include "collar_clock.h"
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <inttypes.h>
#include <math.h>
enum {TRIALS=200,DOGS=4,TICKS=300,CUT=40,BACK=165,QSIZE=BACK-CUT,COUNT=TICKS*TRIALS};
#define BASE 30000000LL
#define STEP 20000LL
typedef struct {int64_t local;unsigned dog,seq,voice;} Packet;
typedef struct {
    int stop;
    unsigned reset,count;
    int64_t now,ref[DOGS][4];
    Packet items[QSIZE+DOGS+1];
} Frame;
enum {WAITING=0,TIE=DOGS+1,INCOMPLETE};
typedef struct {
    unsigned seen,stops,duplicates,missing,received,errors,offline,decision,reported;
    int64_t onset[DOGS],bound[DOGS],gap,limit;
} Result;
static CollarClock clocks[DOGS];
static uint64_t last[DOGS],last_contact[DOGS];
static Result live;
static BarkEngine engine;
static void capture(const BarkEvent *e,void *ctx){
    (void)ctx;
    if(e->started){
        if(!live.seen)live.reported=(unsigned)e->collar+1;
        if(live.onset[e->collar])live.errors++;
        live.onset[e->collar]=(int64_t)e->onset_us;
        live.seen++;
    }else live.stops++;
}
static void process_frame(const Frame *f,Result *r){
    if(f->reset){
        bark_reset(&engine);
        memset(&live,0,sizeof live);memset(last,0,sizeof last);memset(last_contact,0,sizeof last_contact);
        for(int i=0;i<DOGS;i++){
            const int64_t *z=f->ref[i];
            if(!align_clock(&clocks[i],z[0],z[1],z[2],z[3]))live.errors++;
        }
    }
    for(unsigned i=0;i<f->count;i++){
        const Packet *p=&f->items[i];unsigned d=p->dog;
        if(d>=DOGS){live.errors++;continue;}
        if(p->seq<=last[d]){live.duplicates++;continue;}
        int64_t corrected,uncertainty;
        if(!convert_clock(&clocks[d],p->local,&corrected,&uncertainty)||corrected>f->now){
            live.errors++;continue;
        }
        if(p->seq>last[d]+1)live.missing+=(unsigned)(p->seq-last[d]-1);
        last[d]=p->seq;last_contact[d]=(uint64_t)f->now;live.received++;
        if(!live.onset[d])live.bound[d]=uncertainty;
        if(bark_sample(&engine,d,p->seq,(uint64_t)corrected,(uint64_t)f->now,p->voice?.96:.03)<0)live.errors++;
    }
    live.offline=0;
    for(unsigned d=0;d<DOGS;d++)
        if(!last_contact[d] || (uint64_t)f->now-last_contact[d]>=250000)live.offline|=1U<<d;
    live.decision=WAITING;
    if(live.missing)live.decision=INCOMPLETE;
    else if(!live.offline && live.seen>=2){
        /* Compare the earliest onset with every other collar. The
           closest clock by time need not have the largest uncertainty. */
        unsigned first=0;
        for(unsigned d=0;d<DOGS;d++)
            if(live.onset[d]&&(!live.onset[first]||live.onset[d]<live.onset[first]))first=d;
        live.decision=first+1;
        int64_t margin=INT64_MAX;
        for(unsigned d=0;d<DOGS;d++){
            if(!live.onset[d]||d==first)continue;
            int64_t gap=live.onset[d]-live.onset[first];
            int64_t limit=(int64_t)BARK_SAMPLE_US+live.bound[first]+live.bound[d];
            if(gap-limit<margin){
                margin=gap-limit;live.gap=gap;live.limit=limit;
            }
            if(gap<=limit)live.decision=TIE;
        }
    }
    *r=live;
}
#include "stress_ipc.h"
static const char *label[]={"pending","Bella","Estella","Brave","Blessy","uncertain","incomplete"};
static const char *names[]={"none","Bella","Estella","Brave","Blessy"};
static int offsets[DOGS]={1500,-740,-1200,330};
static int rates[DOGS]={320,-175,-250,90};
static double times[COUNT];
/* Only the source and its oracle know these parameters. The receiver
   sees raw collar times, two noisy beacon pairs, scores and sequence IDs. */
static int64_t local_stamp(unsigned d,int64_t t){
    return t+offsets[d]*1000LL+(t-BASE)*rates[d]/1000000LL;
}
static void display(const char *stage,unsigned done,const Result *r,unsigned cached,unsigned errors){
    printf("{\"kind\":\"stage\",\"stage\":\"%s\",\"trials\":%u,\"offsets\":[%d,%d,%d,%d],\"ppm\":[%d,%d,%d,%d],\"offline\":%u,\"cached\":%u,\"missing\":%u,\"replays\":%u,\"starts\":%u,\"first_report\":\"%s\",\"decision\":\"%s\",\"gap_us\":%" PRId64 ",\"limit_us\":%" PRId64 ",\"errors\":%u}\n",
        stage,done,offsets[0],offsets[1],offsets[2],offsets[3],rates[0],rates[1],rates[2],rates[3],
        r->offline,cached,r->missing,r->duplicates,r->seen,names[r->reported],label[r->decision],r->gap,r->limit,errors);
}
int main(void){
    init_guest("hush");
    if(!bark_init(&engine,DOGS,capture,NULL))fail("bark_init");
    unsigned errors=0,received=0,missing=0,dup=0,starts=0,stops=0,cuts=0,back=0;
    unsigned restored=0,correct=0,unresolved=0,incomplete=0,missed=0,withheld=0;
    unsigned by_dog[DOGS]={0},led[DOGS]={0};
    int64_t worst=0;
    CollarClock test;
    int64_t out,bound;
    if(align_clock(&test,100,100,90,10000001)||convert_clock(&test,100,&out,&bound))errors++;
    if(!align_clock(&test,0,0,10000000,10000000)||convert_clock(&test,0,&out,&bound)||
        convert_clock(&test,24000000,&out,&bound))errors++;
    for(unsigned trial=0;trial<TRIALS;trial++){
        int mode=(int)(trial%5);
        int interrupted=mode<=2, lost=mode==2;
        unsigned lead=(trial/5)%DOGS;
        unsigned other=(lead+2)%DOGS;
        int begin[DOGS];
        begin[lead]=50;begin[other]=mode==1?51:mode==4?48:52;
        begin[(lead+1)%DOGS]=193;begin[(lead+3)%DOGS]=231;
        if(trial>=5){
            for(int d=0;d<DOGS;d++){
                offsets[d]=(int)((trial*97U+(unsigned)d*907U)%3601U)-1800;
                rates[d]=(int)((trial*53U+(unsigned)d*193U)%901U)-450;
            }
        }
        Result r={0};
        Packet cache[QSIZE];
        unsigned n=0;
        Frame f={0};
        for(unsigned d=0;d<DOGS;d++){
            f.ref[d][0]=local_stamp(d,BASE-10000000);
            f.ref[d][1]=BASE-10000000+(int)((trial*17+d*79)%901)-450;
            f.ref[d][2]=local_stamp(d,BASE);
            f.ref[d][3]=BASE+(int)((trial*29+d*131)%901)-450;
        }
        for(int k=0;k<TICKS;k++){
            int64_t now=BASE+k*STEP;
            f.now=now+2000;f.count=0;f.reset=(k==0);
            if(k==BACK&&n){
                for(unsigned j=0;j<n;j++)f.items[f.count++]=cache[j];
                restored+=n;n=0;
            }
            for(unsigned d=0;d<DOGS;d++){
                Packet p={local_stamp(d,now),d,(unsigned)k+1,k>=begin[d]&&k<begin[d]+24};
                if(d==lead&&interrupted&&k>=CUT&&k<BACK){
                    if(!lost){if(n>=QSIZE)fail("buffer overflow");cache[n++]=p;}
                    continue;
                }
                f.items[f.count++]=p;
                if(d==lead&&k==BACK)f.items[f.count++]=p;
            }
            double us=request(&f,&r);
            times[trial*TICKS+k]=us;
            if(us>=STEP)missed++;
            if(k==75&&interrupted){
                if(r.offline==(1U<<lead)){cuts++;by_dog[lead]++;}else errors++;
                if(r.reported==other+1 && r.decision==WAITING&&!r.onset[lead])withheld++;else errors++;
            }
            if(k==BACK&&interrupted){
                if(!r.offline)back++;else errors++;
            }
            const char *phase=NULL;
            if(trial==0){
                if(k==10)phase="sync";
                if(k==75)phase="offline";
                if(k==164)phase="buffer";
                if(k==166)phase="corrected";
            }else if(trial==1&&k==166)phase="uncertain";
            else if(trial==2&&k==166)phase="lost";
            if(phase){display(phase,trial,&r,n,errors+r.errors);present(1100);}
        }
        unsigned expected=lost?INCOMPLETE:mode==1?TIE:mode==4?other+1:lead+1;
        if(r.decision!=expected||r.seen!=(lost?3U:4U)||r.seen!=r.stops||
           r.missing!=(lost?QSIZE:0)||r.received+r.missing!=DOGS*TICKS||r.duplicates!=1||r.offline)errors++;
        if(mode==0&&r.decision==lead+1&&r.reported==other+1)correct++;
        if(r.decision>=1&&r.decision<=DOGS)led[r.decision-1]++;
        if(r.decision==TIE)unresolved++;
        if(r.decision==INCOMPLETE)incomplete++;
        for(int d=0;d<DOGS;d++){
            if(lost&&(unsigned)d==lead){if(r.onset[d])errors++;continue;}
            int64_t delta=llabs(r.onset[d]-(BASE+begin[d]*STEP));
            if(delta>worst)worst=delta;
            if(delta>r.bound[d])errors++;
        }
        errors+=r.errors;received+=r.received;missing+=r.missing;dup+=r.duplicates;
        starts+=r.seen;stops+=r.stops;
        if((trial+1)%40==0)display("load",trial+1,&r,0,errors);
    }
    end_guest();bark_free(&engine);
    qsort(times,COUNT,sizeof(double),cmp_time);
    for(unsigned d=0;d<DOGS;d++)if(by_dog[d]!=30||led[d]!=30)errors++;
    int ok=!errors&&cuts==120&&back==120&&withheld==120&&restored==10000&&
        starts==760&&stops==760&&received==235000&&missing==5000&&dup==200&&
        correct==40&&unresolved==40&&incomplete==40&&times[COUNT-1]>0;
    printf("{\"kind\":\"result\",\"project\":\"hush\",\"pass\":%s,\"trials\":%d,\"frames\":%d,\"slots\":240000,\"received\":%u,\"missing\":%u,\"restored\":%u,\"replays\":%u,\"offline\":%u,\"rejoined\":%u,\"withheld\":%u,\"corrected\":%u,\"uncertain\":%u,\"incomplete\":%u,\"starts\":%u,\"stops\":%u,\"offline_by_collar\":[%u,%u,%u,%u],\"first_by_collar\":[%u,%u,%u,%u],\"max_error_us\":%" PRId64 ",\"errors\":%u,\"budget_us\":20000,\"over_budget\":%u,\"p50_us\":%.3f,\"p95_us\":%.3f,\"p99_us\":%.3f,\"max_us\":%.3f}\n",
        ok?"true":"false",TRIALS,COUNT,received,missing,restored,dup,cuts,back,withheld,correct,unresolved,incomplete,starts,stops,by_dog[0],by_dog[1],by_dog[2],by_dog[3],led[0],led[1],led[2],led[3],worst,errors,missed,times[29999],times[56999],times[59399],times[59999]);
    return ok?0:1;
}
