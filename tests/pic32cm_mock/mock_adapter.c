#include <xc.h>
#include <stdbool.h>
#include <stdint.h>
#include "mcu_hal/adc.h"
#include "mcu_hal/time.h"

extern sercom_registers_t p32_mock_spi_regs;
extern sercom_registers_t p32_mock_i2c_regs;
extern bool p32_mock_cs_high;
extern bool p32_mock_adc_opened;
extern bool p32_mock_adc_timeout;
extern uint16_t p32_mock_adc_result;

static mcu_hal_status_t mock_adc_open(const mcu_hal_adc_config_t *cfg)
{
    (void)cfg;
    p32_mock_adc_opened = true;
    return MCU_HAL_OK;
}

static mcu_hal_status_t mock_adc_read(uint16_t *raw,
                                      mcu_hal_tick_t timeout_ticks)
{
    mcu_hal_deadline_t deadline;
    mcu_hal_status_t status =
        mcu_hal_deadline_start(&deadline, timeout_ticks);
    if (status != MCU_HAL_OK) {
        return status;
    }
    P32_HAL_TEST_HOOK(6u);
    while (p32_mock_adc_timeout) {
        bool expired = false;
        status = mcu_hal_deadline_expired(&deadline, &expired);
        if (status != MCU_HAL_OK) {
            return status;
        }
        if (expired) {
            return MCU_HAL_ETIMEOUT;
        }
    }
    *raw = p32_mock_adc_result;
    return MCU_HAL_OK;
}

static void mock_adc_close(void)
{
    p32_mock_adc_opened = false;
}

static bool mock_platform_ready(void)
{
    return true;
}

static void mock_cs_set(bool high)
{
    p32_mock_cs_high = high;
}

#define P32_MOCKING 1
#define P32_SPI_REGS (&p32_mock_spi_regs)
#define P32_I2C_REGS (&p32_mock_i2c_regs)
#define P32_SERCOM_CLOCK_HZ UINT32_C(4000000)
#define P32_SPI_CS_TOKEN ((mcu_hal_gpio_t)UINT16_C(0x0300))
#define P32_SPI_CS_SET(high) mock_cs_set(high)
#define P32_PLATFORM_READY() mock_platform_ready()
#define P32_SPI_MODE_MASTER SERCOM_SPI_CTRLA_MODE_SPI_MASTER
#define P32_SPI_DOPO SERCOM_SPI_CTRLA_DOPO_PAD0
#define P32_SPI_DIPO SERCOM_SPI_CTRLA_DIPO_PAD2
#define P32_SPI_CPOL_LOW SERCOM_SPI_CTRLA_CPOL_IDLE_LOW
#define P32_SPI_CPOL_HIGH SERCOM_SPI_CTRLA_CPOL_IDLE_HIGH
#define P32_SPI_CHSIZE_8 SERCOM_SPI_CTRLB_CHSIZE_8_BIT
#define P32_ADC_CHANNEL UINT8_C(0)
#define P32_ADC_OPEN(cfg) mock_adc_open(cfg)
#define P32_ADC_READ(raw, timeout) mock_adc_read(raw, timeout)
#define P32_ADC_CLOSE() mock_adc_close()

#include "../../targets/pic32cm_common/pic32cm_sercom_hal.inc"
