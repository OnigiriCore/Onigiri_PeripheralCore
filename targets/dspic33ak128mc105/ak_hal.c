#include <xc.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "ak_board.h"
#include "ak_platform.h"
#include "mcu_hal/adc.h"
#include "mcu_hal/capability.h"
#include "mcu_hal/gpio.h"
#include "mcu_hal/i2c.h"
#include "mcu_hal/spi.h"
#include "mcu_hal/time.h"
#include "mcu_hal/wdt.h"

#ifndef AK_HAL_TEST_HOOK
#define AK_HAL_TEST_HOOK(event) ((void)(event))
#endif

typedef enum {
    AK_HOOK_SPI_WRITE = 1,
    AK_HOOK_I2C_START,
    AK_HOOK_I2C_RESTART,
    AK_HOOK_I2C_WRITE,
    AK_HOOK_I2C_READ,
    AK_HOOK_I2C_ACK,
    AK_HOOK_I2C_STOP,
    AK_HOOK_ADC_POWER,
    AK_HOOK_ADC_TRIGGER
} ak_hook_event_t;

static mcu_hal_spi_config_t s_spi_cfg;
static bool s_spi_open;
static bool s_spi_busy;
static mcu_hal_i2c_config_t s_i2c_cfg;
static bool s_i2c_open;
static bool s_i2c_busy;
static mcu_hal_adc_config_t s_adc_cfg;
static bool s_adc_open;
static bool s_adc_busy;
static mcu_hal_capability_t s_capability = {
    .gpio_binding_count = 0u,
    .spi_count = 1u,
    .i2c_count = 1u,
    .adc_count = 1u,
    .spi_dma = false,
    .i2c_repeated_start = true,
    .monotonic_time = false,
    .time_resolution_us = 0u,
};

const mcu_hal_capability_t *mcu_hal_capabilities(void)
{
    s_capability.monotonic_time = mcu_hal_time_is_bound();
    s_capability.time_resolution_us = mcu_hal_time_resolution_us();
    return &s_capability;
}

static mcu_hal_status_t ak_deadline_poll(
    const mcu_hal_deadline_t *deadline)
{
    bool expired = false;
    const mcu_hal_status_t status =
        mcu_hal_deadline_expired(deadline, &expired);
    if (status != MCU_HAL_OK) {
        return status;
    }
    return expired ? MCU_HAL_ETIMEOUT : MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_gpio_configure(mcu_hal_gpio_t pin,
                                         const mcu_hal_gpio_config_t *cfg)
{
    (void)pin;
    return cfg == NULL ? MCU_HAL_EINVAL : MCU_HAL_ENOTSUP;
}

mcu_hal_status_t mcu_hal_gpio_write(mcu_hal_gpio_t pin, bool level)
{
    (void)pin;
    (void)level;
    return MCU_HAL_ENOTSUP;
}

mcu_hal_status_t mcu_hal_gpio_read(mcu_hal_gpio_t pin, bool *level)
{
    (void)pin;
    return level == NULL ? MCU_HAL_EINVAL : MCU_HAL_ENOTSUP;
}

mcu_hal_status_t mcu_hal_spi_open(uint8_t bus,
                                   const mcu_hal_spi_config_t *cfg)
{
    uint32_t denominator;
    uint32_t divider;

    if (bus != 0u || cfg == NULL || cfg->frequency_hz == 0u ||
        cfg->mode > MCU_HAL_SPI_MODE3 ||
        cfg->bit_order > MCU_HAL_SPI_LSB_FIRST ||
        cfg->cs_owner > MCU_HAL_SPI_CS_EXTERNAL) {
        return MCU_HAL_EINVAL;
    }
    if (!ak_hal_platform_is_ready() || !mcu_hal_time_is_bound()) {
        return MCU_HAL_ESTATE;
    }
    if (!mcu_hal_timeout_is_valid(cfg->timeout_ticks)) {
        return MCU_HAL_EINVAL;
    }
    if (s_spi_open) {
        return MCU_HAL_EBUSY;
    }
    if (cfg->cs_owner == MCU_HAL_SPI_CS_HARDWARE) {
        return MCU_HAL_ENOTSUP;
    }
    if (cfg->cs_owner == MCU_HAL_SPI_CS_SOFTWARE &&
        cfg->chip_select != AK_SPI_CS) {
        return MCU_HAL_EINVAL;
    }
    if (cfg->bit_order != MCU_HAL_SPI_MSB_FIRST) {
        return MCU_HAL_ENOTSUP;
    }
    if (cfg->frequency_hz > AK_FCY_HZ / 2u) {
        return MCU_HAL_ERANGE;
    }

    denominator = 2u * cfg->frequency_hz;
    divider = (AK_FCY_HZ + denominator - 1u) / denominator;
    if (divider == 0u || divider > UINT32_C(8192)) {
        return MCU_HAL_ERANGE;
    }

    SPI1CON1bits.ON = 0u;
    SPI1CON1 = 0u;
    SPI1CON2 = 0u;
    SPI1STAT = 0u;
    SPI1BRG = divider - 1u;
    SPI1CON1bits.MSTEN = 1u;
    SPI1CON1bits.MODE16 = 0u;
    SPI1CON1bits.MODE32 = 0u;
    SPI1CON1bits.MCLKEN = 0u;
    SPI1CON1bits.CKP =
        (cfg->mode == MCU_HAL_SPI_MODE2 ||
         cfg->mode == MCU_HAL_SPI_MODE3) ? 1u : 0u;
    SPI1CON1bits.CKE =
        (cfg->mode == MCU_HAL_SPI_MODE0 ||
         cfg->mode == MCU_HAL_SPI_MODE2) ? 1u : 0u;
    SPI1CON1bits.ENHBUF = 1u;
    SPI1STATbits.SPIROV = 0u;
    if (cfg->cs_owner == MCU_HAL_SPI_CS_SOFTWARE) {
        ak_hal_spi_cs_set(true);
    }
    SPI1CON1bits.ON = 1u;

    s_spi_cfg = *cfg;
    s_spi_busy = false;
    s_spi_open = true;
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_spi_transfer(uint8_t bus,
                                       const mcu_hal_spi_transfer_t *xfer)
{
    size_t index;
    mcu_hal_deadline_t deadline;
    mcu_hal_status_t status;

    if (bus != 0u || xfer == NULL || xfer->length == 0u) {
        return MCU_HAL_EINVAL;
    }
    if (!s_spi_open) {
        return MCU_HAL_ESTATE;
    }
    if (s_spi_busy) {
        return MCU_HAL_EBUSY;
    }

    status = mcu_hal_deadline_start(&deadline, s_spi_cfg.timeout_ticks);
    if (status != MCU_HAL_OK) {
        return status;
    }

    s_spi_busy = true;
    if (s_spi_cfg.cs_owner == MCU_HAL_SPI_CS_SOFTWARE) {
        ak_hal_spi_cs_set(false);
    }
    SPI1STATbits.SPIROV = 0u;

    for (index = 0u; index < xfer->length; ++index) {
        const uint8_t transmitted =
            xfer->tx == NULL ? xfer->fill_byte : xfer->tx[index];
        uint32_t received;

        /* Even an immediately ready FIFO consumes the whole-operation budget. */
        status = ak_deadline_poll(&deadline);
        if (status != MCU_HAL_OK) {
            goto done;
        }

        while (SPI1STATbits.SPITBF != 0u) {
            status = ak_deadline_poll(&deadline);
            if (status != MCU_HAL_OK) {
                goto done;
            }
        }
        SPI1BUF = transmitted;
        AK_HAL_TEST_HOOK(AK_HOOK_SPI_WRITE);
        while (SPI1STATbits.SPIRBE != 0u) {
            status = ak_deadline_poll(&deadline);
            if (status != MCU_HAL_OK) {
                goto done;
            }
        }
        if (SPI1STATbits.SPIROV != 0u) {
            status = MCU_HAL_EIO;
            goto done;
        }
        received = SPI1BUF;
        if (xfer->rx != NULL) {
            xfer->rx[index] = (uint8_t)received;
        }
    }
    status = ak_deadline_poll(&deadline);

done:
    if (status != MCU_HAL_OK) {
        SPI1CON1bits.ON = 0u;
        s_spi_open = false;
    }
    if (s_spi_cfg.cs_owner == MCU_HAL_SPI_CS_SOFTWARE) {
        ak_hal_spi_cs_set(true);
    }
    s_spi_busy = false;
    return status;
}

void mcu_hal_spi_close(uint8_t bus)
{
    if (bus == 0u && !s_spi_busy) {
        if (s_spi_cfg.cs_owner == MCU_HAL_SPI_CS_SOFTWARE) {
            ak_hal_spi_cs_set(true);
        }
        SPI1CON1bits.ON = 0u;
        s_spi_open = false;
    }
}

static mcu_hal_status_t ak_i2c_error(void)
{
    if (I2C1STAT1bits.BCL != 0u) {
        return MCU_HAL_ECOLLISION;
    }
    if (I2C1STAT1bits.IWCOL != 0u) {
        return MCU_HAL_ECOLLISION;
    }
    if (I2C1STAT1bits.I2COV != 0u) {
        return MCU_HAL_EIO;
    }
    if (I2C1STAT2bits.ERR != 0u) {
        return MCU_HAL_EIO;
    }
    return MCU_HAL_OK;
}

static mcu_hal_status_t ak_i2c_poll(
    const mcu_hal_deadline_t *deadline)
{
    const mcu_hal_status_t status = ak_i2c_error();
    return status == MCU_HAL_OK ? ak_deadline_poll(deadline) : status;
}

static void ak_i2c_apply_profile(void)
{
    I2C1CON1bits.ON = 0u;
    I2C1CON1 = 0u;
    I2C1CON2 = 0u;
    I2C1STAT1 = 0u;
    I2C1STAT2 = 0u;
    I2C1LBRG = UINT32_C(16);
    I2C1HBRG = UINT32_C(16);
    I2C1CON1bits.ON = 1u;
}

static mcu_hal_status_t ak_i2c_start(
    const mcu_hal_deadline_t *deadline,
    bool repeated)
{
    mcu_hal_status_t status;

    if (repeated) {
        I2C1CON1bits.RSEN = 1u;
        AK_HAL_TEST_HOOK(AK_HOOK_I2C_RESTART);
        while (I2C1CON1bits.RSEN != 0u) {
            status = ak_i2c_poll(deadline);
            if (status != MCU_HAL_OK) {
                return status;
            }
        }
    } else {
        I2C1CON1bits.SEN = 1u;
        AK_HAL_TEST_HOOK(AK_HOOK_I2C_START);
        while (I2C1CON1bits.SEN != 0u) {
            status = ak_i2c_poll(deadline);
            if (status != MCU_HAL_OK) {
                return status;
            }
        }
    }
    return ak_i2c_poll(deadline);
}

static mcu_hal_status_t ak_i2c_send(
    uint8_t byte,
    const mcu_hal_deadline_t *deadline)
{
    mcu_hal_status_t status;

    I2C1STAT1bits.IWCOL = 0u;
    I2C1TRN = byte;
    AK_HAL_TEST_HOOK(AK_HOOK_I2C_WRITE);
    for (;;) {
        if (I2C1STAT1bits.TBF == 0u) {
            if (I2C1STAT1bits.TRSTAT == 0u) {
                break;
            }
        }
        status = ak_i2c_poll(deadline);
        if (status != MCU_HAL_OK) {
            return status;
        }
    }
    status = ak_i2c_poll(deadline);
    if (status != MCU_HAL_OK) {
        return status;
    }
    return I2C1STAT1bits.ACKSTAT != 0u ?
           MCU_HAL_ENACK : MCU_HAL_OK;
}

static mcu_hal_status_t ak_i2c_receive(
    uint8_t *byte,
    bool last,
    const mcu_hal_deadline_t *deadline)
{
    mcu_hal_status_t status;

    I2C1CON1bits.RCEN = 1u;
    AK_HAL_TEST_HOOK(AK_HOOK_I2C_READ);
    while (I2C1STAT1bits.RBF == 0u) {
        status = ak_i2c_poll(deadline);
        if (status != MCU_HAL_OK) {
            return status;
        }
    }
    *byte = (uint8_t)I2C1RCV;
    I2C1CON1bits.ACKDT = last ? 1u : 0u;
    I2C1CON1bits.ACKEN = 1u;
    AK_HAL_TEST_HOOK(AK_HOOK_I2C_ACK);
    while (I2C1CON1bits.ACKEN != 0u) {
        status = ak_i2c_poll(deadline);
        if (status != MCU_HAL_OK) {
            return status;
        }
    }
    return ak_i2c_poll(deadline);
}

static mcu_hal_status_t ak_i2c_stop(
    const mcu_hal_deadline_t *deadline)
{
    mcu_hal_status_t status;

    I2C1CON1bits.PEN = 1u;
    AK_HAL_TEST_HOOK(AK_HOOK_I2C_STOP);
    while (I2C1CON1bits.PEN != 0u) {
        status = ak_i2c_poll(deadline);
        if (status != MCU_HAL_OK) {
            return status;
        }
    }
    return ak_i2c_poll(deadline);
}

static mcu_hal_status_t ak_i2c_abort(
    mcu_hal_status_t cause,
    const mcu_hal_deadline_t *deadline)
{
    if (I2C1CON1bits.ON != 0u) {
        const mcu_hal_status_t stop_status = ak_i2c_stop(deadline);
        /* A latched collision can survive STOP. Only a still-pending STOP
         * prevents profile reuse. Keep the original transaction error. */
        if (stop_status != MCU_HAL_OK) {
            if (I2C1CON1bits.PEN != 0u) {
                I2C1CON1bits.ON = 0u;
                s_i2c_open = false;
                s_i2c_busy = false;
                return cause;
            }
        }
    }
    ak_i2c_apply_profile();
    s_i2c_busy = false;
    return cause;
}

mcu_hal_status_t mcu_hal_i2c_open(uint8_t bus,
                                   const mcu_hal_i2c_config_t *cfg)
{
    if (bus != 0u || cfg == NULL || cfg->frequency_hz == 0u) {
        return MCU_HAL_EINVAL;
    }
    if (!ak_hal_platform_is_ready() || !mcu_hal_time_is_bound()) {
        return MCU_HAL_ESTATE;
    }
    if (!mcu_hal_timeout_is_valid(cfg->timeout_ticks)) {
        return MCU_HAL_EINVAL;
    }
    if (s_i2c_open) {
        return MCU_HAL_EBUSY;
    }
    if (cfg->frequency_hz != UINT32_C(100000)) {
        return MCU_HAL_ENOTSUP;
    }

    s_i2c_cfg = *cfg;
    ak_i2c_apply_profile();
    s_i2c_busy = false;
    s_i2c_open = true;
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_i2c_transfer(uint8_t bus,
                                       const mcu_hal_i2c_transfer_t *xfer)
{
    size_t index;
    mcu_hal_deadline_t deadline;
    mcu_hal_status_t status;

    if (bus != 0u || xfer == NULL ||
        (xfer->write_length == 0u && xfer->read_length == 0u)) {
        return MCU_HAL_EINVAL;
    }
    if (!s_i2c_open) {
        return MCU_HAL_ESTATE;
    }
    if (s_i2c_busy) {
        return MCU_HAL_EBUSY;
    }
    if (xfer->address < UINT16_C(0x08) ||
        xfer->address > UINT16_C(0x77)) {
        return MCU_HAL_EINVAL;
    }
    if ((xfer->write_length != 0u && xfer->write_data == NULL) ||
        (xfer->read_length != 0u && xfer->read_data == NULL)) {
        return MCU_HAL_EINVAL;
    }

    status = mcu_hal_deadline_start(&deadline, s_i2c_cfg.timeout_ticks);
    if (status != MCU_HAL_OK) {
        return status;
    }
    s_i2c_busy = true;
    I2C1STAT1bits.BCL = 0u;
    I2C1STAT1bits.IWCOL = 0u;
    I2C1STAT1bits.I2COV = 0u;

    status = ak_i2c_start(&deadline, false);
    if (status != MCU_HAL_OK) {
        return ak_i2c_abort(status, &deadline);
    }

    if (xfer->write_length != 0u) {
        status = ak_i2c_send((uint8_t)(xfer->address << 1u), &deadline);
        if (status != MCU_HAL_OK) {
            return ak_i2c_abort(status, &deadline);
        }
        for (index = 0u; index < xfer->write_length; ++index) {
            status = ak_i2c_send(xfer->write_data[index], &deadline);
            if (status != MCU_HAL_OK) {
                return ak_i2c_abort(status, &deadline);
            }
        }
    }

    if (xfer->read_length != 0u) {
        if (xfer->write_length != 0u) {
            status = ak_i2c_start(&deadline, true);
            if (status != MCU_HAL_OK) {
                return ak_i2c_abort(status, &deadline);
            }
        }
        status = ak_i2c_send(
            (uint8_t)((xfer->address << 1u) | 1u), &deadline);
        if (status != MCU_HAL_OK) {
            return ak_i2c_abort(status, &deadline);
        }
        for (index = 0u; index < xfer->read_length; ++index) {
            status = ak_i2c_receive(
                &xfer->read_data[index],
                index + 1u == xfer->read_length,
                &deadline);
            if (status != MCU_HAL_OK) {
                return ak_i2c_abort(status, &deadline);
            }
        }
    }

    status = ak_i2c_stop(&deadline);
    if (status != MCU_HAL_OK) {
        return ak_i2c_abort(status, &deadline);
    }
    s_i2c_busy = false;
    return status;
}

void mcu_hal_i2c_close(uint8_t bus)
{
    if (bus == 0u && !s_i2c_busy) {
        I2C1CON1bits.ON = 0u;
        s_i2c_open = false;
    }
}

mcu_hal_status_t mcu_hal_adc_open(uint8_t instance,
                                   const mcu_hal_adc_config_t *cfg)
{
    mcu_hal_deadline_t deadline;
    mcu_hal_status_t status;

    if (instance != 0u || cfg == NULL || cfg->reference_uv == 0u) {
        return MCU_HAL_EINVAL;
    }
    if (!ak_hal_platform_is_ready() || !mcu_hal_time_is_bound()) {
        return MCU_HAL_ESTATE;
    }
    if (!mcu_hal_timeout_is_valid(cfg->timeout_ticks)) {
        return MCU_HAL_EINVAL;
    }
    if (s_adc_open) {
        return MCU_HAL_EBUSY;
    }
    if (cfg->reference != MCU_HAL_ADC_REF_VDD) {
        return MCU_HAL_ENOTSUP;
    }

    status = mcu_hal_deadline_start(&deadline, cfg->timeout_ticks);
    if (status != MCU_HAL_OK) {
        return status;
    }

    AD1CON = 0u;
    AD1CH0CON = 0u;
    AD1CH0CONbits.TRG1SRC = 1u;
    AD1CH0CONbits.SAMC = 7u;
    AD1CH0CONbits.PINSEL = 0u;
    AD1CH0CONbits.LEFT = 0u;
    AD1CONbits.ON = 1u;
    AK_HAL_TEST_HOOK(AK_HOOK_ADC_POWER);
    while (AD1CONbits.ADRDY == 0u) {
        status = ak_deadline_poll(&deadline);
        if (status != MCU_HAL_OK) {
            AD1CONbits.ON = 0u;
            return status;
        }
    }

    s_adc_cfg = *cfg;
    s_adc_busy = false;
    s_adc_open = true;
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_adc_read_raw(uint8_t instance,
                                       uint8_t channel,
                                       uint16_t *raw)
{
    mcu_hal_deadline_t deadline;
    mcu_hal_status_t status;

    if (instance != 0u || raw == NULL || channel != AK_ADC_CHANNEL) {
        return MCU_HAL_EINVAL;
    }
    if (!s_adc_open) {
        return MCU_HAL_ESTATE;
    }
    if (s_adc_busy) {
        return MCU_HAL_EBUSY;
    }

    status = mcu_hal_deadline_start(&deadline, s_adc_cfg.timeout_ticks);
    if (status != MCU_HAL_OK) {
        return status;
    }

    s_adc_busy = true;
    AD1SWTRGbits.CH0TRG = 1u;
    AK_HAL_TEST_HOOK(AK_HOOK_ADC_TRIGGER);
    while (AD1STATbits.CH0RDY == 0u) {
        status = ak_deadline_poll(&deadline);
        if (status != MCU_HAL_OK) {
            s_adc_busy = false;
            return status;
        }
    }
    *raw = (uint16_t)(AD1CH0DATA & UINT32_C(0x0FFF));
    s_adc_busy = false;
    return MCU_HAL_OK;
}

void mcu_hal_adc_close(uint8_t instance)
{
    if (instance == 0u && !s_adc_busy) {
        AD1CONbits.ON = 0u;
        s_adc_open = false;
    }
}

mcu_hal_status_t mcu_hal_wdt_get_capability(
    mcu_hal_wdt_capability_t *cap)
{
    if (cap == NULL) {
        return MCU_HAL_EINVAL;
    }
    cap->enabled_at_boot = false;
    cap->nominal_timeout_us = 0u;
    cap->windowed = false;
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_wdt_kick(void)
{
    if (WDTCONbits.ON == 0u) {
        return MCU_HAL_ESTATE;
    }
    __builtin_clrwdt();
    return MCU_HAL_OK;
}
