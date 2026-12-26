#include "data.h"
#include <assert.h>
#include <stdio.h>

static uint32_t table[ROWS];

static void check_words(void)
{
    uint32_t out[SYMBOLS];
    const unsigned masks[] = {0x03ff, 0x0fff, 0xffff};
    for (unsigned m = 0; m < 3; ++m) {
        unsigned mask = masks[m];
        prepare(out,mask);
        for (unsigned t = 0; t < SYMBOLS; ++t) {
            unsigned lane = 0;
            assert((out[t] & ~mask) == 0);
            for (unsigned b = 0; b < 16; ++b) {
                if (!(mask & (1u<<b))) continue;
                unsigned expected = test_word(lane++,t/16) >> (15-t%16);
                assert(((out[t] >> b) & 1) == (expected & 1));
            }
        }
    }
    prepare(out,0xffff);
    for (unsigned w = 0; w < WORDS; ++w) {
        for (unsigned lane = 0; lane < LANES; ++lane) {
            unsigned seen = 0;
            for (unsigned t = 0; t < 16; ++t) {
                uint32_t symbol = out[16*w+t];
                assert((symbol >> 16) == 0);
                seen = (seen << 1) | ((symbol >> lane) & 1);
            }
            assert(seen == test_word(lane,w));
        }
    }
    for (unsigned i = 0; i < 256; ++i) {
        uint16_t x[16] = {0};
        x[i/16] = (uint16_t)(1u << (i%16));
        transpose16(x,out);
        for (unsigned j = 0; j < 16; ++j)
            assert(out[j] == (j == 15-i%16 ? 1u << (i/16) : 0u));
    }
}

static void check_table(const char *name, unsigned second)
{
    FILE *f = fopen(name, "rb");
    assert(f);
    for (unsigned i = 0; i < ROWS; ++i) {
        uint8_t row[4];
        assert(fread(row,1,4,f) == 4);
        table[i] = row[0] | ((uint32_t)row[1] << 8) |
                   ((uint32_t)row[2] << 16) | ((uint32_t)row[3] << 24);
    }
    assert(fgetc(f) == EOF && !ferror(f));
    assert(!fclose(f));
    assert(valid_table(table));
    for (unsigned raw = 0; raw <= 0xffff; ++raw) {
        unsigned state = (raw >> 6) & 255, inputs = (raw >> 2) & 15;
        unsigned expected = state;
        if (second) expected ^= inputs;
        else if (inputs & 4) expected = 0;
        else if ((inputs & 3) == 1) expected = (state+1) & 255;
        else if ((inputs & 3) == 2) expected = (state+255) & 255;
        const unsigned base = 0x8000;
        const unsigned addr = (raw & (0x3ffc | base)) | base;
        assert(addr == base + (state*16 + inputs)*4);
        uint32_t word = table[(addr-base)/4];
        assert((word >> 6 & 255) == expected);
        assert(((word & 3) | (word >> 12 & 12)) == (expected & 15));
    }
    for (unsigned bit = 0; bit < 32; ++bit) {
        if (0xffc3u & (1u << bit)) continue;
        table[ROWS-1] |= 1u << bit;
        assert(!valid_table(table));
        table[ROWS-1] ^= 1u << bit;
    }
}

int main(int argc, char **argv)
{
    assert(argc == 3);
    check_words();
    check_table(argv[1],0);
    check_table(argv[2],1);
    puts("256 basis bits + 9728 routed burst bits + 2 x 65536 port patterns matched");
    return 0;
}
