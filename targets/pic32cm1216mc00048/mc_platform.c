#include <xc.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "pio/pic32cm1216mc00048.h"
#include "mc_board.h"
#include "mc_platform.h"

static bool s_platform_ready;

static void configure_mux(uint8_t group,
                          uint8_t pin,
                          uint8_t mux,
                          bool input,
                          bool output)
{
    port_group_registers_t *const port = &PORT_REGS->GROUP[group];
    const uint8_t pmux_index = (uint8_t)(pin >> 1u);
    const uint8_t shift = (uint8_t)((pin & 1u) * 4u);
    const uint8_t mask = (uint8_t)(UINT8_C(0x0F) << shift);
    const uint32_t bit = UINT32_C(1) << pin;

    port->PORT_PMUX[pmux_index] =
        (uint8_t)((port->PORT_PMUX[pmux_index] & (uint8_t)~mask) |
                  (uint8_t)(mux << shift));
    port->PORT_PINCFG[pin] =
        PORT_PINCFG_PMUXEN_Msk |
        (input ? PORT_PINCFG_INEN_Msk : 0u);
    if (output) {
        port->PORT_DIRSET = bit;
    } else {
        port->PORT_DIRCLR = bit;
    }
}

static mcu_hal_gpio_config_t s_status_gpio_config;
static bool s_status_gpio_configured;

void mc_hal_pwm_route(bool peripheral, bool high_z, bool level)
{
    port_group_registers_t *const port = &PORT_REGS->GROUP[0];
    const uint32_t bit = UINT32_C(1) << 8u;
    if (peripheral) {
        configure_mux(0u, 8u, MUX_PA08E_TCC0_WO0, false, true);
        return;
    }
    port->PORT_PINCFG[8] = 0u;
    if (high_z) {
        port->PORT_DIRCLR = bit;
        return;
    }
    if (level) { port->PORT_OUTSET = bit; }
    else { port->PORT_OUTCLR = bit; }
    port->PORT_DIRSET = bit;
}

static bool mc_status_token(mcu_hal_gpio_t pin)
{
    return pin == PIC32CM_MC_GPIO_STATUS;
}

mcu_hal_status_t mc_hal_gpio_configure_token(
    mcu_hal_gpio_t pin, const mcu_hal_gpio_config_t *cfg)
{
    port_group_registers_t *const port = &PORT_REGS->GROUP[0];
    const uint8_t index = PIC32CM_MC_GPIO_STATUS_PIN;
    const uint32_t bit = UINT32_C(1) << PIC32CM_MC_GPIO_STATUS_PIN;
    uint8_t pincfg = 0u;

    if (cfg == NULL || !mc_status_token(pin)) {
        return cfg == NULL ? MCU_HAL_EINVAL : MCU_HAL_ENOTSUP;
    }
    if (cfg->analog || (cfg->pull_up && cfg->direction == MCU_HAL_GPIO_OUTPUT)) {
        return MCU_HAL_ENOTSUP;
    }
    if (cfg->initial_level) { port->PORT_OUTSET = bit; }
    else { port->PORT_OUTCLR = bit; }
    if (cfg->direction == MCU_HAL_GPIO_INPUT) {
        pincfg |= PORT_PINCFG_INEN_Msk;
        if (cfg->pull_up) {
            port->PORT_OUTSET = bit;
            pincfg |= PORT_PINCFG_PULLEN_Msk;
        }
        port->PORT_DIRCLR = bit;
    } else if (cfg->drive == MCU_HAL_GPIO_OPEN_DRAIN) {
        if (cfg->initial_level) { port->PORT_DIRCLR = bit; }
        else { port->PORT_DIRSET = bit; }
    } else {
        port->PORT_DIRSET = bit;
    }
    port->PORT_PINCFG[index] = pincfg;
    s_status_gpio_config = *cfg;
    s_status_gpio_configured = true;
    return MCU_HAL_OK;
}

mcu_hal_status_t mc_hal_gpio_write_token(mcu_hal_gpio_t pin, bool level)
{
    port_group_registers_t *const port = &PORT_REGS->GROUP[0];
    const uint32_t bit = UINT32_C(1) << PIC32CM_MC_GPIO_STATUS_PIN;
    if (!mc_status_token(pin)) { return MCU_HAL_ENOTSUP; }
    if (!s_status_gpio_configured ||
        s_status_gpio_config.direction != MCU_HAL_GPIO_OUTPUT) { return MCU_HAL_ESTATE; }
    if (s_status_gpio_config.drive == MCU_HAL_GPIO_OPEN_DRAIN) {
        if (level) { port->PORT_DIRCLR = bit; }
        else { port->PORT_OUTCLR = bit; port->PORT_DIRSET = bit; }
    } else if (level) { port->PORT_OUTSET = bit; }
    else { port->PORT_OUTCLR = bit; }
    return MCU_HAL_OK;
}

mcu_hal_status_t mc_hal_gpio_read_token(mcu_hal_gpio_t pin, bool *level)
{
    const uint32_t bit = UINT32_C(1) << PIC32CM_MC_GPIO_STATUS_PIN;
    if (level == NULL) { return MCU_HAL_EINVAL; }
    if (!mc_status_token(pin)) { return MCU_HAL_ENOTSUP; }
    if (!s_status_gpio_configured) { return MCU_HAL_ESTATE; }
    *level = (PORT_REGS->GROUP[0].PORT_IN & bit) != 0u;
    return MCU_HAL_OK;
}

void mc_hal_spi_cs_set(bool high)
{
    if (high) {
        PORT_REGS->GROUP[0].PORT_OUTSET = UINT32_C(1) << 15u;
    } else {
        PORT_REGS->GROUP[0].PORT_OUTCLR = UINT32_C(1) << 15u;
    }
}

bool mc_hal_platform_is_ready(void)
{
    return s_platform_ready;
}

mcu_hal_status_t mc_hal_platform_initialize(void)
{
    if (s_platform_ready) {
        return MCU_HAL_OK;
    }

    MCLK_REGS->MCLK_APBCMASK |=
        MCLK_APBCMASK_SERCOM0_Msk | MCLK_APBCMASK_SERCOM1_Msk |
        MCLK_APBCMASK_ADC0_Msk | MCLK_APBCMASK_TCC0_Msk;
    GCLK_REGS->GCLK_PCHCTRL[SERCOM0_GCLK_ID_CORE] =
        GCLK_PCHCTRL_GEN_GCLK0 | GCLK_PCHCTRL_CHEN_Msk;
    GCLK_REGS->GCLK_PCHCTRL[SERCOM1_GCLK_ID_CORE] =
        GCLK_PCHCTRL_GEN_GCLK0 | GCLK_PCHCTRL_CHEN_Msk;
    GCLK_REGS->GCLK_PCHCTRL[ADC0_GCLK_ID] =
        GCLK_PCHCTRL_GEN_GCLK0 | GCLK_PCHCTRL_CHEN_Msk;
    GCLK_REGS->GCLK_PCHCTRL[TCC0_GCLK_ID] =
        GCLK_PCHCTRL_GEN_GCLK0 | GCLK_PCHCTRL_CHEN_Msk;

    mc_hal_pwm_route(false, true, false);

    /* SPI0: PA04 MOSI/PAD0, PA05 SCK/PAD1, PA06 MISO/PAD2. */
    configure_mux(0u, 4u, MUX_PA04D_SERCOM0_PAD0, false, true);
    configure_mux(0u, 5u, MUX_PA05D_SERCOM0_PAD1, false, true);
    configure_mux(0u, 6u, MUX_PA06D_SERCOM0_PAD2, true, false);

    /* Software CS PA15: establish inactive high before output direction. */
    PORT_REGS->GROUP[0].PORT_OUTSET = UINT32_C(1) << 15u;
    PORT_REGS->GROUP[0].PORT_PINCFG[15] = 0u;
    PORT_REGS->GROUP[0].PORT_DIRSET = UINT32_C(1) << 15u;

    /* I2C1: PA16 SDA/PAD0, PA17 SCL/PAD1; external pull-ups required. */
    configure_mux(0u, 16u, MUX_PA16C_SERCOM1_PAD0, true, false);
    configure_mux(0u, 17u, MUX_PA17C_SERCOM1_PAD1, true, false);

    /* ADC0 AIN0 on PA02. */
    configure_mux(0u, 2u, MUX_PA02B_ADC0_AIN0, false, false);

    s_platform_ready =
        (GCLK_REGS->GCLK_PCHCTRL[SERCOM0_GCLK_ID_CORE] &
         GCLK_PCHCTRL_CHEN_Msk) != 0u &&
        (GCLK_REGS->GCLK_PCHCTRL[SERCOM1_GCLK_ID_CORE] &
         GCLK_PCHCTRL_CHEN_Msk) != 0u &&
        (GCLK_REGS->GCLK_PCHCTRL[ADC0_GCLK_ID] &
         GCLK_PCHCTRL_CHEN_Msk) != 0u &&
        (GCLK_REGS->GCLK_PCHCTRL[TCC0_GCLK_ID] &
         GCLK_PCHCTRL_CHEN_Msk) != 0u;
    return s_platform_ready ? MCU_HAL_OK : MCU_HAL_ESTATE;
}
