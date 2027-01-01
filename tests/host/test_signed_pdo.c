#include <assert.h>
#include "../../src/core/lan9253_esc.c"

/* The decoder is pure. Any SPI transaction is a test failure. */
mcu_hal_status_t mcu_hal_spi_transfer(uint8_t bus, const mcu_hal_spi_transfer_t *xfer)
{
    (void)bus;
    (void)xfer;
    assert(0);
    return MCU_HAL_EIO;
}

int main(void)
{
    for (int32_t expected = -32768; expected <= 32767; ++expected) {
        const uint16_t u = (uint16_t)expected;
        const uint8_t payload[2] = {(uint8_t)u, (uint8_t)(u >> 8)};
        assert(load_i16(payload) == expected);
    }
    return 0;
}
