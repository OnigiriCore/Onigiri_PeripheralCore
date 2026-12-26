#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "fixture.h"
#include "filters.h"
static uint8_t buf[16][256];
static uint16_t n[16],framing,glitches;
static void consume(unsigned lane,uint8_t byte){
    assert(n[lane]<256);
    buf[lane][n[lane]++]=byte;
}
#include "lanes.h"
int main(int argc,char **argv){
    assert(argc==3);
    for(unsigned mode=0;mode<2;mode++){
        FILE *f=fopen(argv[1+mode],"rb");
        assert(f);
        uint16_t w[16384]; unsigned runs=0;
        while(fread(w,sizeof w,1,f)==1){
            if(!mode){
                Receiver rx={.prev=0xffff};
                memset(n,0,sizeof n);
                for(unsigned j=0;j<16384;j++) { LaneEvent e=sample(&rx,w[j],consume); framing|=e.framing; glitches|=e.glitches; }
                assert(!rx.busy && !framing && !glitches && !check_bytes(n,buf));
            } else {
                serial_op s={0};
                uint32_t y[32]={0}; unsigned count=0;
                for(unsigned j=1;j<16384;j++) if((w[j]&4) && !(w[j-1]&4)){
                    if(w[j]&8) assert(!s.left && !serial_begin(&s,24,3,-7,17,1));
                    assert(count<32 && s.left);
                    int b=serial_bit(&s,w[j]&1,(w[j]>>1)&1);
                    y[count]|=(uint32_t)b<<(23-s.left);
                    if(!s.left) ++count;
                }
                assert(!s.left && !check_words24(count,y));
            }
            runs++;
        }
        assert(feof(f) && runs==58); fclose(f);
    }
    printf("04/12 fixture serial and %d baud group(s), 58 trigger delays each matched\n",GROUPS);
}
