#ifndef PB_FANOUT_H
#define PB_FANOUT_H
#include <stdint.h>
enum { SPIS=4, MAX_CHIP=128 };
/* Synchronous probe with a single timer budget per run. Hardware operations
 * are supplied by the exact-target file or a hostile register model. */
typedef struct {
    int (*select)(unsigned index,int low);
    int (*transfer)(unsigned bus,uint8_t tx,uint8_t *rx,uint32_t start,uint32_t budget);
    uint32_t (*now)(void);
} scanner;
static inline int walk(const scanner *io,unsigned count,uint32_t budget,volatile uint8_t *rx){
    if(!io || !io->select || !io->transfer || !io->now || !rx ||
       count<SPIS || count>MAX_CHIP || !budget || budget>INT32_MAX) return -1;
    uint32_t start=io->now();
    for(unsigned i=0;i<count;i++){
        if(io->now()-start>=budget) return -2;
        int rc=io->select(i,1);
        uint8_t b=0;
        if(!rc) rc=io->transfer(i%SPIS,(uint8_t)(i^0xa5),&b,start,budget);
        int restored=io->select(i,0);
        if(rc || restored) return -3;
        if(io->now()-start>=budget) return -2;
        if(b!=(uint8_t)(i^0xa5)) return -4;
        rx[i]=b;
    }
    return 0;
}

/* I3C discovery result validation. The platform performs bus transactions.
 * The host supplies 48-bit provisional IDs and the discovered device count. */
static inline int check_pids(const uint64_t *ids,unsigned discovered,unsigned expected){
    if(!ids || !expected || expected!=discovered) return -1;
    for(unsigned i=0;i<discovered;i++){
        if(!ids[i] || ids[i]>=0xffffffffffffULL) return -2;
        for(unsigned j=0;j<i;j++) if(ids[j]==ids[i]) return -3;
    }
    return 0;
}
#endif
