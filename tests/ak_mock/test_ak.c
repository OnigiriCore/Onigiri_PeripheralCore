#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "xc.h"
#include "ak_board.h"
#include "ak_platform.h"
#include "mcu_hal/adc.h"
#include "mcu_hal/capability.h"
#include "mcu_hal/i2c.h"
#include "mcu_hal/spi.h"
#include "mcu_hal/time.h"
#include "mcu_hal/wdt.h"

static mcu_hal_tick_t s_now;

static mcu_hal_tick_t test_now(void)
{
    return s_now++;
}

static void reset_fixture(void)
{
    const mcu_hal_time_source_t source = { test_now, 100u };

    mcu_hal_spi_close(0u);
    mcu_hal_i2c_close(0u);
    mcu_hal_adc_close(0u);
    mcu_hal_time_unbind();
    ak_mock_reset();
    s_now = 0u;
    assert(ak_hal_platform_initialize() == MCU_HAL_OK);
    assert(ak_hal_platform_is_ready());
    assert((LATD & AK_SPI_CS_MASK) != 0u);
    assert(RPINR10bits.SDI1R == AK_SPI_SDI_RP);
    assert(RPINR10bits.SCK1R == AK_SPI_SCK_RP);
    assert(RPOR12bits.RP49R == AK_SPI_SDO_FUNCTION);
    assert(RPOR12bits.RP50R == AK_SPI_SCK_FUNCTION);
    assert(mcu_hal_time_bind(&source) == MCU_HAL_OK);
}

static void test_spi(void)
{
    const uint8_t tx[2] = { 0x12u, 0x34u };
    uint8_t rx[2] = { 0u, 0u };
    mcu_hal_spi_config_t cfg = {
        UINT32_C(1000000), MCU_HAL_SPI_MODE0,
        MCU_HAL_SPI_MSB_FIRST, MCU_HAL_SPI_CS_SOFTWARE,
        AK_SPI_CS, 8u
    };
    mcu_hal_spi_transfer_t xfer = { tx, rx, 2u, 0xFFu };

    reset_fixture();
    SPI1STATbits.SPIRBE = 1u;
    ak_mock_spi_reply = 0xA5u;
    assert(mcu_hal_spi_open(0u, &cfg) == MCU_HAL_OK);
    assert(SPI1BRG == 1u);
    assert(mcu_hal_spi_transfer(0u, &xfer) == MCU_HAL_OK);
    assert(rx[0] == 0xA5u && rx[1] == 0xA5u);
    assert((LATD & AK_SPI_CS_MASK) != 0u);

    SPI1STATbits.SPIRBE = 1u;
    ak_mock_hold_spi_rx = true;
    assert(mcu_hal_spi_transfer(0u, &xfer) == MCU_HAL_ETIMEOUT);
    assert((LATD & AK_SPI_CS_MASK) != 0u);
    mcu_hal_spi_close(0u);

    cfg.cs_owner = MCU_HAL_SPI_CS_EXTERNAL;
    cfg.chip_select = 0u;
    ak_mock_hold_spi_rx = false;
    SPI1STATbits.SPIRBE = 1u;
    LATD &= (uint32_t)~AK_SPI_CS_MASK;
    assert(mcu_hal_spi_open(0u, &cfg) == MCU_HAL_OK);
    assert(mcu_hal_spi_transfer(0u, &xfer) == MCU_HAL_OK);
    assert((LATD & AK_SPI_CS_MASK) == 0u);
    mcu_hal_spi_close(0u);
    assert((LATD & AK_SPI_CS_MASK) == 0u);
}

static void test_i2c(void)
{
    const uint8_t reg = 0x10u;
    uint8_t rx[2] = { 0u, 0u };
    mcu_hal_i2c_config_t cfg = { UINT32_C(100000), 30u };
    mcu_hal_i2c_transfer_t xfer = {
        UINT16_C(0x50), &reg, 1u, rx, 2u
    };

    reset_fixture();
    ak_mock_i2c_rx_data[0] = 0x5Au;
    ak_mock_i2c_rx_data[1] = 0xC3u;
    ak_mock_i2c_rx_length = 2u;
    assert(mcu_hal_i2c_open(0u, &cfg) == MCU_HAL_OK);
    assert(I2C1LBRG == 16u && I2C1HBRG == 16u);
    assert(mcu_hal_i2c_transfer(0u, &xfer) == MCU_HAL_OK);
    assert(rx[0] == 0x5Au && rx[1] == 0xC3u);
    assert(ak_mock_event_count >= 9u);
    assert(ak_mock_events[0] == 2u);
    assert(ak_mock_events[1] == (0x100u | 0xA0u));
    assert(ak_mock_events[2] == (0x100u | 0x10u));
    assert(ak_mock_events[3] == 3u);
    assert(ak_mock_events[4] == (0x100u | 0xA1u));
    assert(ak_mock_events[ak_mock_event_count - 1u] == 7u);

    ak_mock_event_count = 0u;
    ak_mock_i2c_nack_next = true;
    assert(mcu_hal_i2c_transfer(0u, &xfer) == MCU_HAL_ENACK);
    assert(ak_mock_events[ak_mock_event_count - 1u] == 7u);

    ak_mock_event_count = 0u;
    ak_mock_i2c_collision_next = true;
    assert(mcu_hal_i2c_transfer(0u, &xfer) == MCU_HAL_ECOLLISION);
    assert(ak_mock_events[ak_mock_event_count - 1u] == 7u);
}

static void test_adc_and_wdt(void)
{
    uint16_t raw = 0u;
    mcu_hal_adc_config_t cfg = {
        MCU_HAL_ADC_REF_VDD, UINT32_C(3300000), 8u
    };
    mcu_hal_wdt_capability_t cap;

    reset_fixture();
    ak_mock_adc_result = UINT16_C(0x0ABC);
    assert(mcu_hal_adc_open(0u, &cfg) == MCU_HAL_OK);
    assert(mcu_hal_adc_read_raw(0u, 0u, &raw) == MCU_HAL_OK);
    assert(raw == UINT16_C(0x0ABC));

    AD1STATbits.CH0RDY = 0u;
    ak_mock_hold_adc_conversion = true;
    assert(mcu_hal_adc_read_raw(0u, 0u, &raw) == MCU_HAL_ETIMEOUT);

    assert(mcu_hal_wdt_get_capability(&cap) == MCU_HAL_OK);
    assert(!cap.enabled_at_boot && !cap.windowed);
    assert(mcu_hal_wdt_kick() == MCU_HAL_ESTATE);
    WDTCONbits.ON = 1u;
    assert(mcu_hal_wdt_kick() == MCU_HAL_OK);
    assert(ak_mock_wdt_clear_count == 1u);
}

static void test_spi_ready_deadline(void)
{
    uint8_t rx[16] = {0};
    mcu_hal_spi_config_t cfg = {
        UINT32_C(1000000), MCU_HAL_SPI_MODE0, MCU_HAL_SPI_MSB_FIRST,
        MCU_HAL_SPI_CS_SOFTWARE, AK_SPI_CS, 4u
    };
    mcu_hal_spi_transfer_t transfer = {NULL, rx, sizeof(rx), 0xFFu};
    reset_fixture();
    assert(mcu_hal_spi_open(0u, &cfg) == MCU_HAL_OK);
    SPI1STATbits.SPIRBE = 0u;
    assert(mcu_hal_spi_transfer(0u, &transfer) == MCU_HAL_ETIMEOUT);
    assert((LATD & AK_SPI_CS_MASK) != 0u);
    mcu_hal_spi_close(0u);
}

static void test_nack_with_stuck_stop(void)
{
    const uint8_t tx = 1u;
    const mcu_hal_i2c_config_t cfg = {UINT32_C(100000), 30u};
    const mcu_hal_i2c_transfer_t xfer = {UINT16_C(0x50), &tx, 1u, NULL, 0u};
    reset_fixture();
    assert(mcu_hal_i2c_open(0u, &cfg) == MCU_HAL_OK);
    ak_mock_hold_stop = true;
    ak_mock_i2c_nack_next = true;
    assert(mcu_hal_i2c_transfer(0u, &xfer) == MCU_HAL_ENACK);
    assert(I2C1CON1bits.ON == 0u);
    assert(mcu_hal_i2c_transfer(0u, &xfer) == MCU_HAL_ESTATE);
    ak_mock_hold_stop = false;
    I2C1CON1bits.PEN = 0u;
    assert(mcu_hal_i2c_open(0u, &cfg) == MCU_HAL_OK);
    assert(mcu_hal_i2c_transfer(0u, &xfer) == MCU_HAL_OK);
    mcu_hal_i2c_close(0u);
}

static void test_i2c_ready_deadline(void)
{
    const uint8_t tx[16] = {0};
    mcu_hal_i2c_config_t cfg = {UINT32_C(100000), 4u};
    mcu_hal_i2c_transfer_t xfer = {UINT16_C(0x50), tx, sizeof(tx), NULL, 0u};
    reset_fixture();
    assert(mcu_hal_i2c_open(0u, &cfg) == MCU_HAL_OK);
    assert(mcu_hal_i2c_transfer(0u, &xfer) == MCU_HAL_ETIMEOUT);
    assert(ak_mock_event_count < 10u); /* Abort before clocking all payload bytes. */
    mcu_hal_i2c_close(0u);
}

int main(void)
{
    test_spi_ready_deadline();
    test_nack_with_stuck_stop();
    test_i2c_ready_deadline();
    test_spi();
    test_i2c();
    test_adc_and_wdt();
    puts("AK mock behavioral tests: PASS");
    return 0;
}
