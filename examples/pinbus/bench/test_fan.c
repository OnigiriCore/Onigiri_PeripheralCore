#include "fanout.h"
#include <assert.h>
#include <stdio.h>
static uint32_t t;
static unsigned armed, fail_at, error_type, transfers;
static int cs(unsigned i,int low){
    if(low){assert(!armed);armed=i+1;}
    else {assert(armed==i+1);armed=0;}
    return i==fail_at && error_type==1 && low;
}
static uint32_t ticks(void){return t++;}
static int transfer(unsigned bus,uint8_t tx,uint8_t *rx,uint32_t s,uint32_t d){
    assert(t-s<=d && armed && bus==(armed-1)%4);
    ++transfers;
    *rx=tx;
    if(armed-1==fail_at){
        if(error_type==2) return 1;
        if(error_type==3) *rx^=1;
        if(error_type==4) t+=d;
    }
    return 0;
}
int main(void){
    scanner io={cs,transfer,ticks};
    uint8_t echo[MAX_CHIP];
    for(unsigned n=4;n<=MAX_CHIP;n++){
        t=UINT32_MAX-10;
        error_type=0; transfers=0;
        assert(!walk(&io,n,300,echo) && !armed && transfers==n);
        for(error_type=1;error_type<=4;error_type++) for(fail_at=0;fail_at<n;fail_at++)
            assert(walk(&io,n,300,echo)<0 && !armed);
    }

    uint64_t ids[32];
    for(unsigned n=1;n<=32;n++){
        ids[n-1]=n;
        assert(check_pids(ids,n,n)==0);
        assert(check_pids(ids,n-1,n)==-1);
    }
    ids[31]=1;
    assert(check_pids(ids,32,32)==-3);
    ids[31]=0;
    assert(check_pids(ids,32,32)==-2);
    puts("SPI software CS, deadline/wrap, fault cleanup and I3C PID validation passed");
}
