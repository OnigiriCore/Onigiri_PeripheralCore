#include <xc.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "ck_board.h"
#include "ck_platform.h"
#include "mcu_hal/adc.h"
#include "mcu_hal/capability.h"
#include "mcu_hal/gpio.h"
#include "mcu_hal/i2c.h"
#include "mcu_hal/spi.h"
#include "mcu_hal/time.h"
#include "mcu_hal/wdt.h"

#ifndef CK_HAL_TEST_HOOK
#define CK_HAL_TEST_HOOK(event) ((void)(event))
#endif

typedef enum {
    CK_HOOK_SPI_WRITE = 1,
    CK_HOOK_I2C_START,
    CK_HOOK_I2C_RESTART,
    CK_HOOK_I2C_WRITE,
    CK_HOOK_I2C_READ,
    CK_HOOK_I2C_ACK,
    CK_HOOK_I2C_STOP,
    CK_HOOK_ADC_POWER,
    CK_HOOK_ADC_TRIGGER
} ck_hal_hook_event_t;

static mcu_hal_spi_config_t s_spi_cfg;
static bool s_spi_open;
static bool s_spi_busy;
static mcu_hal_i2c_config_t s_i2c_cfg;
static uint16_t s_i2c_brg;
static bool s_i2c_open;
static bool s_i2c_busy;
static mcu_hal_adc_config_t s_adc_cfg;
static bool s_adc_open;
static bool s_adc_busy;
static mcu_hal_capability_t s_capability = {
    .gpio_binding_count = 1u,
    .spi_count = 1u,
    .i2c_count = 1u,
    .adc_count = 1u,
    .pwm_count = 1u,
    .spi_dma = false,
    .i2c_repeated_start = true,
    .pwm_center_aligned = true,
    .pwm_atomic_update = true,
    .pwm_safe_stop = true,
    .pwm_complementary = false,
    .pwm_dead_time = false,
    .pwm_fault_input = false,
    .monotonic_time = false,
    .time_resolution_us = 0u
};

const mcu_hal_capability_t *mcu_hal_capabilities(void)
{
    s_capability.monotonic_time = mcu_hal_time_is_bound();
    s_capability.time_resolution_us = mcu_hal_time_resolution_us();
    return &s_capability;
}

static mcu_hal_status_t ck_deadline_poll(const mcu_hal_deadline_t *deadline)
{
    bool expired = false;
    mcu_hal_status_t status;
    if (!ck_hal_platform_is_ready()) return MCU_HAL_ESTATE;
    status = mcu_hal_deadline_expired(deadline, &expired);

    if (status != MCU_HAL_OK) {
        return status;
    }
    return expired ? MCU_HAL_ETIMEOUT : MCU_HAL_OK;
}

static mcu_hal_gpio_config_t s_status_gpio_config;
static bool s_status_gpio_configured;

mcu_hal_status_t mcu_hal_gpio_configure(mcu_hal_gpio_t pin,
                                         const mcu_hal_gpio_config_t *cfg)
{
    if (cfg == NULL) { return MCU_HAL_EINVAL; }
    if (pin != CK_GPIO_STATUS) { return MCU_HAL_ENOTSUP; }
    if (cfg->analog || cfg->pull_up || cfg->drive != MCU_HAL_GPIO_PUSH_PULL) {
        return MCU_HAL_ENOTSUP;
    }
    if (cfg->initial_level) { LATD |= CK_GPIO_STATUS_MASK; }
    else { LATD &= (uint16_t)~CK_GPIO_STATUS_MASK; }
    if (cfg->direction == MCU_HAL_GPIO_OUTPUT) { TRISD &= (uint16_t)~CK_GPIO_STATUS_MASK; }
    else { TRISD |= CK_GPIO_STATUS_MASK; }
    s_status_gpio_config = *cfg;
    s_status_gpio_configured = true;
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_gpio_write(mcu_hal_gpio_t pin, bool level)
{
    if (pin != CK_GPIO_STATUS) { return MCU_HAL_ENOTSUP; }
    if (!s_status_gpio_configured || s_status_gpio_config.direction != MCU_HAL_GPIO_OUTPUT) {
        return MCU_HAL_ESTATE;
    }
    if (level) { LATD |= CK_GPIO_STATUS_MASK; }
    else { LATD &= (uint16_t)~CK_GPIO_STATUS_MASK; }
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_gpio_read(mcu_hal_gpio_t pin, bool *level)
{
    if (level == NULL) { return MCU_HAL_EINVAL; }
    if (pin != CK_GPIO_STATUS) { return MCU_HAL_ENOTSUP; }
    if (!s_status_gpio_configured) { return MCU_HAL_ESTATE; }
    *level = (PORTD & CK_GPIO_STATUS_MASK) != 0u;
    return MCU_HAL_OK;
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
    if (!ck_hal_platform_is_ready() || !mcu_hal_time_is_bound()) {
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
        cfg->chip_select != CK_GPIO_SPI_CS) {
        return MCU_HAL_EINVAL;
    }
    if (cfg->bit_order != MCU_HAL_SPI_MSB_FIRST) {
        return MCU_HAL_ENOTSUP;
    }
    if (cfg->frequency_hz > (CK_FCY_HZ / 2u)) {
        return MCU_HAL_ERANGE;
    }

    denominator = 2u * cfg->frequency_hz;
    divider = (CK_FCY_HZ + denominator - 1u) / denominator;
    if (divider == 0u || divider > UINT32_C(0x10000)) {
        return MCU_HAL_ERANGE;
    }

    SPI1CON1Lbits.SPIEN = 0u;
    SPI1CON1L = 0u;
    SPI1CON1H = 0u;
    SPI1CON2L = 0u;
    SPI1STATL = 0u;
    SPI1BRGL = (uint16_t)(divider - 1u);
    SPI1CON1Lbits.MSTEN = 1u;
    SPI1CON1Lbits.MODE16 = 0u;
    SPI1CON1Lbits.MODE32 = 0u;
    SPI1CON1Lbits.MCLKEN = 0u;
    SPI1CON1Lbits.CKP =
        (cfg->mode == MCU_HAL_SPI_MODE2 || cfg->mode == MCU_HAL_SPI_MODE3) ? 1u : 0u;
    SPI1CON1Lbits.CKE =
        (cfg->mode == MCU_HAL_SPI_MODE0 || cfg->mode == MCU_HAL_SPI_MODE2) ? 1u : 0u;
    SPI1CON1Lbits.ENHBUF = 1u;
    SPI1STATLbits.SPIROV = 0u;
    if (cfg->cs_owner == MCU_HAL_SPI_CS_SOFTWARE) {
        LATD |= CK_SPI_CS_MASK;
    }
    SPI1CON1Lbits.SPIEN = 1u;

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
        LATD &= (uint16_t)~CK_SPI_CS_MASK;
    }
    SPI1STATLbits.SPIROV = 0u;

    for (index = 0u; index < xfer->length; ++index) {
        uint16_t received;
        uint8_t transmitted = xfer->tx != NULL ? xfer->tx[index] : xfer->fill_byte;

        /* Even an immediately ready FIFO consumes the whole-operation budget. */
        status = ck_deadline_poll(&deadline);
        if (status != MCU_HAL_OK) {
            goto done;
        }

        while (SPI1STATLbits.SPITBF != 0u) {
            status = ck_deadline_poll(&deadline);
            if (status != MCU_HAL_OK) {
                goto done;
            }
        }

        SPI1BUFL = transmitted;
        CK_HAL_TEST_HOOK(CK_HOOK_SPI_WRITE);

        while (SPI1STATLbits.SPIRBE != 0u) {
            status = ck_deadline_poll(&deadline);
            if (status != MCU_HAL_OK) {
                goto done;
            }
        }

        if (SPI1STATLbits.SPIROV != 0u) {
            status = MCU_HAL_EIO;
            goto done;
        }
        received = SPI1BUFL;
        if (xfer->rx != NULL) {
            xfer->rx[index] = (uint8_t)received;
        }
    }
    status = ck_deadline_poll(&deadline);

done:
    if (status != MCU_HAL_OK) {
        SPI1CON1Lbits.SPIEN = 0u;
        s_spi_open = false;
    }
    if (s_spi_cfg.cs_owner == MCU_HAL_SPI_CS_SOFTWARE) {
        LATD |= CK_SPI_CS_MASK;
    }
    s_spi_busy = false;
    return status;
}

void mcu_hal_spi_close(uint8_t bus)
{
    if (bus == 0u && !s_spi_busy) {
        if (s_spi_cfg.cs_owner == MCU_HAL_SPI_CS_SOFTWARE) {
            LATD |= CK_SPI_CS_MASK;
        }
        SPI1CON1Lbits.SPIEN = 0u;
        s_spi_open = false;
    }
}

static mcu_hal_status_t ck_i2c_error(void)
{
    if (I2C1STATbits.BCL != 0u) {
        return MCU_HAL_ECOLLISION;
    }
    if (I2C1STATbits.IWCOL != 0u) {
        return MCU_HAL_ECOLLISION;
    }
    if (I2C1STATbits.I2COV != 0u) {
        return MCU_HAL_EIO;
    }
    return MCU_HAL_OK;
}

static mcu_hal_status_t ck_i2c_poll(const mcu_hal_deadline_t *deadline)
{
    mcu_hal_status_t status = ck_i2c_error();
    return status == MCU_HAL_OK ? ck_deadline_poll(deadline) : status;
}

static void ck_i2c_apply_profile(void)
{
    I2C1CONLbits.I2CEN = 0u;
    I2C1CONL = 0u;
    I2C1STAT = 0u;
    I2C1BRG = s_i2c_brg;
    I2C1CONLbits.I2CEN = 1u;
}

static mcu_hal_status_t ck_i2c_start(const mcu_hal_deadline_t *deadline,
                                      bool repeated)
{
    mcu_hal_status_t status;

    if (repeated) {
        I2C1CONLbits.RSEN = 1u;
        CK_HAL_TEST_HOOK(CK_HOOK_I2C_RESTART);
        while (I2C1CONLbits.RSEN != 0u) {
            status = ck_i2c_poll(deadline);
            if (status != MCU_HAL_OK) {
                return status;
            }
        }
    } else {
        I2C1CONLbits.SEN = 1u;
        CK_HAL_TEST_HOOK(CK_HOOK_I2C_START);
        while (I2C1CONLbits.SEN != 0u) {
            status = ck_i2c_poll(deadline);
            if (status != MCU_HAL_OK) {
                return status;
            }
        }
    }
    return ck_i2c_poll(deadline);
}

static mcu_hal_status_t ck_i2c_send(uint8_t byte,
                                     const mcu_hal_deadline_t *deadline)
{
    mcu_hal_status_t status;

    I2C1STATbits.IWCOL = 0u;
    I2C1TRN = byte;
    CK_HAL_TEST_HOOK(CK_HOOK_I2C_WRITE);
    for (;;) {
        if (I2C1STATbits.TBF == 0u) {
            if (I2C1STATbits.TRSTAT == 0u) {
                break;
            }
        }
        status = ck_i2c_poll(deadline);
        if (status != MCU_HAL_OK) {
            return status;
        }
    }
    status = ck_i2c_poll(deadline);
    if (status != MCU_HAL_OK) {
        return status;
    }
    return I2C1STATbits.ACKSTAT != 0u ? MCU_HAL_ENACK : MCU_HAL_OK;
}

static mcu_hal_status_t ck_i2c_receive(uint8_t *byte,
                                        bool last,
                                        const mcu_hal_deadline_t *deadline)
{
    mcu_hal_status_t status;

    I2C1CONLbits.RCEN = 1u;
    CK_HAL_TEST_HOOK(CK_HOOK_I2C_READ);
    while (I2C1STATbits.RBF == 0u) {
        status = ck_i2c_poll(deadline);
        if (status != MCU_HAL_OK) {
            return status;
        }
    }
    *byte = (uint8_t)I2C1RCV;
    I2C1CONLbits.ACKDT = last ? 1u : 0u;
    I2C1CONLbits.ACKEN = 1u;
    CK_HAL_TEST_HOOK(CK_HOOK_I2C_ACK);
    while (I2C1CONLbits.ACKEN != 0u) {
        status = ck_i2c_poll(deadline);
        if (status != MCU_HAL_OK) {
            return status;
        }
    }
    return ck_i2c_poll(deadline);
}

static mcu_hal_status_t ck_i2c_stop(const mcu_hal_deadline_t *deadline)
{
    mcu_hal_status_t status;

    I2C1CONLbits.PEN = 1u;
    CK_HAL_TEST_HOOK(CK_HOOK_I2C_STOP);
    while (I2C1CONLbits.PEN != 0u) {
        status = ck_i2c_poll(deadline);
        if (status != MCU_HAL_OK) {
            return status;
        }
    }
    return ck_i2c_poll(deadline);
}

static mcu_hal_status_t ck_i2c_abort(mcu_hal_status_t original,
                                      const mcu_hal_deadline_t *deadline)
{
    if (I2C1CONLbits.I2CEN != 0u && deadline != NULL) {
        I2C1CONLbits.PEN = 1u;
        CK_HAL_TEST_HOOK(CK_HOOK_I2C_STOP);
        while (I2C1CONLbits.PEN != 0u) {
            if (ck_deadline_poll(deadline) != MCU_HAL_OK) {
                break;
            }
        }
    }
    ck_i2c_apply_profile();
    s_i2c_busy = false;
    return original;
}

mcu_hal_status_t mcu_hal_i2c_open(uint8_t bus,
                                   const mcu_hal_i2c_config_t *cfg)
{
    if (bus != 0u || cfg == NULL) {
        return MCU_HAL_EINVAL;
    }
    if (!ck_hal_platform_is_ready() || !mcu_hal_time_is_bound()) {
        return MCU_HAL_ESTATE;
    }
    if (!mcu_hal_timeout_is_valid(cfg->timeout_ticks)) {
        return MCU_HAL_EINVAL;
    }
    if (s_i2c_open) {
        return MCU_HAL_EBUSY;
    }

    switch (cfg->frequency_hz) {
        case UINT32_C(100000):
            s_i2c_brg = UINT16_C(39);
            break;
        case UINT32_C(400000):
            s_i2c_brg = UINT16_C(9);
            break;
        default:
            return MCU_HAL_ENOTSUP;
    }

    s_i2c_cfg = *cfg;
    ck_i2c_apply_profile();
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
    if (xfer->address < UINT16_C(0x08) || xfer->address > UINT16_C(0x77)) {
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
    I2C1STATbits.BCL = 0u;
    I2C1STATbits.IWCOL = 0u;
    I2C1STATbits.I2COV = 0u;

    status = ck_i2c_start(&deadline, false);
    if (status != MCU_HAL_OK) {
        return ck_i2c_abort(status, &deadline);
    }

    if (xfer->write_length != 0u) {
        status = ck_i2c_send((uint8_t)(xfer->address << 1), &deadline);
        if (status != MCU_HAL_OK) {
            return ck_i2c_abort(status, &deadline);
        }
        for (index = 0u; index < xfer->write_length; ++index) {
            status = ck_i2c_send(xfer->write_data[index], &deadline);
            if (status != MCU_HAL_OK) {
                return ck_i2c_abort(status, &deadline);
            }
        }
    }

    if (xfer->read_length != 0u) {
        if (xfer->write_length != 0u) {
            status = ck_i2c_start(&deadline, true);
            if (status != MCU_HAL_OK) {
                return ck_i2c_abort(status, &deadline);
            }
        }
        status = ck_i2c_send((uint8_t)((xfer->address << 1) | 1u), &deadline);
        if (status != MCU_HAL_OK) {
            return ck_i2c_abort(status, &deadline);
        }
        for (index = 0u; index < xfer->read_length; ++index) {
            status = ck_i2c_receive(&xfer->read_data[index],
                                    index + 1u == xfer->read_length,
                                    &deadline);
            if (status != MCU_HAL_OK) {
                return ck_i2c_abort(status, &deadline);
            }
        }
    }

    status = ck_i2c_stop(&deadline);
    if (status != MCU_HAL_OK) {
        return ck_i2c_abort(status, &deadline);
    }
    s_i2c_busy = false;
    return status;
}

void mcu_hal_i2c_close(uint8_t bus)
{
    if (bus == 0u && !s_i2c_busy) {
        I2C1CONLbits.I2CEN = 0u;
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
    if (!ck_hal_platform_is_ready() || !mcu_hal_time_is_bound()) {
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

    ADCON1Lbits.ADON = 0u;
    ADCON1L = 0u;
    ADCON1H = UINT16_C(0x0060); /* integer, 12-bit */
    ADCON2L = 0u;
    ADCON2H = UINT16_C(0x000F);
    ADCON3L = 0u;
    ADCON3H = 0u;
    ADCON4L = 0u;
    ADCON4H = 0u;
    ADMOD0L = 0u;
    ADMOD0H = 0u;
    ADMOD1L = 0u;
    ADMOD1H = 0u;
    ADIEL = 0u;
    ADIEH = 0u;
    ADCORE0L = UINT16_C(0x000F);
    ADCORE0H = UINT16_C(0x0300);
    ADTRIG0L = UINT16_C(0x0001); /* AN0: common software trigger */
    ANSELA |= UINT16_C(0x0001);
    TRISA |= UINT16_C(0x0001);
    ADCON5Hbits.WARMTIME = UINT16_C(0x000F);
    ADCON1Lbits.ADON = 1u;
    ADCON5Lbits.C0PWR = 1u;
    CK_HAL_TEST_HOOK(CK_HOOK_ADC_POWER);
    while (ADCON5Lbits.C0RDY == 0u) {
        status = ck_deadline_poll(&deadline);
        if (status != MCU_HAL_OK) {
            ADCON1Lbits.ADON = 0u;
            return status;
        }
    }
    ADCON3Hbits.C0EN = 1u;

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

    if (instance != 0u || raw == NULL || channel != 0u) {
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
    ADCON3Lbits.CNVCHSEL = 0u;
    ADCON3Lbits.SWCTRG = 1u;
    CK_HAL_TEST_HOOK(CK_HOOK_ADC_TRIGGER);
    ADCON3Lbits.SWCTRG = 0u;
    while (ADSTATLbits.AN0RDY == 0u) {
        status = ck_deadline_poll(&deadline);
        if (status != MCU_HAL_OK) {
            s_adc_busy = false;
            return status;
        }
    }
    *raw = ADCBUF0;
    s_adc_busy = false;
    return MCU_HAL_OK;
}

void mcu_hal_adc_close(uint8_t instance)
{
    if (instance == 0u && !s_adc_busy) {
        ADCON3Hbits.C0EN = 0u;
        ADCON5Lbits.C0PWR = 0u;
        ADCON1Lbits.ADON = 0u;
        s_adc_open = false;
    }
}

mcu_hal_status_t mcu_hal_wdt_get_capability(mcu_hal_wdt_capability_t *cap)
{
    if (cap == NULL) {
        return MCU_HAL_EINVAL;
    }
    cap->enabled_at_boot = CK_WDT_ENABLED_AT_BOOT != 0;
    cap->nominal_timeout_us = 0u;
    cap->windowed = CK_WDT_WINDOWED != 0;
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_wdt_kick(void)
{
    if (WDTCONLbits.ON == 0u) {
        return MCU_HAL_ESTATE;
    }
    WDTCONH = CK_WDT_CLEAR_KEY;
    return MCU_HAL_OK;
}
