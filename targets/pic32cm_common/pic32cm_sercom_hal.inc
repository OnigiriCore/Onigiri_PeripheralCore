/*
 * Shared synchronous SERCOM HAL implementation for exact PIC32CM target
 * adapters. The including target provides register, clock, pin, ADC and
 * platform macros. This file is not compiled independently.
 */
#include <xc.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "mcu_hal/adc.h"
#include "mcu_hal/capability.h"
#include "mcu_hal/gpio.h"
#include "mcu_hal/i2c.h"
#include "mcu_hal/spi.h"
#include "mcu_hal/time.h"
#include "mcu_hal/wdt.h"

#ifndef P32_MOCKING
static mcu_hal_status_t p32_target_adc_open(
    const mcu_hal_adc_config_t *cfg);
static mcu_hal_status_t p32_target_adc_read(
    uint16_t *raw, mcu_hal_tick_t timeout_ticks);
static void p32_target_adc_close(void);
#endif

#ifndef P32_HAL_TEST_HOOK
#define P32_HAL_TEST_HOOK(event) ((void)(event))
#endif

#ifndef P32_ADC_REFERENCE
#define P32_ADC_REFERENCE MCU_HAL_ADC_REF_VDD
#endif

#ifndef P32_GPIO_BINDING_COUNT
#define P32_GPIO_BINDING_COUNT 0u
#endif
#ifndef P32_PWM_COUNT
#define P32_PWM_COUNT 0u
#endif
#ifndef P32_PWM_CENTER_ALIGNED
#define P32_PWM_CENTER_ALIGNED false
#endif
#ifndef P32_PWM_ATOMIC_UPDATE
#define P32_PWM_ATOMIC_UPDATE false
#endif
#ifndef P32_PWM_SAFE_STOP
#define P32_PWM_SAFE_STOP false
#endif

#ifndef P32_MOCKING
#define P32_SPI_CLEAR_FLAGS(mask) \
    (P32_SPI_REGS->SPI.SERCOM_INTFLAG = (uint8_t)(mask))
#define P32_I2C_CLEAR_FLAGS(mask) \
    (P32_I2C_REGS->I2CM.SERCOM_INTFLAG = (uint8_t)(mask))
#define P32_SPI_CLEAR_STATUS(mask) \
    (P32_SPI_REGS->SPI.SERCOM_STATUS = (uint16_t)(mask))
#define P32_I2C_CLEAR_STATUS(mask) \
    (P32_I2C_REGS->I2CM.SERCOM_STATUS = (uint16_t)(mask))
#else
#define P32_SPI_CLEAR_FLAGS(mask) \
    (P32_SPI_REGS->SPI.SERCOM_INTFLAG &= (uint8_t)~(mask))
#define P32_I2C_CLEAR_FLAGS(mask) \
    (P32_I2C_REGS->I2CM.SERCOM_INTFLAG &= (uint8_t)~(mask))
#define P32_SPI_CLEAR_STATUS(mask) \
    (P32_SPI_REGS->SPI.SERCOM_STATUS &= (uint16_t)~(mask))
#define P32_I2C_CLEAR_STATUS(mask) \
    (P32_I2C_REGS->I2CM.SERCOM_STATUS &= (uint16_t)~(mask))
#endif

typedef enum {
    P32_HOOK_SPI_WRITE = 1,
    P32_HOOK_I2C_ADDRESS,
    P32_HOOK_I2C_WRITE,
    P32_HOOK_I2C_READ,
    P32_HOOK_I2C_STOP,
    P32_HOOK_ADC_TRIGGER
} p32_hook_event_t;

static mcu_hal_spi_config_t s_spi_cfg;
static bool s_spi_open;
static bool s_spi_busy;
static mcu_hal_i2c_config_t s_i2c_cfg;
static uint8_t s_i2c_baud;
static bool s_i2c_open;
static bool s_i2c_busy;
static mcu_hal_adc_config_t s_adc_cfg;
static bool s_adc_open;
static bool s_adc_busy;
static mcu_hal_capability_t s_capability = {
    .gpio_binding_count = P32_GPIO_BINDING_COUNT,
    .spi_count = 1u,
    .i2c_count = 1u,
    .adc_count = 1u,
    .pwm_count = P32_PWM_COUNT,
    .spi_dma = false,
    .i2c_repeated_start = true,
    .pwm_center_aligned = P32_PWM_CENTER_ALIGNED,
    .pwm_atomic_update = P32_PWM_ATOMIC_UPDATE,
    .pwm_safe_stop = P32_PWM_SAFE_STOP,
    .monotonic_time = false,
    .time_resolution_us = 0u,
};

const mcu_hal_capability_t *mcu_hal_capabilities(void)
{
    s_capability.monotonic_time = mcu_hal_time_is_bound();
    s_capability.time_resolution_us = mcu_hal_time_resolution_us();
    return &s_capability;
}

static mcu_hal_status_t p32_deadline_poll(const mcu_hal_deadline_t *deadline)
{
    bool expired = false;
    const mcu_hal_status_t status =
        mcu_hal_deadline_expired(deadline, &expired);

    if (status != MCU_HAL_OK) {
        return status;
    }
    return expired ? MCU_HAL_ETIMEOUT : MCU_HAL_OK;
}

static mcu_hal_status_t p32_wait_u32(volatile const uint32_t *reg,
                                     uint32_t mask,
                                     bool set,
                                     const mcu_hal_deadline_t *deadline)
{
    mcu_hal_status_t status;

    while (((*reg & mask) != 0u) != set) {
        status = p32_deadline_poll(deadline);
        if (status != MCU_HAL_OK) {
            return status;
        }
    }
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_gpio_configure(mcu_hal_gpio_t pin,
                                         const mcu_hal_gpio_config_t *cfg)
{
#ifdef P32_GPIO_CONFIGURE
    return P32_GPIO_CONFIGURE(pin, cfg);
#else
    (void)pin;
    return cfg == NULL ? MCU_HAL_EINVAL : MCU_HAL_ENOTSUP;
#endif
}

mcu_hal_status_t mcu_hal_gpio_write(mcu_hal_gpio_t pin, bool level)
{
#ifdef P32_GPIO_WRITE
    return P32_GPIO_WRITE(pin, level);
#else
    (void)pin;
    (void)level;
    return MCU_HAL_ENOTSUP;
#endif
}

mcu_hal_status_t mcu_hal_gpio_read(mcu_hal_gpio_t pin, bool *level)
{
#ifdef P32_GPIO_READ
    return P32_GPIO_READ(pin, level);
#else
    (void)pin;
    return level == NULL ? MCU_HAL_EINVAL : MCU_HAL_ENOTSUP;
#endif
}

static mcu_hal_status_t p32_spi_wait_sync(
    const mcu_hal_deadline_t *deadline)
{
    return p32_wait_u32(&P32_SPI_REGS->SPI.SERCOM_SYNCBUSY,
                        UINT32_MAX, false, deadline);
}

mcu_hal_status_t mcu_hal_spi_open(uint8_t bus,
                                   const mcu_hal_spi_config_t *cfg)
{
    uint32_t denominator;
    uint32_t divider;
    uint32_t ctrla;
    mcu_hal_deadline_t deadline;
    mcu_hal_status_t status;

    if (bus != 0u || cfg == NULL || cfg->frequency_hz == 0u ||
        cfg->mode > MCU_HAL_SPI_MODE3 ||
        cfg->bit_order > MCU_HAL_SPI_LSB_FIRST ||
        cfg->cs_owner > MCU_HAL_SPI_CS_EXTERNAL) {
        return MCU_HAL_EINVAL;
    }
    if (!P32_PLATFORM_READY() || !mcu_hal_time_is_bound()) {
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
        cfg->chip_select != P32_SPI_CS_TOKEN) {
        return MCU_HAL_EINVAL;
    }
    if (cfg->frequency_hz > (P32_SERCOM_CLOCK_HZ / 2u)) {
        return MCU_HAL_ERANGE;
    }

    denominator = 2u * cfg->frequency_hz;
    divider = (P32_SERCOM_CLOCK_HZ + denominator - 1u) / denominator;
    if (divider == 0u || divider > 256u) {
        return MCU_HAL_ERANGE;
    }

    status = mcu_hal_deadline_start(&deadline, cfg->timeout_ticks);
    if (status != MCU_HAL_OK) {
        return status;
    }

    P32_SPI_REGS->SPI.SERCOM_CTRLA &= ~SERCOM_SPI_CTRLA_ENABLE_Msk;
    status = p32_spi_wait_sync(&deadline);
    if (status != MCU_HAL_OK) {
        return status;
    }

    P32_SPI_REGS->SPI.SERCOM_CTRLB =
        P32_SPI_CHSIZE_8 | SERCOM_SPI_CTRLB_RXEN_Msk;
    status = p32_spi_wait_sync(&deadline);
    if (status != MCU_HAL_OK) {
        return status;
    }

    P32_SPI_REGS->SPI.SERCOM_BAUD =
        (uint8_t)SERCOM_SPI_BAUD_BAUD(divider - 1u);
    P32_SPI_CLEAR_FLAGS(SERCOM_SPI_INTFLAG_Msk);
    P32_SPI_CLEAR_STATUS(SERCOM_SPI_STATUS_BUFOVF_Msk);

    ctrla = P32_SPI_MODE_MASTER | P32_SPI_DOPO | P32_SPI_DIPO;
    ctrla |= (cfg->mode == MCU_HAL_SPI_MODE2 ||
              cfg->mode == MCU_HAL_SPI_MODE3) ?
              P32_SPI_CPOL_HIGH : P32_SPI_CPOL_LOW;
    ctrla |= (cfg->mode == MCU_HAL_SPI_MODE1 ||
              cfg->mode == MCU_HAL_SPI_MODE3) ?
              SERCOM_SPI_CTRLA_CPHA_TRAILING_EDGE :
              SERCOM_SPI_CTRLA_CPHA_LEADING_EDGE;
    ctrla |= cfg->bit_order == MCU_HAL_SPI_LSB_FIRST ?
              SERCOM_SPI_CTRLA_DORD_LSB :
              SERCOM_SPI_CTRLA_DORD_MSB;
    P32_SPI_REGS->SPI.SERCOM_CTRLA =
        ctrla | SERCOM_SPI_CTRLA_ENABLE_Msk;
    status = p32_spi_wait_sync(&deadline);
    if (status != MCU_HAL_OK) {
        P32_SPI_REGS->SPI.SERCOM_CTRLA &=
            ~SERCOM_SPI_CTRLA_ENABLE_Msk;
        return status;
    }

    if (cfg->cs_owner == MCU_HAL_SPI_CS_SOFTWARE) {
        P32_SPI_CS_SET(true);
    }
    s_spi_cfg = *cfg;
    s_spi_busy = false;
    s_spi_open = true;
    return MCU_HAL_OK;
}

static mcu_hal_status_t p32_spi_wait_flag(
    uint8_t mask,
    const mcu_hal_deadline_t *deadline)
{
    mcu_hal_status_t status;

    for (;;) {
        if ((P32_SPI_REGS->SPI.SERCOM_INTFLAG &
             SERCOM_SPI_INTFLAG_ERROR_Msk) != 0u) {
            return MCU_HAL_EIO;
        }
        if ((P32_SPI_REGS->SPI.SERCOM_STATUS &
             SERCOM_SPI_STATUS_BUFOVF_Msk) != 0u) {
            return MCU_HAL_EIO;
        }
        status = p32_deadline_poll(deadline);
        if (status != MCU_HAL_OK) {
            return status;
        }
        if ((P32_SPI_REGS->SPI.SERCOM_INTFLAG & mask) != 0u) {
            return MCU_HAL_OK;
        }
    }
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
        P32_SPI_CS_SET(false);
    }
    P32_SPI_CLEAR_STATUS(SERCOM_SPI_STATUS_BUFOVF_Msk);

    for (index = 0u; index < xfer->length; ++index) {
        uint16_t received;
        const uint8_t transmitted =
            xfer->tx == NULL ? xfer->fill_byte : xfer->tx[index];

        status = p32_spi_wait_flag(SERCOM_SPI_INTFLAG_DRE_Msk,
                                    &deadline);
        if (status != MCU_HAL_OK) {
            goto done;
        }
        P32_SPI_REGS->SPI.SERCOM_DATA = transmitted;
        P32_HAL_TEST_HOOK(P32_HOOK_SPI_WRITE);
        status = p32_spi_wait_flag(SERCOM_SPI_INTFLAG_RXC_Msk,
                                    &deadline);
        if (status != MCU_HAL_OK) {
            goto done;
        }
        received = (uint16_t)P32_SPI_REGS->SPI.SERCOM_DATA;
        if (xfer->rx != NULL) {
            xfer->rx[index] = (uint8_t)received;
        }
    }
    status = p32_spi_wait_flag(SERCOM_SPI_INTFLAG_TXC_Msk,
                                &deadline);

done:
    if (status != MCU_HAL_OK) {
        P32_SPI_REGS->SPI.SERCOM_CTRLA &= ~SERCOM_SPI_CTRLA_ENABLE_Msk;
        s_spi_open = false;
    }
    if (s_spi_cfg.cs_owner == MCU_HAL_SPI_CS_SOFTWARE) {
        P32_SPI_CS_SET(true);
    }
    s_spi_busy = false;
    return status;
}

void mcu_hal_spi_close(uint8_t bus)
{
    if (bus == 0u && !s_spi_busy) {
        if (s_spi_cfg.cs_owner == MCU_HAL_SPI_CS_SOFTWARE) {
            P32_SPI_CS_SET(true);
        }
        P32_SPI_REGS->SPI.SERCOM_CTRLA &=
            ~SERCOM_SPI_CTRLA_ENABLE_Msk;
        s_spi_open = false;
    }
}

static mcu_hal_status_t p32_i2c_wait_sync(
    const mcu_hal_deadline_t *deadline)
{
    return p32_wait_u32(&P32_I2C_REGS->I2CM.SERCOM_SYNCBUSY,
                        UINT32_MAX, false, deadline);
}

static mcu_hal_status_t p32_i2c_error(void)
{
    const uint16_t status = P32_I2C_REGS->I2CM.SERCOM_STATUS;

    if ((status & SERCOM_I2CM_STATUS_ARBLOST_Msk) != 0u) {
        return MCU_HAL_ECOLLISION;
    }
    if ((status & SERCOM_I2CM_STATUS_BUSERR_Msk) != 0u) {
        return MCU_HAL_EIO;
    }
    if ((status & SERCOM_I2CM_STATUS_RXNACK_Msk) != 0u) {
        return MCU_HAL_ENACK;
    }
    return MCU_HAL_OK;
}

static mcu_hal_status_t p32_i2c_wait_flag(
    uint8_t mask,
    const mcu_hal_deadline_t *deadline)
{
    mcu_hal_status_t status;

    while ((P32_I2C_REGS->I2CM.SERCOM_INTFLAG & mask) == 0u) {
        status = p32_i2c_error();
        if (status != MCU_HAL_OK) {
            return status;
        }
        status = p32_deadline_poll(deadline);
        if (status != MCU_HAL_OK) {
            return status;
        }
    }
    status = p32_i2c_error();
    return status != MCU_HAL_OK ? status : p32_deadline_poll(deadline);
}

static mcu_hal_status_t p32_i2c_apply_profile(
    const mcu_hal_deadline_t *deadline)
{
    mcu_hal_status_t status;

    P32_I2C_REGS->I2CM.SERCOM_CTRLA &=
        ~SERCOM_I2CM_CTRLA_ENABLE_Msk;
    status = p32_i2c_wait_sync(deadline);
    if (status != MCU_HAL_OK) {
        return status;
    }

    P32_I2C_REGS->I2CM.SERCOM_CTRLB =
        SERCOM_I2CM_CTRLB_SMEN_Msk;
    P32_I2C_REGS->I2CM.SERCOM_BAUD =
        (uint8_t)SERCOM_I2CM_BAUD_BAUD(s_i2c_baud);
    P32_I2C_REGS->I2CM.SERCOM_CTRLA =
        SERCOM_I2CM_CTRLA_MODE_I2C_MASTER |
        SERCOM_I2CM_CTRLA_SDAHOLD_75NS |
        SERCOM_I2CM_CTRLA_SPEED_SM |
        SERCOM_I2CM_CTRLA_ENABLE_Msk;
    status = p32_i2c_wait_sync(deadline);
    if (status != MCU_HAL_OK) {
        return status;
    }

    P32_I2C_REGS->I2CM.SERCOM_STATUS =
        SERCOM_I2CM_STATUS_BUSSTATE(1u);
    status = p32_i2c_wait_sync(deadline);
    if (status != MCU_HAL_OK) {
        return status;
    }
    P32_I2C_CLEAR_FLAGS(SERCOM_I2CM_INTFLAG_Msk);
    return MCU_HAL_OK;
}

static void p32_i2c_command(uint32_t command)
{
    P32_I2C_REGS->I2CM.SERCOM_CTRLB =
        (P32_I2C_REGS->I2CM.SERCOM_CTRLB &
         ~SERCOM_I2CM_CTRLB_CMD_Msk) |
        SERCOM_I2CM_CTRLB_CMD(command);
}

static mcu_hal_status_t p32_i2c_stop(
    const mcu_hal_deadline_t *deadline)
{
    mcu_hal_status_t status;

    p32_i2c_command(3u);
    P32_HAL_TEST_HOOK(P32_HOOK_I2C_STOP);
    status = p32_i2c_wait_sync(deadline);
    if (status != MCU_HAL_OK) {
        return status;
    }
    while ((P32_I2C_REGS->I2CM.SERCOM_STATUS &
            SERCOM_I2CM_STATUS_BUSSTATE_Msk) !=
           SERCOM_I2CM_STATUS_BUSSTATE(1u)) {
        status = p32_i2c_error();
        if (status != MCU_HAL_OK) {
            return status;
        }
        status = p32_deadline_poll(deadline);
        if (status != MCU_HAL_OK) {
            return status;
        }
    }
    return MCU_HAL_OK;
}

static mcu_hal_status_t p32_i2c_abort(
    mcu_hal_status_t cause,
    const mcu_hal_deadline_t *deadline)
{
    const mcu_hal_status_t stop_status = p32_i2c_stop(deadline);
    P32_I2C_CLEAR_STATUS(SERCOM_I2CM_STATUS_ARBLOST_Msk |
                         SERCOM_I2CM_STATUS_BUSERR_Msk |
                         SERCOM_I2CM_STATUS_RXNACK_Msk);
    /* An expired STOP has no remaining budget for reconfiguration.
     * Other errors may be the original, still-latched bus flags. */
    const mcu_hal_status_t recovery = stop_status == MCU_HAL_ETIMEOUT ?
        stop_status : p32_i2c_apply_profile(deadline);
    if (recovery != MCU_HAL_OK) {
        P32_I2C_REGS->I2CM.SERCOM_CTRLA &= ~SERCOM_I2CM_CTRLA_ENABLE_Msk;
        s_i2c_open = false;
    }
    s_i2c_busy = false;
    return cause;
}

mcu_hal_status_t mcu_hal_i2c_open(uint8_t bus,
                                   const mcu_hal_i2c_config_t *cfg)
{
    uint32_t ratio;
    uint32_t baud;
    mcu_hal_deadline_t deadline;
    mcu_hal_status_t status;

    if (bus != 0u || cfg == NULL || cfg->frequency_hz == 0u) {
        return MCU_HAL_EINVAL;
    }
    if (!P32_PLATFORM_READY() || !mcu_hal_time_is_bound()) {
        return MCU_HAL_ESTATE;
    }
    if (!mcu_hal_timeout_is_valid(cfg->timeout_ticks)) {
        return MCU_HAL_EINVAL;
    }
    if (s_i2c_open) {
        return MCU_HAL_EBUSY;
    }

    ratio = P32_SERCOM_CLOCK_HZ / cfg->frequency_hz;
    if (ratio < 10u ||
        ratio * cfg->frequency_hz != P32_SERCOM_CLOCK_HZ) {
        return MCU_HAL_ENOTSUP;
    }
    baud = (ratio - 10u) / 2u;
    if (baud > 255u) {
        return MCU_HAL_ERANGE;
    }

    status = mcu_hal_deadline_start(&deadline, cfg->timeout_ticks);
    if (status != MCU_HAL_OK) {
        return status;
    }
    s_i2c_baud = (uint8_t)baud;
    s_i2c_cfg = *cfg;
    status = p32_i2c_apply_profile(&deadline);
    if (status != MCU_HAL_OK) {
        return status;
    }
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
    P32_I2C_CLEAR_STATUS(SERCOM_I2CM_STATUS_ARBLOST_Msk |
                         SERCOM_I2CM_STATUS_BUSERR_Msk |
                         SERCOM_I2CM_STATUS_RXNACK_Msk);
    P32_I2C_CLEAR_FLAGS(SERCOM_I2CM_INTFLAG_Msk);

    if (xfer->write_length != 0u) {
        P32_I2C_REGS->I2CM.SERCOM_ADDR =
            SERCOM_I2CM_ADDR_ADDR((uint32_t)xfer->address << 1u);
        P32_HAL_TEST_HOOK(P32_HOOK_I2C_ADDRESS);
        status = p32_i2c_wait_flag(SERCOM_I2CM_INTFLAG_MB_Msk,
                                    &deadline);
        if (status != MCU_HAL_OK) {
            return p32_i2c_abort(status, &deadline);
        }
        for (index = 0u; index < xfer->write_length; ++index) {
            P32_I2C_REGS->I2CM.SERCOM_DATA = xfer->write_data[index];
            P32_HAL_TEST_HOOK(P32_HOOK_I2C_WRITE);
            status = p32_i2c_wait_flag(SERCOM_I2CM_INTFLAG_MB_Msk,
                                        &deadline);
            if (status != MCU_HAL_OK) {
                return p32_i2c_abort(status, &deadline);
            }
        }
    }

    if (xfer->read_length != 0u) {
        /* Writing ADDR while the bus is owned issues the repeated START. */
        P32_I2C_REGS->I2CM.SERCOM_ADDR =
            SERCOM_I2CM_ADDR_ADDR(((uint32_t)xfer->address << 1u) | 1u);
        P32_HAL_TEST_HOOK(P32_HOOK_I2C_ADDRESS);
        status = p32_i2c_wait_flag(SERCOM_I2CM_INTFLAG_SB_Msk,
                                    &deadline);
        if (status != MCU_HAL_OK) {
            return p32_i2c_abort(status, &deadline);
        }
        for (index = 0u; index < xfer->read_length; ++index) {
            const bool last = index + 1u == xfer->read_length;
            if (last) {
                P32_I2C_REGS->I2CM.SERCOM_CTRLB |=
                    SERCOM_I2CM_CTRLB_ACKACT_Msk;
                p32_i2c_command(3u);
            } else {
                P32_I2C_REGS->I2CM.SERCOM_CTRLB &=
                    ~SERCOM_I2CM_CTRLB_ACKACT_Msk;
                p32_i2c_command(2u);
            }
            P32_HAL_TEST_HOOK(P32_HOOK_I2C_READ);
            xfer->read_data[index] =
                (uint8_t)P32_I2C_REGS->I2CM.SERCOM_DATA;
            if (!last) {
                status = p32_i2c_wait_flag(SERCOM_I2CM_INTFLAG_SB_Msk,
                                            &deadline);
                if (status != MCU_HAL_OK) {
                    return p32_i2c_abort(status, &deadline);
                }
            } else {
                P32_HAL_TEST_HOOK(P32_HOOK_I2C_STOP);
                status = p32_i2c_wait_sync(&deadline);
                if (status != MCU_HAL_OK) {
                    return p32_i2c_abort(status, &deadline);
                }
            }
        }
    } else {
        status = p32_i2c_stop(&deadline);
        if (status != MCU_HAL_OK) {
            return p32_i2c_abort(status, &deadline);
        }
    }

    status = p32_i2c_error();
    if (status == MCU_HAL_OK) {
        status = p32_deadline_poll(&deadline);
    }
    if (status != MCU_HAL_OK) {
        return p32_i2c_abort(status, &deadline);
    }
    s_i2c_busy = false;
    return MCU_HAL_OK;
}

void mcu_hal_i2c_close(uint8_t bus)
{
    if (bus == 0u && !s_i2c_busy) {
        P32_I2C_REGS->I2CM.SERCOM_CTRLA &=
            ~SERCOM_I2CM_CTRLA_ENABLE_Msk;
        s_i2c_open = false;
    }
}

mcu_hal_status_t mcu_hal_adc_open(uint8_t instance,
                                   const mcu_hal_adc_config_t *cfg)
{
    mcu_hal_status_t status;

    if (instance != 0u || cfg == NULL || cfg->reference_uv == 0u) {
        return MCU_HAL_EINVAL;
    }
    if (!P32_PLATFORM_READY() || !mcu_hal_time_is_bound()) {
        return MCU_HAL_ESTATE;
    }
    if (!mcu_hal_timeout_is_valid(cfg->timeout_ticks)) {
        return MCU_HAL_EINVAL;
    }
    if (s_adc_open) {
        return MCU_HAL_EBUSY;
    }
    if (cfg->reference != P32_ADC_REFERENCE) {
        return MCU_HAL_ENOTSUP;
    }
    status = P32_ADC_OPEN(cfg);
    if (status == MCU_HAL_OK) {
        s_adc_cfg = *cfg;
        s_adc_open = true;
        s_adc_busy = false;
    }
    return status;
}

mcu_hal_status_t mcu_hal_adc_read_raw(uint8_t instance,
                                       uint8_t channel,
                                       uint16_t *raw)
{
    mcu_hal_status_t status;

    if (instance != 0u || raw == NULL || channel != P32_ADC_CHANNEL) {
        return MCU_HAL_EINVAL;
    }
    if (!s_adc_open) {
        return MCU_HAL_ESTATE;
    }
    if (s_adc_busy) {
        return MCU_HAL_EBUSY;
    }
    s_adc_busy = true;
    status = P32_ADC_READ(raw, s_adc_cfg.timeout_ticks);
    s_adc_busy = false;
    return status;
}

void mcu_hal_adc_close(uint8_t instance)
{
    if (instance == 0u && !s_adc_busy) {
        P32_ADC_CLOSE();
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
    return MCU_HAL_ESTATE;
}
