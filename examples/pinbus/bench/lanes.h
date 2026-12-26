#ifndef PB_LANES_H
#define PB_LANES_H
/* Receive 16 asynchronous 8N1 streams at one or four nominal baud rates.
   One parallel word at 8 x the maximum baud. Masks schedule start checks and stops. */
#include <stdint.h>

#ifdef MIXED
/* Four ports of each speed, non-contiguous GPIO masks. */
enum { R=512, LARGEST=6, GROUPS=4 };
static const uint16_t groups[GROUPS]={0x1111,0x2222,0x4444,0x8888};
static const unsigned ratio[GROUPS]={1,2,3,6};
static unsigned divisor(unsigned lane) { return ratio[lane&3]; }
#else
enum { R=128, LARGEST=1, GROUPS=1 };
static unsigned divisor(unsigned lane) { (void)lane; return 1; }
#endif
enum { MASK=R-1 };
typedef struct {
    uint16_t samples[R], starts[R];
    uint16_t prev, busy;
    unsigned pos;
} Receiver;

typedef void (*lane_byte)(unsigned index, uint8_t value);
typedef struct {uint16_t framing, glitches, completed;} LaneEvent;
/* A word is a simultaneous snapshot of all pins. Report events for this sample. */
static inline LaneEvent sample(Receiver *rx, uint16_t in, lane_byte consume) {
    unsigned t=rx->pos;
    rx->samples[t]=in;
    uint16_t glitch=0, stop=0;
    for(unsigned k=0;k<GROUPS;k++){
#ifdef MIXED
        unsigned m=ratio[k];
        uint16_t group=groups[k];
#else
        unsigned m=1;
        uint16_t group=0xffff;
#endif
        unsigned check=(t-4u*m)&MASK;
        uint16_t invalid=rx->starts[check]&in&group;
        glitch|=invalid;
        rx->starts[check]&=(uint16_t)~invalid;
        stop|=rx->starts[(t-76u*m)&MASK]&group;
    }
    uint16_t good=stop&in;
    uint16_t bad=stop&(uint16_t)~in;
    /* A framing error should not be interpreted as a fresh falling edge. */
    uint16_t fresh=rx->prev & (uint16_t)~(in|rx->busy);
    rx->starts[t]=fresh;
    rx->busy=(rx->busy & (uint16_t)~(glitch|stop))|fresh;
    rx->prev=in;
    rx->pos=(t+1)&MASK;
    LaneEvent event={bad,glitch,good};
    /* Only complete bytes need a per-lane operation. */
    while(good){
        unsigned lane=(unsigned)__builtin_ctz((unsigned)good);
        uint8_t value=0;
        for(unsigned i=0;i<8;i++)
            value|=(uint8_t)(((rx->samples[(t-(64u-i*8u)*divisor(lane))&MASK]>>lane)&1u)<<i);
        if(consume) consume(lane,value);
        good&=(uint16_t)(good-1);
    }
    return event;
}

#endif
