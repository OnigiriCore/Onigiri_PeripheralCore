#include <stdint.h>
#include <assert.h>
#include <stdio.h>
enum { LANES=16, NBYTES=2048 };
static unsigned count[16], bad_stops, false_starts, peak;
static uint8_t message(unsigned lane,unsigned index) {
    uint32_t x=0x9e3779b9u*(index+1)+0x1b873593u*lane;
    x ^= x>>16; x *= 0x85ebca6bu; x ^= x>>13;
    return (uint8_t)x;
}
static void consume(unsigned lane,uint8_t value) {
    assert(count[lane]<2048);
    assert(value==message(lane,count[lane]));
    count[lane]++;
}
#include "lanes.h"
static void feed(Receiver *rx,uint16_t word){
    LaneEvent e=sample(rx,word,consume);
    false_starts+=__builtin_popcount(e.glitches);
    bad_stops+=__builtin_popcount(e.framing);
    unsigned n=(unsigned)__builtin_popcount(e.completed);
    if(n>peak) peak=n;
}
/* Independent continuous-time senders at rational rates. Offsets in 1/100 tick. */
static unsigned level(unsigned lane, unsigned tick, unsigned mode) {
    int delta= mode==0 ? (int)(lane*400u/15u)-200 : (mode==1 ? 0 : (mode==2 ? -200 : 200));
    unsigned offset= mode==1 ? 0 : (lane*317u+51u)%800u;
    if(tick*100u < offset) return 1;
    uint64_t elapsed=tick*100u-offset;
    /* Nominal 8x and actual FP / 104 at 96 MHz. Ratio 625/624. */
#ifdef DIV104
    elapsed=elapsed*624u;
    const unsigned extra=625;
#else
    const unsigned extra=1;
#endif
    unsigned bit=(unsigned)(elapsed*(unsigned)(10000+delta)/(UINT64_C(8000000)*divisor(lane)*extra));
    if(bit>=10u*NBYTES) return 1;
    if(bit%10u==0) return 0;
    if(bit%10u==9) return 1;
    return (message(lane,bit/10u)>>(bit%10u-1u))&1u;
}
int main(void) {
    for(unsigned mode=0;mode<4;mode++){
        Receiver rx={.prev=0xffff};
        for(unsigned j=0;j<LANES;j++) count[j]=0;
        for(unsigned n=0;n<82u*NBYTES*LARGEST+100u;n++){
            uint16_t word=0;
            for(unsigned j=0;j<LANES;j++) word|=(uint16_t)(level(j,n,mode)<<j);
            feed(&rx,word);
        }
        for(unsigned j=0;j<LANES;j++) assert(count[j]==NBYTES);
        assert(rx.busy==0 && false_starts==0 && bad_stops==0);
    }
    if(GROUPS==1) assert(peak==16);
    Receiver rx={.prev=0xffff};
    feed(&rx,0xfffe);
    for(unsigned t=0;t<100;t++) feed(&rx,0xffff);
    assert(rx.busy==0 && false_starts==1 && bad_stops==0);
    for(unsigned t=0;t<80*divisor(1);t++) feed(&rx,0xfffd);
    for(unsigned t=0;t<100;t++) feed(&rx,0xffff);
    assert(rx.busy==0 && false_starts==1 && bad_stops==1);
    printf("12   %d baud groups, 4 cases x %d bytes exact, %u completions/tick peak, false start and bad stop detected, state %zu B\n",
           GROUPS,LANES*NBYTES,peak,sizeof(rx));
    return 0;
}
