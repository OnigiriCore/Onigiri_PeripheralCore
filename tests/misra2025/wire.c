/* Isolated white-box test. Link with section GC, without a second driver copy. */
#include <assert.h>
#include "../../src/core/lan9253_esc.c"

int main(void)
{
    for (int32_t expected = -32768; expected <= 32767; ++expected) {
        const uint16_t u = (uint16_t)expected;
        const uint8_t payload[2] = {(uint8_t)u, (uint8_t)(u >> 8)};
        assert(load_i16(payload) == expected);
    }
    return 0;
}
