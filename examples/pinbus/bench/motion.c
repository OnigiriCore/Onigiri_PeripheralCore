#include "motion.h"
#include <string.h>

static void put32(uint8_t *p,uint32_t v){
    for(unsigned i=0;i<4;i++) p[i]=(uint8_t)(v>>(8*i));
}
static uint32_t get32(const uint8_t *p){
    uint32_t v=0;
    for(unsigned i=0;i<4;i++) v|=(uint32_t)p[i]<<(8*i);
    return v;
}
static int32_t signed_word(const uint8_t *p){
    uint32_t v=get32(p);
    return v<=INT32_MAX ? (int32_t)v : -1-(int32_t)~v;
}
static int64_t delta(int32_t a,int32_t b,int32_t c){
    return (int64_t)a-2*(int64_t)b+c;
}
int pack_block(uint8_t *out,uint32_t seq,const int32_t *x){
    if(!out || !x) return BAD;
    memset(out,0,PAYLOAD);
    uint64_t sample=(uint64_t)seq*POINTS;
    put32(out+4,seq); put32(out+8,(uint32_t)sample); put32(out+12,(uint32_t)(sample>>32));
    for(unsigned k=0;k<AXES;k++){
        uint8_t *q=out+16+STRIDE*k;
        put32(q,(uint32_t)x[k]); put32(q+4,(uint32_t)x[k+AXES]);
        for(unsigned j=2;j<POINTS;j++){
            unsigned i=j*AXES+k, bit=(j-2)*3, off=8+bit/8;
            int64_t d=delta(x[i-2*AXES],x[i-AXES],x[i]);
            if(d < -3 || d > 3) return RANGE;
            unsigned code=(unsigned)(d+3)<<(bit%8);
            q[off]|=(uint8_t)code;
            if(bit%8>5) q[off+1]|=(uint8_t)(code>>8);
        }
    }
    memcpy(out,"OB09",4);
    return OK;
}
int unpack_axis(int32_t *out,uint32_t seq,unsigned axis,const uint8_t *src,unsigned len){
    if(!out || !src || len!=PAYLOAD || axis>=AXES || memcmp(src,"OB09",4) ||
       get32(src+4)!=seq || ((uint64_t)get32(src+12)<<32 | get32(src+8))!=(uint64_t)seq*POINTS)
        return BAD;
    const uint8_t *q=src+16+STRIDE*axis;
    if(q[44]&0xc0) return BAD;
    out[0]=signed_word(q); out[1]=signed_word(q+4);
    for(unsigned j=2;j<POINTS;j++){
        unsigned bit=(j-2)*3, off=8+bit/8;
        unsigned v=q[off];
        if(bit%8>5) v|=(unsigned)q[off+1]<<8;
        int d=(int)((v>>(bit%8))&7)-3;
        int64_t y=2*(int64_t)out[j-1]-out[j-2]+d;
        if(d==4 || y<INT32_MIN || y>INT32_MAX) return RANGE;
        out[j]=(int32_t)y;
    }
    return OK;
}
int offer(player *p,const uint8_t *pkt,unsigned len,uint64_t now){
    if(!p || p->fault) return BAD;
    if(now>=p->due) return TIME;
    int32_t temp[POINTS];
    int rc=unpack_axis(temp,p->seq,p->axis,pkt,len);
    if(rc!=OK) return rc;
    if(p->valid){
        if(!memcmp(p->values,temp,sizeof temp)) return DUP;
        p->fault=1;
        return CONFLICT;
    }
    if(p->have_history){
        int64_t d=delta(p->history[0],p->history[1],temp[0]);
        int64_t e=delta(p->history[1],temp[0],temp[1]);
        if(d < -3 || d > 3 || e < -3 || e > 3) return RANGE;
    }
    memcpy(p->values,temp,sizeof temp);
    p->valid=1;
    return OK;
}
int advance(player *p,uint64_t tick,int32_t *command){
    if(!p || !command || p->fault) return BAD;
    if(tick<p->due) return TIME;
    if(!p->valid || tick!=p->due || tick>UINT64_MAX-POINTS){
        p->fault=1;
        return LOST;
    }
    memcpy(command,p->values,sizeof p->values);
    p->history[0]=p->values[POINTS-2]; p->history[1]=p->values[POINTS-1];
    p->have_history=1; p->valid=0; p->seq++; p->due+=POINTS;
    return OK;
}
