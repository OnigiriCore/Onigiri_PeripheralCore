#include <xc.h>
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "q35_board.h"
#include "q35_platform.h"
#include "mcu_hal/gpio.h"
#include "mcu_hal/spi.h"
#include "mcu_hal/i2c.h"
#include "mcu_hal/adc.h"
#include "mcu_hal/wdt.h"
#include "mcu_hal/capability.h"
#include "mcu_hal/time.h"

typedef struct {
    volatile uint8_t *port;
    volatile uint8_t *lat;
    volatile uint8_t *tris;
    volatile uint8_t *ansel;
    volatile uint8_t *wpu;
    volatile uint8_t *odcon;
    uint8_t valid_mask;
} q35_gpio_port_t;

static const q35_gpio_port_t s_gpio_ports[] = {
    { &PORTA, &LATA, &TRISA, &ANSELA, &WPUA, &ODCONA, 0xFFu },
    { &PORTB, &LATB, &TRISB, &ANSELB, &WPUB, &ODCONB, 0xFFu },
    { &PORTC, &LATC, &TRISC, &ANSELC, &WPUC, &ODCONC, 0xFFu },
    { &PORTD, &LATD, &TRISD, NULL,    &WPUD, &ODCOND, 0xFFu },
    { &PORTE, &LATE, &TRISE, &ANSELE, &WPUE, &ODCONE, 0x07u },
    { &PORTF, &LATF, &TRISF, &ANSELF, &WPUF, &ODCONF, 0xFFu }
};

static mcu_hal_spi_config_t s_spi_cfg;
static bool s_spi_open;
static bool s_spi_busy;
static mcu_hal_i2c_config_t s_i2c_cfg;
static bool s_i2c_open;
static bool s_i2c_busy;
static mcu_hal_adc_config_t s_adc_cfg;
static bool s_adc_open;
static bool s_adc_busy;
static mcu_hal_gpio_t s_adc_pin = UINT16_MAX;
/* DS40002671A table 43-6: external analog inputs by port A..F. */
static const uint8_t s_adc_port_masks[] = {0xFFu, 0xFFu, 0x07u, 0u, 0x07u, 0xFFu};
static mcu_hal_capability_t s_cap = {
    .gpio_binding_count = 43u,
    .spi_count = 1u,
    .i2c_count = 1u,
    .adc_count = 1u,
    .spi_dma = false,
    .i2c_repeated_start = true,
    .monotonic_time = false,
    .time_resolution_us = 0u
};

const mcu_hal_capability_t *mcu_hal_capabilities(void)
{
    s_cap.monotonic_time = mcu_hal_time_is_bound();
    s_cap.time_resolution_us = mcu_hal_time_resolution_us();
    return &s_cap;
}

static mcu_hal_status_t q35_deadline_poll(const mcu_hal_deadline_t *deadline)
{
    bool expired = false;
    mcu_hal_status_t status = mcu_hal_deadline_expired(deadline, &expired);
    if (status != MCU_HAL_OK) {
        return status;
    }
    return expired ? MCU_HAL_ETIMEOUT : MCU_HAL_OK;
}

static bool q35_gpio_reserved(mcu_hal_gpio_t pin)
{
    return pin == Q35_GPIO_SPI_CS || pin == Q35_GPIO_SPI_SDO ||
           pin == Q35_GPIO_SPI_SDI || pin == Q35_GPIO_SPI_SCK ||
           pin == Q35_GPIO_I2C_SCL || pin == Q35_GPIO_I2C_SDA ||
           (s_adc_open && pin == s_adc_pin);
}

static mcu_hal_status_t q35_gpio_resolve(mcu_hal_gpio_t pin,
                                          const q35_gpio_port_t **port,
                                          uint8_t *mask)
{
    uint8_t port_index = Q35_GPIO_PORT(pin);
    uint8_t bit_index = Q35_GPIO_BIT(pin);
    uint8_t bit_mask;

    if (port == NULL || mask == NULL ||
        port_index >= (uint8_t)(sizeof(s_gpio_ports) / sizeof(s_gpio_ports[0])) ||
        bit_index >= 8u) {
        return MCU_HAL_EINVAL;
    }

    bit_mask = (uint8_t)(1u << bit_index);
    if ((s_gpio_ports[port_index].valid_mask & bit_mask) == 0u) {
        return MCU_HAL_EINVAL;
    }

    *port = &s_gpio_ports[port_index];
    *mask = bit_mask;
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_gpio_configure(mcu_hal_gpio_t pin,
                                         const mcu_hal_gpio_config_t *cfg)
{
    const q35_gpio_port_t *port;
    uint8_t mask;
    mcu_hal_status_t status;

    if (!q35_hal_platform_is_ready()) {
        return MCU_HAL_ESTATE;
    }
    if (cfg == NULL || cfg->direction > MCU_HAL_GPIO_OUTPUT ||
        cfg->drive > MCU_HAL_GPIO_OPEN_DRAIN) {
        return MCU_HAL_EINVAL;
    }
    if ((cfg->direction == MCU_HAL_GPIO_OUTPUT && (cfg->analog || cfg->pull_up)) ||
        (cfg->direction == MCU_HAL_GPIO_INPUT && cfg->drive != MCU_HAL_GPIO_PUSH_PULL) ||
        (cfg->analog && cfg->pull_up)) {
        return MCU_HAL_EINVAL;
    }
    if (q35_gpio_reserved(pin)) {
        return MCU_HAL_EBUSY;
    }

    status = q35_gpio_resolve(pin, &port, &mask);
    if (status != MCU_HAL_OK) {
        return status;
    }
    if (cfg->analog && port->ansel == NULL) {
        return MCU_HAL_ENOTSUP;
    }

    /* LAT first prevents a direction-change glitch. */
    if (cfg->initial_level) {
        *port->lat |= mask;
    } else {
        *port->lat &= (uint8_t)~mask;
    }

    if (cfg->analog) {
        *port->ansel |= mask;
    } else if (port->ansel != NULL) {
        *port->ansel &= (uint8_t)~mask;
    }

    if (cfg->pull_up) {
        *port->wpu |= mask;
    } else {
        *port->wpu &= (uint8_t)~mask;
    }

    if (cfg->drive == MCU_HAL_GPIO_OPEN_DRAIN) {
        *port->odcon |= mask;
    } else {
        *port->odcon &= (uint8_t)~mask;
    }

    if (cfg->direction == MCU_HAL_GPIO_INPUT) {
        *port->tris |= mask;
    } else {
        *port->tris &= (uint8_t)~mask;
    }
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_gpio_write(mcu_hal_gpio_t pin, bool level)
{
    const q35_gpio_port_t *port;
    uint8_t mask;
    mcu_hal_status_t status;

    if (!q35_hal_platform_is_ready()) {
        return MCU_HAL_ESTATE;
    }
    if (q35_gpio_reserved(pin)) {
        return MCU_HAL_EBUSY;
    }
    status = q35_gpio_resolve(pin, &port, &mask);
    if (status != MCU_HAL_OK) {
        return status;
    }
    if ((*port->tris & mask) != 0u) {
        return MCU_HAL_ESTATE;
    }
    if (port->ansel != NULL) {
        if ((*port->ansel & mask) != 0u) {
            return MCU_HAL_ESTATE;
        }
    }
    if (level) {
        *port->lat |= mask;
    } else {
        *port->lat &= (uint8_t)~mask;
    }
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_gpio_read(mcu_hal_gpio_t pin, bool *level)
{
    const q35_gpio_port_t *port;
    uint8_t mask;
    mcu_hal_status_t status;

    if (!q35_hal_platform_is_ready()) {
        return MCU_HAL_ESTATE;
    }
    if (level == NULL) {
        return MCU_HAL_EINVAL;
    }
    status = q35_gpio_resolve(pin, &port, &mask);
    if (status != MCU_HAL_OK) {
        return status;
    }
    if (port->ansel != NULL) {
        if ((*port->ansel & mask) != 0u) {
            return MCU_HAL_ESTATE;
        }
    }
    *level = (*port->port & mask) != 0u;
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
    if (!q35_hal_platform_is_ready() || !mcu_hal_time_is_bound()) {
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
        cfg->chip_select != Q35_GPIO_SPI_CS) {
        return MCU_HAL_EINVAL;
    }
    if (cfg->frequency_hz > (Q35_FOSC_HZ / 2u)) {
        return MCU_HAL_ERANGE;
    }

    denominator = 2u * cfg->frequency_hz;
    divider = (Q35_FOSC_HZ + denominator - 1u) / denominator;
    if (divider == 0u || divider > 256u) {
        return MCU_HAL_ERANGE;
    }

    SPI1CON0bits.EN = 0u;
    SPI1CON0 = 0u;
    SPI1CON0bits.MST = 1u;
    SPI1CON0bits.LSBF = cfg->bit_order == MCU_HAL_SPI_LSB_FIRST ? 1u : 0u;
    SPI1CON1 = 0u;
    SPI1CON1bits.SSP = 1u;
    SPI1CON1bits.CKP =
        (cfg->mode == MCU_HAL_SPI_MODE2 || cfg->mode == MCU_HAL_SPI_MODE3) ? 1u : 0u;
    SPI1CON1bits.CKE =
        (cfg->mode == MCU_HAL_SPI_MODE0 || cfg->mode == MCU_HAL_SPI_MODE2) ? 1u : 0u;
    SPI1CON2 = 0u;
    SPI1CON2bits.RXR = 1u;
    SPI1CON2bits.TXR = 1u;
    SPI1CLK = 0u; /* FOSC */
    SPI1BAUD = (uint8_t)(divider - 1u);
    SPI1TWIDTH = 0u; /* 8-bit */
    SPI1STATUSbits.CLRBF = 1u;
    if (cfg->cs_owner == MCU_HAL_SPI_CS_SOFTWARE) {
        LATA |= (uint8_t)(1u << 5);
    }
    SPI1CON0bits.EN = 1u;

    s_spi_cfg = *cfg;
    s_spi_busy = false;
    s_spi_open = true;
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_spi_transfer(uint8_t bus,
                                       const mcu_hal_spi_transfer_t *xfer)
{
    size_t index;
    mcu_hal_status_t status;
    mcu_hal_deadline_t deadline;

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
        LATA &= (uint8_t)~(1u << 5);
    }
    SPI1STATUSbits.CLRBF = 1u;

    for (index = 0u; index < xfer->length; ++index) {
        uint8_t received;

        /* Even an immediately ready FIFO consumes the whole-operation budget. */
        status = q35_deadline_poll(&deadline);
        if (status != MCU_HAL_OK) {
            goto done;
        }
        SPI1TCNTH = 0u;
        SPI1TCNTL = 1u;
        SPI1TXB = xfer->tx != NULL ? xfer->tx[index] : xfer->fill_byte;

        while (PIR6bits.SPI1RXIF == 0u) {
            status = q35_deadline_poll(&deadline);
            if (status != MCU_HAL_OK) {
                goto done;
            }
        }
        if (SPI1STATUSbits.RXRE != 0u) {
            status = MCU_HAL_EIO;
            goto done;
        }
        if (SPI1STATUSbits.TXWE != 0u) {
            status = MCU_HAL_EIO;
            goto done;
        }
        received = SPI1RXB;
        if (xfer->rx != NULL) {
            xfer->rx[index] = received;
        }
    }

    status = q35_deadline_poll(&deadline);

done:
    if (status != MCU_HAL_OK) {
        SPI1CON0bits.EN = 0u;
        s_spi_open = false;
    }
    if (s_spi_cfg.cs_owner == MCU_HAL_SPI_CS_SOFTWARE) {
        LATA |= (uint8_t)(1u << 5);
    }
    s_spi_busy = false;
    return status;
}

void mcu_hal_spi_close(uint8_t bus)
{
    if (bus == 0u) {
        if (s_spi_cfg.cs_owner == MCU_HAL_SPI_CS_SOFTWARE) {
            LATA |= (uint8_t)(1u << 5);
        }
        SPI1CON0bits.EN = 0u;
        s_spi_busy = false;
        s_spi_open = false;
    }
}

static void q35_i2c_select_profile(uint32_t frequency_hz,
                                    uint8_t *fme,
                                    uint8_t *baud,
                                    mcu_hal_status_t *status)
{
    *status = MCU_HAL_OK;
    if (frequency_hz == 100000UL) {
        *fme = 1u;
        *baud = 159u;
    } else if (frequency_hz == 400000UL) {
        *fme = 1u;
        *baud = 39u;
    } else if (frequency_hz == 1000000UL) {
        *fme = 2u;
        *baud = 3u;
    } else {
        *fme = 0u;
        *baud = 0u;
        *status = MCU_HAL_ENOTSUP;
    }
}

static mcu_hal_status_t q35_i2c_apply_profile(void)
{
    uint8_t fme;
    uint8_t baud;
    mcu_hal_status_t status;

    q35_i2c_select_profile(s_i2c_cfg.frequency_hz, &fme, &baud, &status);
    if (status != MCU_HAL_OK) {
        return status;
    }

    I2C1CON0bits.EN = 0u;
    I2C1CON0 = 0u;
    I2C1CON0bits.MODE = 4u; /* 7-bit host */
    I2C1CON0bits.RSEN = 0u;
    I2C1CON0bits.S = 0u;
    I2C1CON1 = 0u;
    I2C1CON1bits.ACKCNT = 1u; /* final receive byte is NACKed */
    I2C1CON2 = 0u;
    I2C1CON3 = (uint8_t)(fme << 2);
    I2C1PIE = 0u;
    I2C1PIR = 0u;
    I2C1ERR = 0u;
    I2C1ERRbits.BTOIF = 0u;
    I2C1ERRbits.BCLIF = 0u;
    I2C1ERRbits.NACKIF = 0u;
    I2C1CLK = 2u; /* HFINTOSC */
    I2C1BAUD = baud;
    I2C1CNTL = 0u;
    I2C1CNTH = 0u;
    I2C1CON0bits.EN = 1u;
    return MCU_HAL_OK;
}

static mcu_hal_status_t q35_i2c_error(void)
{
    if (I2C1ERRbits.BTOIF != 0u) {
        return MCU_HAL_ETIMEOUT;
    }
    if (I2C1ERRbits.BCLIF != 0u) {
        return MCU_HAL_ECOLLISION;
    }
    if (I2C1ERRbits.NACKIF != 0u) {
        return MCU_HAL_ENACK;
    }
    if (I2C1CON1bits.ACKSTAT != 0u) {
        return MCU_HAL_ENACK;
    }
    return MCU_HAL_OK;
}

static mcu_hal_status_t q35_i2c_abort(mcu_hal_status_t cause,
                                       const mcu_hal_deadline_t *deadline)
{
    mcu_hal_status_t poll_status;

    I2C1CON0bits.RSEN = 0u;
    if (I2C1STAT0bits.MMA != 0u) {
        I2C1CON0bits.S = 0u;
        while (I2C1STAT0bits.MMA != 0u) {
            poll_status = q35_deadline_poll(deadline);
            if (poll_status != MCU_HAL_OK) {
                break;
            }
        }
    }

    I2C1CON0bits.EN = 0u;
    if (q35_i2c_apply_profile() != MCU_HAL_OK) {
        /* EN is already clear. Do not advertise an unusable bus. */
        s_i2c_open = false;
    }
    s_i2c_busy = false;
    return cause;
}

static mcu_hal_status_t q35_i2c_wait_start(const mcu_hal_deadline_t *deadline)
{
    mcu_hal_status_t status;
    while (I2C1CON0bits.S != 0u) {
        status = q35_i2c_error();
        if (status != MCU_HAL_OK) {
            return status;
        }
        status = q35_deadline_poll(deadline);
        if (status != MCU_HAL_OK) {
            return status;
        }
    }
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_i2c_open(uint8_t bus,
                                   const mcu_hal_i2c_config_t *cfg)
{
    uint8_t fme;
    uint8_t baud;
    mcu_hal_status_t status;

    if (bus != 0u || cfg == NULL || cfg->frequency_hz == 0u) {
        return MCU_HAL_EINVAL;
    }
    if (!q35_hal_platform_is_ready() || !mcu_hal_time_is_bound()) {
        return MCU_HAL_ESTATE;
    }
    if (!mcu_hal_timeout_is_valid(cfg->timeout_ticks)) {
        return MCU_HAL_EINVAL;
    }
    if (s_i2c_open) {
        return MCU_HAL_EBUSY;
    }

    q35_i2c_select_profile(cfg->frequency_hz, &fme, &baud, &status);
    (void)fme;
    (void)baud;
    if (status != MCU_HAL_OK) {
        return status;
    }

    s_i2c_cfg = *cfg;
    status = q35_i2c_apply_profile();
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
    size_t write_index = 0u;
    size_t read_index = 0u;
    bool restart_pending;
    mcu_hal_status_t status;
    mcu_hal_deadline_t deadline;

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
    if (xfer->address < 0x08u || xfer->address > 0x77u) {
        return MCU_HAL_EINVAL;
    }
    if (xfer->write_length > 255u || xfer->read_length > 255u) {
        return MCU_HAL_ERANGE;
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
    I2C1ERR = 0u;
    I2C1ERRbits.BTOIF = 0u;
    I2C1ERRbits.BCLIF = 0u;
    I2C1ERRbits.NACKIF = 0u;
    restart_pending = xfer->write_length != 0u && xfer->read_length != 0u;

    if (I2C1STAT0bits.MMA != 0u) {
        return q35_i2c_abort(MCU_HAL_EBUSY, &deadline);
    }
    if (I2C1CON0bits.S != 0u) {
        return q35_i2c_abort(MCU_HAL_EBUSY, &deadline);
    }

    if (xfer->write_length != 0u) {
        I2C1ADB1 = (uint8_t)(xfer->address << 1);
        I2C1CNTL = (uint8_t)xfer->write_length;
        I2C1TXB = xfer->write_data[0];
        write_index = 1u;
        I2C1CON0bits.RSEN = restart_pending ? 1u : 0u;
        I2C1CON0bits.S = 1u;
        status = q35_i2c_wait_start(&deadline);
        if (status != MCU_HAL_OK) {
            return q35_i2c_abort(status, &deadline);
        }

        while (I2C1STAT0bits.MMA != 0u) {
            status = q35_i2c_error();
            if (status != MCU_HAL_OK) {
                return q35_i2c_abort(status, &deadline);
            }

            if (I2C1CON0bits.MDR != 0u) {
                if (restart_pending && write_index >= xfer->write_length) {
                    I2C1ADB1 = (uint8_t)((xfer->address << 1) | 1u);
                    I2C1CNTL = (uint8_t)xfer->read_length;
                    I2C1CON0bits.S = 1u;
                    status = q35_i2c_wait_start(&deadline);
                    if (status != MCU_HAL_OK) {
                        return q35_i2c_abort(status, &deadline);
                    }
                    I2C1CON0bits.RSEN = 0u;
                    restart_pending = false;
                } else if (I2C1STAT1bits.TXBE != 0u &&
                           write_index < xfer->write_length) {
                    I2C1TXB = xfer->write_data[write_index];
                    ++write_index;
                }
            }

            if (!restart_pending) {
                if (I2C1STAT1bits.RXBF != 0u && read_index < xfer->read_length) {
                    xfer->read_data[read_index] = I2C1RXB;
                    ++read_index;
                }
            }

            status = q35_deadline_poll(&deadline);
            if (status != MCU_HAL_OK) {
                return q35_i2c_abort(status, &deadline);
            }
        }
    } else {
        I2C1ADB1 = (uint8_t)((xfer->address << 1) | 1u);
        I2C1CNTL = (uint8_t)xfer->read_length;
        I2C1CON0bits.S = 1u;
        status = q35_i2c_wait_start(&deadline);
        if (status != MCU_HAL_OK) {
            return q35_i2c_abort(status, &deadline);
        }

        while (I2C1STAT0bits.MMA != 0u) {
            status = q35_i2c_error();
            if (status != MCU_HAL_OK) {
                return q35_i2c_abort(status, &deadline);
            }
            if (I2C1STAT1bits.RXBF != 0u && read_index < xfer->read_length) {
                xfer->read_data[read_index] = I2C1RXB;
                ++read_index;
            }
            status = q35_deadline_poll(&deadline);
            if (status != MCU_HAL_OK) {
                return q35_i2c_abort(status, &deadline);
            }
        }
    }

    if (xfer->read_length != 0u) {
        if (I2C1STAT1bits.RXBF != 0u && read_index < xfer->read_length) {
            xfer->read_data[read_index] = I2C1RXB;
            ++read_index;
        }
    }
    status = q35_i2c_error();
    if (status == MCU_HAL_OK) {
        status = q35_deadline_poll(&deadline);
    }
    if (status != MCU_HAL_OK) {
        return q35_i2c_abort(status, &deadline);
    }
    if (write_index != xfer->write_length || read_index != xfer->read_length) {
        return q35_i2c_abort(MCU_HAL_EIO, &deadline);
    }

    I2C1CON0bits.RSEN = 0u;
    s_i2c_busy = false;
    return MCU_HAL_OK;
}

void mcu_hal_i2c_close(uint8_t bus)
{
    if (bus == 0u) {
        I2C1CON0bits.EN = 0u;
        s_i2c_busy = false;
        s_i2c_open = false;
    }
}

mcu_hal_status_t mcu_hal_adc_open(uint8_t instance,
                                   const mcu_hal_adc_config_t *cfg)
{
    if (instance != 0u || cfg == NULL || cfg->reference_uv == 0u) {
        return MCU_HAL_EINVAL;
    }
    if (!q35_hal_platform_is_ready() || !mcu_hal_time_is_bound()) {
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

    s_adc_pin = UINT16_MAX;
    ADACT = 0u; /* Software trigger only; no inherited external trigger. */
    ADCON1 = 0u;
    ADCON2 = 0u; /* Basic conversion, no computation/accumulation mode. */
    ADCON3 = 0u;
    ADPRE = 0u;
    ADACQ = 32u; /* Reference profile: acquisition in ADC clock periods. */
    ADREF = 0x00u; /* ADNREF=VSS, ADPREF=VDD */
    ADCON0 = 0u;
    ADCON0bits.ADCS = 1u; /* dedicated conversion clock */
    ADCON0bits.ADFM = 1u; /* right aligned */
    ADCON0bits.ADON = 1u;
    s_adc_cfg = *cfg;
    s_adc_busy = false;
    s_adc_open = true;
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_adc_read_raw(uint8_t instance,
                                       uint8_t channel,
                                       uint16_t *raw)
{
    mcu_hal_status_t status;
    mcu_hal_deadline_t deadline;
    const q35_gpio_port_t *port;
    uint8_t mask;
    const uint8_t port_index = channel >> 3;
    const mcu_hal_gpio_t pin = Q35_GPIO_ENCODE(port_index, channel & 7u);

    if (instance != 0u || raw == NULL) {
        return MCU_HAL_EINVAL;
    }
    if (!s_adc_open) {
        return MCU_HAL_ESTATE;
    }
    if (s_adc_busy) {
        return MCU_HAL_EBUSY;
    }

    if (port_index >= sizeof(s_adc_port_masks) ||
        (s_adc_port_masks[port_index] & (uint8_t)(1u << (channel & 7u))) == 0u) {
        return MCU_HAL_ENOTSUP;
    }
    if (q35_gpio_reserved(pin) && pin != s_adc_pin) {
        return MCU_HAL_EBUSY;
    }
    status = q35_gpio_resolve(pin, &port, &mask);
    if (status != MCU_HAL_OK || port->ansel == NULL) {
        return MCU_HAL_ENOTSUP;
    }

    status = mcu_hal_deadline_start(&deadline, s_adc_cfg.timeout_ticks);
    if (status != MCU_HAL_OK) {
        return status;
    }

    s_adc_busy = true;
    s_adc_pin = pin;
    *port->tris |= mask;
    *port->wpu &= (uint8_t)~mask;
    *port->odcon &= (uint8_t)~mask;
    *port->ansel |= mask;
    ADPCH = channel;
    ADCON0bits.ADGO = 1u;
    while (ADCON0bits.ADGO != 0u) {
        status = q35_deadline_poll(&deadline);
        if (status != MCU_HAL_OK) {
            ADCON0bits.ADGO = 0u;
            s_adc_busy = false;
            return status;
        }
    }
    status = q35_deadline_poll(&deadline);
    if (status != MCU_HAL_OK) {
        s_adc_busy = false;
        return status;
    }
    /* ADGO is clear. Sequence the two volatile accesses explicitly. */
    const uint8_t low = ADRESL;
    const uint8_t high = ADRESH;
    *raw = (uint16_t)((((uint16_t)high << 8u) | low) & 0x03FFu);
    s_adc_busy = false;
    return MCU_HAL_OK;
}

void mcu_hal_adc_close(uint8_t instance)
{
    if (instance == 0u) {
        ADCON0bits.ADGO = 0u;
        ADCON0bits.ADON = 0u;
        s_adc_busy = false;
        s_adc_open = false;
        s_adc_pin = UINT16_MAX;
    }
}

mcu_hal_status_t mcu_hal_wdt_get_capability(mcu_hal_wdt_capability_t *cap)
{
    if (cap == NULL) {
        return MCU_HAL_EINVAL;
    }
    cap->enabled_at_boot = Q35_WDT_ENABLED_AT_BOOT != 0;
    cap->nominal_timeout_us = 0u;
    cap->windowed = false;
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_wdt_kick(void)
{
#if Q35_WDT_ENABLED_AT_BOOT
    CLRWDT();
    return MCU_HAL_OK;
#else
    return MCU_HAL_ESTATE;
#endif
}
