#include <xc.h>
#include <stdbool.h>
#include <stdint.h>
#include "pio/pic32cm2532jh01048.h"
#include "jh_board.h"
#include "jh_platform.h"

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

void jh_hal_spi_cs_set(bool high)
{
    if (high) {
        PORT_REGS->GROUP[0].PORT_OUTSET = UINT32_C(1) << 15u;
    } else {
        PORT_REGS->GROUP[0].PORT_OUTCLR = UINT32_C(1) << 15u;
    }
}

bool jh_hal_platform_is_ready(void)
{
    return s_platform_ready;
}

mcu_hal_status_t jh_hal_platform_initialize(void)
{
    if (s_platform_ready) {
        return MCU_HAL_OK;
    }

    MCLK_REGS->MCLK_APBCMASK |=
        MCLK_APBCMASK_SERCOM0_Msk | MCLK_APBCMASK_SERCOM1_Msk | MCLK_APBCMASK_ADC0_Msk;
    GCLK_REGS->GCLK_PCHCTRL[SERCOM0_GCLK_ID_CORE] =
        GCLK_PCHCTRL_GEN_GCLK0 | GCLK_PCHCTRL_CHEN_Msk;
    GCLK_REGS->GCLK_PCHCTRL[SERCOM1_GCLK_ID_CORE] =
        GCLK_PCHCTRL_GEN_GCLK0 | GCLK_PCHCTRL_CHEN_Msk;
    GCLK_REGS->GCLK_PCHCTRL[ADC0_GCLK_ID] =
        GCLK_PCHCTRL_GEN_GCLK0 | GCLK_PCHCTRL_CHEN_Msk;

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
         GCLK_PCHCTRL_CHEN_Msk) != 0u;
    return s_platform_ready ? MCU_HAL_OK : MCU_HAL_ESTATE;
}
