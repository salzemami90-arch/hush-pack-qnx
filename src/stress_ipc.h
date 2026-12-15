/* In-guest transport. Define Frame, Result and process_frame() before including. */
#ifndef __QNXNTO__
#error The stress worker requires QNX Neutrino.
#endif
#include <sys/neutrino.h>
#include <sys/syspage.h>
#include <sys/utsname.h>
#include <pthread.h>
#include <unistd.h>
#include <stdlib.h>
#include <time.h>
#include <errno.h>
#include <string.h>
#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
static int channel,connection;
static pthread_t thread;
static double cycles_per_us;
static void fail(const char *reason){
    printf("{\"kind\":\"failure\",\"reason\":\"%s\",\"errno\":%d}\n",reason,errno);
    exit(2);
}
static void *run_monitor(void *unused){
    (void)unused;
    for(;;){
        union {Frame frame; struct _pulse pulse;} buffer;
        int rcvid=MsgReceive(channel,&buffer,sizeof buffer,NULL);
        if(rcvid<0){if(errno==EINTR)continue;fail("MsgReceive");}
        if(!rcvid)continue;
        if(buffer.frame.stop){
            if(MsgReply(rcvid,0,NULL,0)<0) fail("stop reply");
            break;
        }
        Result answer={0};
        process_frame(&buffer.frame,&answer);
        if(MsgReply(rcvid,0,&answer,sizeof answer)<0)fail("MsgReply");
    }
    return NULL;
}
static void init_guest(const char *project){
    struct utsname u;
    setvbuf(stdout,NULL,_IOLBF,0);
    if(uname(&u)<0 || strcmp(u.sysname,"QNX") || strncmp(u.release,"8.0.",4))fail("guest identity");
    cycles_per_us=(double)SYSPAGE_ENTRY(qtime)->cycles_per_sec/1e6;
    if(cycles_per_us<=0)fail("cycle counter");
    channel=ChannelCreate(_NTO_CHF_PRIVATE);
    if(channel<0)fail("ChannelCreate");
    connection=ConnectAttach(0,0,channel,_NTO_SIDE_CHANNEL,0);
    if(connection<0)fail("ConnectAttach");
    if(pthread_create(&thread,NULL,run_monitor,NULL))fail("pthread_create");
    printf("{\"kind\":\"guest\",\"project\":\"%s\",\"os\":\"%s\",\"release\":\"%s\",\"machine\":\"%s\",\"cycles_per_us\":%.5f,\"ipc\":\"MsgSend/MsgReceive/MsgReply\"}\n",project,u.sysname,u.release,u.machine,cycles_per_us);
}
static double request(Frame *frame,Result *answer){
    uint64_t from=ClockCycles();
    if(MsgSend(connection,frame,sizeof *frame,answer,sizeof *answer)<0)fail("MsgSend");
    return (double)(ClockCycles()-from)/cycles_per_us;
}
static void end_guest(void){
    Frame f={.stop=1};
    if(MsgSend(connection,&f,sizeof f,NULL,0)<0)fail("stop");
    if(pthread_join(thread,NULL))fail("join");
    ConnectDetach(connection);
    ChannelDestroy(channel);
}
/* Time to inspect the first trace. Never part of an IPC measurement. */
static void present(unsigned ms){
    struct timespec duration={(time_t)(ms/1000),(long)(ms%1000)*1000000L};
    while(nanosleep(&duration,&duration)<0 && errno==EINTR){}
}
static int cmp_time(const void *a,const void *b){
    double x=*(const double *)a,y=*(const double *)b;
    return (x>y)-(x<y);
}
