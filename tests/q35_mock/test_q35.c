#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "xc.h"
#include "q35_board.h"
#include "q35_platform.h"
#include "mcu_hal/adc.h"
#include "mcu_hal/capability.h"
#include "mcu_hal/gpio.h"
#include "mcu_hal/i2c.h"
#include "mcu_hal/spi.h"
#include "mcu_hal/time.h"
#include "mcu_hal/wdt.h"

typedef enum {
    HOOK_NONE = 0,
    HOOK_ADC_COMPLETE,
    HOOK_I2C_COLLISION
} hook_t;

typedef struct {
    mcu_hal_tick_t tick;
    mcu_hal_tick_t step;
    hook_t hook;
    unsigned hook_after_calls;
    unsigned calls;
} fake_clock_t;

static fake_clock_t *s_clock;

static mcu_hal_tick_t fake_now(void)
{
    fake_clock_t *clock = s_clock;
    mcu_hal_tick_t now = clock->tick;
    ++clock->calls;
    if (clock->calls >= clock->hook_after_calls) {
        if (clock->hook == HOOK_ADC_COMPLETE) {
            ADCON0bits.ADGO = 0u;
            ADRESH = 0x02u;
            ADRESL = 0x34u;
            clock->hook = HOOK_NONE;
        } else if (clock->hook == HOOK_I2C_COLLISION) {
            I2C1ERRbits.BCLIF = 1u;
            clock->hook = HOOK_NONE;
        }
    }
    clock->tick += clock->step;
    return now;
}

static void test_platform(void)
{
    INTCON0bits.GIE = 1u;
    assert(q35_hal_platform_initialize() == MCU_HAL_OK);
    assert(q35_hal_platform_is_ready());
    assert(PPSLOCKbits.PPSLOCKED == 1u);
    assert(INTCON0bits.GIE == 1u);
    assert(RC2PPS == Q35_SPI1_SDO_PPS);
    assert(RC6PPS == Q35_SPI1_SCK_PPS);
    assert(SPI1SDIPPS == Q35_PPS_INPUT_RC5);
    assert(RC3PPS == Q35_I2C1_SCL_PPS);
    assert(RC4PPS == Q35_I2C1_SDA_PPS);
    assert(I2C1SCLPPS == Q35_PPS_INPUT_RC3);
    assert(I2C1SDAPPS == Q35_PPS_INPUT_RC4);
    assert((LATA & (1u << 5)) != 0u);
    assert((ODCONC & ((1u << 3) | (1u << 4))) == ((1u << 3) | (1u << 4)));
}

static void test_gpio(void)
{
    mcu_hal_gpio_config_t cfg = {
        MCU_HAL_GPIO_OUTPUT, MCU_HAL_GPIO_PUSH_PULL, false, false, true
    };
    bool level = false;
    mcu_hal_gpio_t ra0 = Q35_GPIO_ENCODE(Q35_PORT_A, 0u);

    assert(mcu_hal_gpio_configure(ra0, &cfg) == MCU_HAL_OK);
    assert((LATA & 0x01u) != 0u);
    assert((TRISA & 0x01u) == 0u);
    assert((ANSELA & 0x01u) == 0u);
    assert(mcu_hal_gpio_write(ra0, false) == MCU_HAL_OK);
    assert((LATA & 0x01u) == 0u);
    PORTA |= 0x01u;
    assert(mcu_hal_gpio_read(ra0, &level) == MCU_HAL_OK && level);
    assert(mcu_hal_gpio_configure(Q35_GPIO_SPI_SDO, &cfg) == MCU_HAL_EBUSY);
}

static void test_spi(fake_clock_t *clock)
{
    mcu_hal_spi_config_t cfg = {
        1000000UL, MCU_HAL_SPI_MODE0, MCU_HAL_SPI_MSB_FIRST,
        MCU_HAL_SPI_CS_SOFTWARE, Q35_GPIO_SPI_CS, 4u
    };
    uint8_t tx = 0x5Au;
    uint8_t rx = 0u;
    mcu_hal_spi_transfer_t xfer = { &tx, &rx, 1u, 0xFFu };

    assert(mcu_hal_spi_open(0u, &cfg) == MCU_HAL_OK);
    assert(SPI1BAUD == 31u);
    assert(SPI1CON0bits.MST == 1u);
    assert(SPI1CON1bits.CKP == 0u && SPI1CON1bits.CKE == 1u);

    PIR6bits.SPI1RXIF = 1u;
    SPI1RXB = 0xA5u;
    assert(mcu_hal_spi_transfer(0u, &xfer) == MCU_HAL_OK);
    assert(rx == 0xA5u);
    assert((LATA & (1u << 5)) != 0u);

    PIR6bits.SPI1RXIF = 0u;
    clock->tick = 0u;
    clock->step = 1u;
    clock->hook = HOOK_NONE;
    clock->calls = 0u;
    assert(mcu_hal_spi_transfer(0u, &xfer) == MCU_HAL_ETIMEOUT);
    assert((LATA & (1u << 5)) != 0u);
    mcu_hal_spi_close(0u);

    /* External ownership means the SPI backend never changes the CS line. */
    cfg.cs_owner = MCU_HAL_SPI_CS_EXTERNAL;
    cfg.chip_select = 0u;
    LATA &= (uint8_t)~(1u << 5);
    PIR6bits.SPI1RXIF = 1u;
    SPI1RXB = 0x3Cu;
    assert(mcu_hal_spi_open(0u, &cfg) == MCU_HAL_OK);
    assert(mcu_hal_spi_transfer(0u, &xfer) == MCU_HAL_OK);
    assert((LATA & (1u << 5)) == 0u);
    mcu_hal_spi_close(0u);
    assert((LATA & (1u << 5)) == 0u);
}

static void test_i2c_profiles_and_recovery(fake_clock_t *clock)
{
    mcu_hal_i2c_config_t cfg = { 100000UL, 5u };
    uint8_t data = 0x11u;
    mcu_hal_i2c_transfer_t xfer = { 0x50u, &data, 1u, NULL, 0u };

    assert(mcu_hal_i2c_open(0u, &cfg) == MCU_HAL_OK);
    assert(I2C1BAUD == 159u && I2C1CON3 == 4u);

    clock->tick = 0u;
    clock->step = 1u;
    clock->hook = HOOK_I2C_COLLISION;
    clock->hook_after_calls = 2u;
    clock->calls = 0u;
    assert(mcu_hal_i2c_transfer(0u, &xfer) == MCU_HAL_ECOLLISION);
    assert(I2C1CON0bits.EN == 1u); /* peripheral reinitialized after abort */
    mcu_hal_i2c_close(0u);

    cfg.frequency_hz = 400000UL;
    assert(mcu_hal_i2c_open(0u, &cfg) == MCU_HAL_OK);
    assert(I2C1BAUD == 39u && I2C1CON3 == 4u);
    mcu_hal_i2c_close(0u);

    cfg.frequency_hz = 1000000UL;
    assert(mcu_hal_i2c_open(0u, &cfg) == MCU_HAL_OK);
    assert(I2C1BAUD == 3u && I2C1CON3 == 8u);
    mcu_hal_i2c_close(0u);
}

static void test_adc(fake_clock_t *clock)
{
    mcu_hal_adc_config_t cfg = { MCU_HAL_ADC_REF_VDD, 3300000UL, 4u };
    uint16_t raw = 0u;

    assert(mcu_hal_adc_open(0u, &cfg) == MCU_HAL_OK);
    assert(ADREF == 0u && ADCON0bits.ADCS == 1u &&
           ADCON0bits.ADFM == 1u && ADCON0bits.ADON == 1u);
    assert(ADACQ == 32u && ADPRE == 0u && ADACT == 0u);
    raw = 0x5678u;
    assert(mcu_hal_adc_read_raw(0u, 0x30u, &raw) == MCU_HAL_ENOTSUP);
    assert(mcu_hal_adc_read_raw(0u, 0x3Bu, &raw) == MCU_HAL_ENOTSUP);
    assert(mcu_hal_adc_read_raw(0u, 0x12u, &raw) == MCU_HAL_EBUSY);
    assert(raw == 0x5678u && ADCON0bits.ADGO == 0u);
    clock->tick = 0u;
    clock->step = 1u;
    clock->hook = HOOK_ADC_COMPLETE;
    clock->hook_after_calls = 2u;
    clock->calls = 0u;
    assert(mcu_hal_adc_read_raw(0u, 3u, &raw) == MCU_HAL_OK);
    assert(raw == 0x234u);
    assert((TRISA & 8u) != 0u && (ANSELA & 8u) != 0u && (WPUA & 8u) == 0u);
    assert(mcu_hal_gpio_write(Q35_GPIO_ENCODE(Q35_PORT_A, 3u), true) == MCU_HAL_EBUSY);
    mcu_hal_adc_close(0u);
}

static void test_wdt(void)
{
    mcu_hal_wdt_capability_t cap;
    assert(mcu_hal_wdt_get_capability(&cap) == MCU_HAL_OK);
    assert(!cap.enabled_at_boot && cap.nominal_timeout_us == 0u && !cap.windowed);
    assert(mcu_hal_wdt_kick() == MCU_HAL_ESTATE);
}

static void test_spi_ready_deadline(fake_clock_t *clock)
{
    uint8_t rx[16] = {0};
    mcu_hal_spi_config_t cfg = {
        1000000UL, MCU_HAL_SPI_MODE0, MCU_HAL_SPI_MSB_FIRST,
        MCU_HAL_SPI_CS_SOFTWARE, Q35_GPIO_SPI_CS, 4u
    };
    mcu_hal_spi_transfer_t transfer = {NULL, rx, sizeof(rx), 0xFFu};
    clock->hook = HOOK_NONE;
    clock->step = 1u;
    assert(mcu_hal_spi_open(0u, &cfg) == MCU_HAL_OK);
    PIR6bits.SPI1RXIF = 1u;
    assert(mcu_hal_spi_transfer(0u, &transfer) == MCU_HAL_ETIMEOUT);
    assert((LATA & (1u << 5)) != 0u);
    mcu_hal_spi_close(0u);
}

int main(void)
{
    fake_clock_t clock = { 0u, 1u, HOOK_NONE, 0u, 0u };
    mcu_hal_time_source_t source = { fake_now, 1000u };

    mock_regs_reset();
    s_clock = &clock;
    assert(mcu_hal_time_bind(&source) == MCU_HAL_OK);
    test_platform();
    assert(mcu_hal_capabilities()->monotonic_time);
    assert(mcu_hal_capabilities()->time_resolution_us == 1000u);
    test_gpio();
    test_spi_ready_deadline(&clock);
    test_spi(&clock);
    test_i2c_profiles_and_recovery(&clock);
    test_adc(&clock);
    test_wdt();
    puts("Q35 mock behavioral tests: PASS");
    return 0;
}
