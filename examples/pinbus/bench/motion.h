#ifndef PINBUS_MOTION_H
#define PINBUS_MOTION_H
#include <stdint.h>
enum { AXES=32, POINTS=100, PAYLOAD=1456, STRIDE=45 };
enum packet_status { OK=0, DUP=1, BAD=-1, TIME=-2, RANGE=-3, CONFLICT=-4, LOST=-5 };
int pack_block(uint8_t *out,uint32_t seq,const int32_t *interleaved);
int unpack_axis(int32_t *out,uint32_t seq,unsigned axis,const uint8_t *src,unsigned len);
/* Single foreground owner. Time in 20 kHz ticks, monotonic, supplied by application. */
typedef struct {
    uint64_t due;
    uint32_t seq;
    unsigned axis;
    int32_t history[2], values[POINTS];
    uint8_t valid, have_history, fault;
} player;
int offer(player *p,const uint8_t *pkt,unsigned len,uint64_t now);
/* At a boundary, publish all 100 setpoints to the separate active buffer. */
int advance(player *p,uint64_t tick,int32_t *command);
#endif
