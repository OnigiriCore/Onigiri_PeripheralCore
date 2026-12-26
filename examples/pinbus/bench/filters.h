#ifndef PINBUS_FILTERS_H
#define PINBUS_FILTERS_H
#include <stdint.h>
enum { CHANNELS=8, TAPS=12 };
typedef struct { int16_t x[CHANNELS][TAPS]; unsigned count, index; } scan_store;
/* Q16 results retain guard bits. Clip only at the consumer, if required. */
int align_scan(scan_store *,const uint16_t *raw,int64_t *early,int64_t *late);
typedef struct { int64_t carry; int32_t p,q; unsigned left; } serial_op;
int serial_begin(serial_op *s,unsigned bits,int32_t p,int32_t q,int32_t bias,int lsb_first);
int serial_bit(serial_op *s,unsigned a,unsigned x);
#endif
