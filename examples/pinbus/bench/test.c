#include "motion.h"
#include "filters.h"
#include <limits.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void test_motion(void){
    uint8_t f[PAYLOAD],g[PAYLOAD];
    int32_t x[AXES*POINTS]={0},out[POINTS];
    player p={.axis=31,.seq=UINT32_MAX,.due=200};
    assert(pack_block(f,p.seq,x)==0);
    assert(offer(&p,f,sizeof f,0)==OK);
    assert(offer(&p,f,sizeof f,199)==DUP);
    assert(offer(&p,f,sizeof f,200)==TIME);
    assert(advance(&p,199,out)==TIME && !p.fault);
    assert(advance(&p,200,out)==0 && p.seq==0);
    assert(offer(&p,f,sizeof f,201)==BAD);
    for(unsigned i=0;i<POINTS;i++) x[i*AXES+31]=1000;
    assert(!pack_block(g,0,x));
    assert(offer(&p,g,sizeof g,202)==RANGE);
    assert(advance(&p,300,out)==LOST && p.fault);
    assert(offer(&p,g,sizeof g,301)==BAD);
    p=(player){.axis=31,.due=20};
    assert(offer(&p,g,sizeof g,2)==0);
    memset(x,0,sizeof x);
    assert(pack_block(f,0,x)==0);
    assert(offer(&p,f,sizeof f,3)==CONFLICT && p.fault);
    assert(advance(&p,20,out)==BAD);
    p=(player){.due=10};
    assert(offer(&p,f,sizeof f,9)==OK && advance(&p,11,out)==LOST);
    for(unsigned i=0;i<PAYLOAD;i++) assert(unpack_axis(out,0,0,f,i)==BAD);
    assert(unpack_axis(out,0,32,f,PAYLOAD)==BAD);
    f[60]|=0xc0;
    assert(unpack_axis(out,0,0,f,sizeof f)==BAD);
    f[60]&=63;
    f[24]|=7;
    assert(unpack_axis(out,0,0,f,sizeof f)==RANGE);
    f[24]&=248;
    memset(f+20,255,3); f[23]=127;
    assert(unpack_axis(out,0,0,f,sizeof f)==RANGE);
    x[0]=INT32_MAX; x[32]=INT32_MIN;
    assert(pack_block(f,0,x)==RANGE && memcmp(f,"OB09",4));
    for(int d=-3;d<=3;d++){
        for(int j=0;j<POINTS;j++) x[j*AXES]=d*j*(j-1)/2;
        assert(pack_block(f,0,x)==OK && unpack_axis(out,0,0,f,sizeof f)==OK);
        for(int j=0;j<POINTS;j++) assert(out[j]==x[j*AXES]);
    }
    puts("09 sequence wrap, boundary, loss, conflicting duplicate, late, lengths, range and overflow checks passed");
}
static void test_serial(void){
    serial_op s;
    assert(serial_begin(&s,24,1,0,0,0)<0 && serial_bit(&s,1,0)<0);
    assert(serial_begin(&s,33,1,2,3,1)<0);
    for(int p=-4;p<4;p++) for(int q=-4;q<4;q++)
    for(int a=0;a<16;a++) for(int x=0;x<16;x++) for(int b=0;b<16;b++){
        unsigned v=0;
        assert(!serial_begin(&s,4,p,q,b,1));
        for(unsigned j=0;j<4;j++) v|=(unsigned)serial_bit(&s,(a>>j)&1,(x>>j)&1)<<j;
        assert(v==((unsigned)(a*p+x*q+b)&15u));
        assert(serial_bit(&s,1,1)<0);
    }
    assert(!serial_begin(&s,32,INT32_MIN,INT32_MAX,INT32_MIN,1));
    for(int i=0;i<32;i++) assert(serial_bit(&s,1,1)>=0);
    assert(!serial_begin(&s,8,1,2,0,1) && serial_bit(&s,2,1)<0 && !s.left);
    puts("04 exhaustive 262144 affine words and invalid format checks passed");
}
static void test_scan(void){
    scan_store s={0}; int64_t a[8],b[8]; uint16_t raw[8];
    for(unsigned i=0;i<8;i++) raw[i]=(i&1)?4095:0;
    for(int j=0;j<32;j++){
        assert(align_scan(&s,raw,a,b)==(j>=11));
        if(j>=11) for(unsigned i=0;i<8;i++) assert(a[i]==raw[i]*65536LL && a[i]==b[i]);
    }
    raw[3]=4096; assert(align_scan(&s,raw,a,b)==-1 && s.count==0);
    raw[3]=0; assert(align_scan(&s,raw,a,b)==0);
    puts("11 DC extremes, warm-up and bad conversion recovery passed");
}
int main(void){test_motion();test_serial();test_scan();return 0;}
