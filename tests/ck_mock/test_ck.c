#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "xc.h"
#include "ck_board.h"
#include "ck_platform.h"
#include "mcu_hal/adc.h"
#include "mcu_hal/capability.h"
#include "mcu_hal/gpio.h"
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
    ck_mock_reset();
    s_now = 0u;
    assert(ck_hal_platform_initialize() == MCU_HAL_OK);
    assert(ck_hal_platform_is_ready());
    assert((LATD & CK_SPI_CS_MASK) != 0u);
    assert((TRISD & CK_SPI_CS_MASK) == 0u);
    assert(mcu_hal_time_bind(&source) == MCU_HAL_OK);
}

static void test_capability_and_gpio(void)
{
    bool level = false;
    mcu_hal_gpio_config_t cfg = {
        MCU_HAL_GPIO_OUTPUT, MCU_HAL_GPIO_PUSH_PULL, false, false, false
    };
    const mcu_hal_capability_t *cap;

    reset_fixture();
    cap = mcu_hal_capabilities();
    assert(cap->gpio_binding_count == 1u);
    assert(cap->spi_count == 1u && cap->i2c_count == 1u && cap->adc_count == 1u);
    assert(cap->pwm_count == 1u && cap->pwm_center_aligned && cap->pwm_safe_stop);
    assert(cap->monotonic_time && cap->time_resolution_us == 100u);
    assert(mcu_hal_gpio_configure(CK_GPIO_STATUS, &cfg) == MCU_HAL_OK);
    assert((TRISD & CK_GPIO_STATUS_MASK) == 0u);
    assert(mcu_hal_gpio_write(CK_GPIO_STATUS, true) == MCU_HAL_OK);
    assert((LATD & CK_GPIO_STATUS_MASK) != 0u);
    PORTD |= CK_GPIO_STATUS_MASK;
    assert(mcu_hal_gpio_read(CK_GPIO_STATUS, &level) == MCU_HAL_OK && level);
    assert(mcu_hal_gpio_configure(0u, &cfg) == MCU_HAL_ENOTSUP);
}

static void test_spi_success_and_timeout(void)
{
    const uint8_t tx[] = { 0x12u, 0x34u };
    uint8_t rx[2] = { 0u, 0u };
    mcu_hal_spi_config_t cfg = {
        UINT32_C(1000000), MCU_HAL_SPI_MODE0, MCU_HAL_SPI_MSB_FIRST,
        MCU_HAL_SPI_CS_SOFTWARE, CK_GPIO_SPI_CS, 5u
    };
    mcu_hal_spi_transfer_t xfer = { tx, rx, 2u, 0xFFu };

    reset_fixture();
    ck_mock_spi_reply = 0xA5u;
    SPI1STATLbits.SPIRBE = 1u;
    assert(mcu_hal_spi_open(0u, &cfg) == MCU_HAL_OK);
    assert(SPI1BRGL == 1u);
    assert(mcu_hal_spi_transfer(0u, &xfer) == MCU_HAL_OK);
    assert(rx[0] == 0xA5u && rx[1] == 0xA5u);
    assert((LATD & CK_SPI_CS_MASK) != 0u);

    ck_mock_hold_spi_rx = true;
    SPI1STATLbits.SPIRBE = 1u;
    assert(mcu_hal_spi_transfer(0u, &xfer) == MCU_HAL_ETIMEOUT);
    assert((LATD & CK_SPI_CS_MASK) != 0u);
    mcu_hal_spi_close(0u);

    cfg.cs_owner = MCU_HAL_SPI_CS_EXTERNAL;
    cfg.chip_select = 0u;
    ck_mock_hold_spi_rx = false;
    SPI1STATLbits.SPIRBE = 1u;
    LATD &= (uint16_t)~CK_SPI_CS_MASK;
    assert(mcu_hal_spi_open(0u, &cfg) == MCU_HAL_OK);
    assert(mcu_hal_spi_transfer(0u, &xfer) == MCU_HAL_OK);
    assert((LATD & CK_SPI_CS_MASK) == 0u);
    mcu_hal_spi_close(0u);
    assert((LATD & CK_SPI_CS_MASK) == 0u);
}

static void test_i2c_combined_and_errors(void)
{
    const uint8_t reg = 0x10u;
    uint8_t rx[2] = { 0u, 0u };
    mcu_hal_i2c_config_t cfg = { UINT32_C(400000), 20u };
    mcu_hal_i2c_transfer_t xfer = {
        UINT16_C(0x50), &reg, 1u, rx, 2u
    };

    reset_fixture();
    ck_mock_i2c_rx_data[0] = 0x5Au;
    ck_mock_i2c_rx_data[1] = 0xC3u;
    ck_mock_i2c_rx_length = 2u;
    assert(mcu_hal_i2c_open(0u, &cfg) == MCU_HAL_OK);
    assert(I2C1BRG == 9u);
    assert(mcu_hal_i2c_transfer(0u, &xfer) == MCU_HAL_OK);
    assert(rx[0] == 0x5Au && rx[1] == 0xC3u);
    assert(ck_mock_i2c_event_count >= 9u);
    assert(ck_mock_i2c_events[0] == 2u);
    assert(ck_mock_i2c_events[1] == (0x100u | 0xA0u));
    assert(ck_mock_i2c_events[2] == (0x100u | 0x10u));
    assert(ck_mock_i2c_events[3] == 3u);
    assert(ck_mock_i2c_events[4] == (0x100u | 0xA1u));
    assert(ck_mock_i2c_events[ck_mock_i2c_event_count - 1u] == 7u);

    ck_mock_i2c_event_count = 0u;
    ck_mock_i2c_nack_next = true;
    assert(mcu_hal_i2c_transfer(0u, &xfer) == MCU_HAL_ENACK);
    assert(ck_mock_i2c_events[ck_mock_i2c_event_count - 1u] == 7u);

    ck_mock_i2c_event_count = 0u;
    ck_mock_i2c_collision_next = true;
    assert(mcu_hal_i2c_transfer(0u, &xfer) == MCU_HAL_ECOLLISION);
    assert(ck_mock_i2c_events[ck_mock_i2c_event_count - 1u] == 7u);
}

static void test_adc_and_wdt(void)
{
    uint16_t raw = 0u;
    mcu_hal_adc_config_t cfg = {
        MCU_HAL_ADC_REF_VDD, UINT32_C(3300000), 10u
    };
    mcu_hal_wdt_capability_t wdt;

    reset_fixture();
    ck_mock_adc_result = UINT16_C(0x0ABC);
    assert(mcu_hal_adc_open(0u, &cfg) == MCU_HAL_OK);
    assert(mcu_hal_adc_read_raw(0u, 0u, &raw) == MCU_HAL_OK);
    assert(raw == UINT16_C(0x0ABC));

    ADSTATLbits.AN0RDY = 0u;
    ck_mock_hold_adc_conversion = true;
    assert(mcu_hal_adc_read_raw(0u, 0u, &raw) == MCU_HAL_ETIMEOUT);

    assert(mcu_hal_wdt_get_capability(&wdt) == MCU_HAL_OK);
    assert(!wdt.enabled_at_boot && !wdt.windowed && wdt.nominal_timeout_us == 0u);
    assert(mcu_hal_wdt_kick() == MCU_HAL_ESTATE);
    WDTCONLbits.ON = 1u;
    assert(mcu_hal_wdt_kick() == MCU_HAL_OK);
    assert(WDTCONH == CK_WDT_CLEAR_KEY);
}

static void test_spi_ready_deadline(void)
{
    uint8_t rx[16] = {0};
    mcu_hal_spi_config_t cfg = {
        UINT32_C(1000000), MCU_HAL_SPI_MODE0, MCU_HAL_SPI_MSB_FIRST,
        MCU_HAL_SPI_CS_SOFTWARE, CK_GPIO_SPI_CS, 4u
    };
    mcu_hal_spi_transfer_t transfer = {NULL, rx, sizeof(rx), 0xFFu};
    reset_fixture();
    assert(mcu_hal_spi_open(0u, &cfg) == MCU_HAL_OK);
    SPI1STATLbits.SPIRBE = 0u;
    assert(mcu_hal_spi_transfer(0u, &transfer) == MCU_HAL_ETIMEOUT);
    assert((LATD & CK_SPI_CS_MASK) != 0u);
    mcu_hal_spi_close(0u);
}

static void test_i2c_ready_deadline(void)
{
    const uint8_t tx[16] = {0};
    mcu_hal_i2c_config_t cfg = {UINT32_C(400000), 4u};
    mcu_hal_i2c_transfer_t xfer = {UINT16_C(0x50), tx, sizeof(tx), NULL, 0u};
    reset_fixture();
    assert(mcu_hal_i2c_open(0u, &cfg) == MCU_HAL_OK);
    assert(mcu_hal_i2c_transfer(0u, &xfer) == MCU_HAL_ETIMEOUT);
    assert(ck_mock_i2c_event_count < 10u); /* Abort before clocking all payload bytes. */
    mcu_hal_i2c_close(0u);
}

int main(void)
{
    test_spi_ready_deadline();
    test_i2c_ready_deadline();
    test_capability_and_gpio();
    test_spi_success_and_timeout();
    test_i2c_combined_and_errors();
    test_adc_and_wdt();
    puts("CK mock behavioral tests: PASS");
    return 0;
}
