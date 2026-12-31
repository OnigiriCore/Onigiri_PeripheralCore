#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "xc.h"
#include "mcu_hal/adc.h"
#include "mcu_hal/capability.h"
#include "mcu_hal/i2c.h"
#include "mcu_hal/spi.h"
#include "mcu_hal/time.h"
#include "mcu_hal/wdt.h"

extern sercom_registers_t p32_mock_spi_regs;
extern sercom_registers_t p32_mock_i2c_regs;
extern bool p32_mock_cs_high;
extern bool p32_mock_hold_spi_rx;
extern uint8_t p32_mock_spi_reply;
extern bool p32_mock_i2c_nack_next;
extern bool p32_mock_hold_stop_sync;
extern bool p32_mock_i2c_collision_next;
extern uint8_t p32_mock_i2c_rx_data[16];
extern size_t p32_mock_i2c_rx_length;
extern size_t p32_mock_i2c_rx_index;
extern unsigned p32_mock_events[64];
extern size_t p32_mock_event_count;
extern bool p32_mock_adc_opened;
extern bool p32_mock_adc_timeout;
extern uint16_t p32_mock_adc_result;
void p32_mock_reset(void);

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
    p32_mock_reset();
    s_now = 0u;
    assert(mcu_hal_time_bind(&source) == MCU_HAL_OK);
}

static void test_capabilities(void)
{
    const mcu_hal_capability_t *cap;
    mcu_hal_wdt_capability_t wdt;

    reset_fixture();
    cap = mcu_hal_capabilities();
    assert(cap->gpio_binding_count == 0u);
    assert(cap->spi_count == 1u);
    assert(cap->i2c_count == 1u);
    assert(cap->adc_count == 1u);
    assert(cap->i2c_repeated_start);
    assert(cap->monotonic_time);
    assert(cap->time_resolution_us == 100u);
    assert(mcu_hal_wdt_get_capability(&wdt) == MCU_HAL_OK);
    assert(!wdt.enabled_at_boot && !wdt.windowed);
    assert(mcu_hal_wdt_kick() == MCU_HAL_ESTATE);
}

static void test_spi(void)
{
    const uint8_t tx[2] = { 0x12u, 0x34u };
    uint8_t rx[2] = { 0u, 0u };
    mcu_hal_spi_config_t cfg = {
        UINT32_C(1000000), MCU_HAL_SPI_MODE0,
        MCU_HAL_SPI_MSB_FIRST, MCU_HAL_SPI_CS_SOFTWARE,
        (mcu_hal_gpio_t)UINT16_C(0x0300), 8u
    };
    mcu_hal_spi_transfer_t xfer = { tx, rx, 2u, 0xFFu };

    reset_fixture();
    p32_mock_spi_reply = 0xA5u;
    assert(mcu_hal_spi_open(0u, &cfg) == MCU_HAL_OK);
    assert(p32_mock_spi_regs.SPI.SERCOM_BAUD == 1u);
    p32_mock_spi_regs.SPI.SERCOM_INTFLAG |= SERCOM_SPI_INTFLAG_DRE_Msk;
    assert(p32_mock_cs_high);
    assert(mcu_hal_spi_transfer(0u, &xfer) == MCU_HAL_OK);
    assert(rx[0] == 0xA5u && rx[1] == 0xA5u);
    assert(p32_mock_cs_high);

    p32_mock_spi_regs.SPI.SERCOM_INTFLAG =
        SERCOM_SPI_INTFLAG_DRE_Msk;
    p32_mock_hold_spi_rx = true;
    assert(mcu_hal_spi_transfer(0u, &xfer) == MCU_HAL_ETIMEOUT);
    assert(p32_mock_cs_high);
    mcu_hal_spi_close(0u);

    cfg.cs_owner = MCU_HAL_SPI_CS_EXTERNAL;
    cfg.chip_select = 0u;
    p32_mock_hold_spi_rx = false;
    p32_mock_cs_high = false;
    assert(mcu_hal_spi_open(0u, &cfg) == MCU_HAL_OK);
    p32_mock_spi_regs.SPI.SERCOM_INTFLAG =
        SERCOM_SPI_INTFLAG_DRE_Msk | SERCOM_SPI_INTFLAG_TXC_Msk;
    assert(mcu_hal_spi_transfer(0u, &xfer) == MCU_HAL_OK);
    assert(!p32_mock_cs_high);
    mcu_hal_spi_close(0u);
    assert(!p32_mock_cs_high);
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
    p32_mock_i2c_rx_data[0] = 0x5Au;
    p32_mock_i2c_rx_data[1] = 0xC3u;
    p32_mock_i2c_rx_length = 2u;
    assert(mcu_hal_i2c_open(0u, &cfg) == MCU_HAL_OK);
    assert(p32_mock_i2c_regs.I2CM.SERCOM_BAUD == 15u);
    assert(mcu_hal_i2c_transfer(0u, &xfer) == MCU_HAL_OK);
    assert(rx[0] == 0x5Au && rx[1] == 0xC3u);
    assert(p32_mock_event_count >= 6u);
    assert(p32_mock_events[0] == (0x100u | 0xA0u));
    assert(p32_mock_events[1] == (0x200u | 0x10u));
    assert(p32_mock_events[2] == (0x100u | 0xA1u));
    assert(p32_mock_events[p32_mock_event_count - 1u] == 0x400u);

    p32_mock_event_count = 0u;
    p32_mock_i2c_nack_next = true;
    assert(mcu_hal_i2c_transfer(0u, &xfer) == MCU_HAL_ENACK);
    assert(p32_mock_events[p32_mock_event_count - 1u] == 0x400u);

    p32_mock_event_count = 0u;
    p32_mock_i2c_collision_next = true;
    assert(mcu_hal_i2c_transfer(0u, &xfer) == MCU_HAL_ECOLLISION);
    assert(p32_mock_events[p32_mock_event_count - 1u] == 0x400u);
}

static void test_nack_with_stop_sync_timeout(void)
{
    const uint8_t reg = 0x10u;
    const mcu_hal_i2c_config_t cfg = { UINT32_C(100000), 30u };
    const mcu_hal_i2c_transfer_t xfer = { UINT16_C(0x50), &reg, 1u, NULL, 0u };
    reset_fixture();
    assert(mcu_hal_i2c_open(0u, &cfg) == MCU_HAL_OK);
    p32_mock_i2c_nack_next = true;
    p32_mock_hold_stop_sync = true;
    assert(mcu_hal_i2c_transfer(0u, &xfer) == MCU_HAL_ENACK);
    assert((p32_mock_i2c_regs.I2CM.SERCOM_CTRLA & SERCOM_I2CM_CTRLA_ENABLE_Msk) == 0u);
    assert(mcu_hal_i2c_transfer(0u, &xfer) == MCU_HAL_ESTATE);
    p32_mock_hold_stop_sync = false;
    p32_mock_i2c_regs.I2CM.SERCOM_SYNCBUSY = 0u;
    assert(mcu_hal_i2c_open(0u, &cfg) == MCU_HAL_OK);
    assert(mcu_hal_i2c_transfer(0u, &xfer) == MCU_HAL_OK);
    mcu_hal_i2c_close(0u);
}

static void test_adc(void)
{
    uint16_t raw = 0u;
    mcu_hal_adc_config_t cfg = {
        MCU_HAL_ADC_REF_VDD, UINT32_C(3300000), 6u
    };

    reset_fixture();
    p32_mock_adc_result = UINT16_C(0x0ABC);
    assert(mcu_hal_adc_open(0u, &cfg) == MCU_HAL_OK);
    assert(p32_mock_adc_opened);
    assert(mcu_hal_adc_read_raw(0u, 0u, &raw) == MCU_HAL_OK);
    assert(raw == UINT16_C(0x0ABC));

    p32_mock_adc_timeout = true;
    assert(mcu_hal_adc_read_raw(0u, 0u, &raw) == MCU_HAL_ETIMEOUT);
    mcu_hal_adc_close(0u);
    assert(!p32_mock_adc_opened);
}

static void test_spi_ready_deadline(void)
{
    uint8_t rx[16] = {0};
    mcu_hal_spi_config_t cfg = {
        UINT32_C(1000000), MCU_HAL_SPI_MODE0, MCU_HAL_SPI_MSB_FIRST,
        MCU_HAL_SPI_CS_SOFTWARE, UINT16_C(0x0300), 4u
    };
    mcu_hal_spi_transfer_t transfer = {NULL, rx, sizeof(rx), 0xFFu};
    reset_fixture();
    assert(mcu_hal_spi_open(0u, &cfg) == MCU_HAL_OK);
    p32_mock_spi_regs.SPI.SERCOM_INTFLAG = SERCOM_SPI_INTFLAG_DRE_Msk | SERCOM_SPI_INTFLAG_RXC_Msk | SERCOM_SPI_INTFLAG_TXC_Msk;
    assert(mcu_hal_spi_transfer(0u, &transfer) == MCU_HAL_ETIMEOUT);
    assert(p32_mock_cs_high);
    mcu_hal_spi_close(0u);
}

int main(void)
{
    test_spi_ready_deadline();
    test_capabilities();
    test_spi();
    test_i2c();
    test_nack_with_stop_sync_timeout();
    test_adc();
    puts("PIC32CM shared behavioral tests: PASS");
    return 0;
}
