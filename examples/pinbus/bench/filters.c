#include "filters.h"
#include "coeff.h"
int align_scan(scan_store *s,const uint16_t *raw,int64_t *early,int64_t *late){
    if(!s || !raw || !early || !late || early==late || s->index>=TAPS || s->count>TAPS) return -1;
    for(unsigned ch=0;ch<CHANNELS;ch++) if(raw[ch]>4095) { s->count=0; return -1; }
    unsigned n=s->index;
    for(unsigned ch=0;ch<CHANNELS;ch++) s->x[ch][n]=(int16_t)raw[ch];
    s->index=(n+1)%TAPS;
    if(s->count<TAPS) ++s->count;
    if(s->count<TAPS) return 0;
    for(unsigned ch=0;ch<CHANNELS;ch++){
        int64_t a=0,b=0;
        unsigned k=n;
        for(unsigned j=0;j<TAPS;j++){
            int32_t v=s->x[ch][k];
            a+=(int64_t)v*early_q[ch][j];
            b+=(int64_t)v*late_q[ch][j];
            k=(k?k:TAPS)-1;
        }
        early[ch]=a; late[ch]=b;
    }
    return 1;
}
int serial_begin(serial_op *s,unsigned bits,int32_t p,int32_t q,int32_t bias,int lsb_first){
    if(!s) return -1;
    s->left=0;
    if(lsb_first!=1 || !bits || bits>32) return -1;
    s->carry=bias; s->p=p; s->q=q; s->left=bits;
    return 0;
}
int serial_bit(serial_op *s,unsigned a,unsigned x){
    if(!s || !s->left || a>1 || x>1) { if(s) s->left=0; return -1; }
    int64_t z=s->carry+(a?s->p:0)+(x?s->q:0);
    int bit=(int)((uint64_t)z&1);
    s->carry=(z-bit)/2;
    s->left--;
    return bit;
}
