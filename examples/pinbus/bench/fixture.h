#ifndef PINBUS_FIXTURE_H
#define PINBUS_FIXTURE_H
#include <stdint.h>
static inline unsigned check_bytes(volatile const uint16_t *n,volatile uint8_t buf[16][256]){
    for(unsigned l=0;l<16;l++){
        if(n[l]!=16) return 0x10000u+l;
        for(unsigned j=0;j<16;j++)
            if(buf[l][j]!=(uint8_t)((l*29+j*71)^0xa5)) return 0x20000u+l*256+j;
    }
    return 0;
}
static inline unsigned check_words24(unsigned n,volatile const uint32_t *buf){
    if(n!=32) return 0x30000u+n;
    for(unsigned i=0;i<32;i++){
        uint32_t a=(i+1)*123457u,x=(i+19)*654321u;
        if(buf[i]!=((3u*a-7u*x+17u)&0xffffffu)) return 0x40000u+i;
    }
    return 0;
}
#endif
