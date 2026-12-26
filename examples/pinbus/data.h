/* Wire formats shared between host tests and the isolated logic fixture. */
#ifndef PINBUS_DATA_H
#define PINBUS_DATA_H
#include <stdint.h>
enum { LANES = 16, WORDS = 16, SYMBOLS = 256, ROWS = 4096 };

static inline void transpose16(const uint16_t x[LANES], uint32_t y[16])
{
    for (unsigned t = 0; t < 16; ++t) {
        uint32_t v = 0;
        for (unsigned i = 0; i < LANES; ++i)
            v |= (((uint32_t)x[i] >> (15 - t)) & 1u) << i;
        y[t] = v;
    }
}

/* First word walks the lines. Successive words have lane-specific counters. */
static inline uint16_t test_word(unsigned lane, unsigned word)
{
    if (word == 0) return (uint16_t)(1u << lane);
    return (uint16_t)((lane * 4051u + 1u) ^ ((word * (2u*lane + 1u)) * 257u));
}

static inline void prepare(uint32_t out[SYMBOLS], uint32_t mask)
{
    for (unsigned i = 0; i < WORDS; ++i) {
        uint16_t src[LANES];
        for (unsigned lane = 0; lane < LANES; ++lane)
            src[lane] = test_word(lane, i);
        transpose16(src, out + i*16);
        for (unsigned t = 0; t < 16; ++t)
            out[i*16+t] &= mask;
    }
}

/* Only next state and four output bits are writable. No addresses in table data. */
static inline int valid_table(volatile const uint32_t table[ROWS])
{
    for (unsigned i = 0; i < ROWS; ++i)
        if (table[i] & ~UINT32_C(0xffc3)) return 0;
    return 1;
}
#endif
