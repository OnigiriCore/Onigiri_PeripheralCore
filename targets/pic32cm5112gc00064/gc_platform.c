#include <xc.h>
#include <stdbool.h>
#include <stdint.h>
#include "pio/pic32cm5112gc00064.h"
#include "gc_board.h"
#include "gc_platform.h"

extern uint32_t SystemCoreClock;
static bool s_platform_ready;

static void enable_mclk(uint32_t id)
{
    MCLK_REGS->MCLK_CLKMSK[id / 32u] |=
        UINT32_C(1) << (id % 32u);
}

static void configure_mux(uint8_t group,
                          uint8_t pin,
                          uint8_t mux,
                          bool input,
                          bool output,
                          bool open_drain)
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
        (input ? PORT_PINCFG_INEN_Msk : 0u) |
        (open_drain ? PORT_PINCFG_ODRAIN_Msk : 0u);
    if (output) {
        port->PORT_DIRSET = bit;
    } else {
        port->PORT_DIRCLR = bit;
    }
}

void gc_hal_spi_cs_set(bool high)
{
    if (high) {
        PORT_REGS->GROUP[1].PORT_OUTSET = UINT32_C(1) << 7u;
    } else {
        PORT_REGS->GROUP[1].PORT_OUTCLR = UINT32_C(1) << 7u;
    }
}

bool gc_hal_platform_is_ready(void)
{
    return s_platform_ready;
}

mcu_hal_status_t gc_hal_platform_initialize(void)
{
    if (s_platform_ready) {
        return MCU_HAL_OK;
    }

    if ((OSCCTRL_REGS->OSCCTRL_SYNCBUSY &
         OSCCTRL_SYNCBUSY_DFLLENABLE_Msk) != 0u) {
        return MCU_HAL_EBUSY;
    }
    OSCCTRL_REGS->OSCCTRL_DFLLCTRLA =
        (OSCCTRL_REGS->OSCCTRL_DFLLCTRLA |
         OSCCTRL_DFLLCTRLA_ENABLE_Msk) &
        ~OSCCTRL_DFLLCTRLA_ONDEMAND_Msk;
    if ((OSCCTRL_REGS->OSCCTRL_STATUS &
         OSCCTRL_STATUS_DFLLRDY_Msk) == 0u) {
        return MCU_HAL_EBUSY;
    }
    if ((OSCCTRL_REGS->OSCCTRL_STATUS &
         OSCCTRL_STATUS_DFLLFAIL_Msk) != 0u) {
        return MCU_HAL_EIO;
    }
    if ((GCLK_REGS->GCLK_SYNCBUSY &
         GCLK_SYNCBUSY_GENCTRL0_Msk) != 0u) {
        return MCU_HAL_EBUSY;
    }

    GCLK_REGS->GCLK_GENCTRL[0] =
        GCLK_GENCTRL_SRC_DFLL48M |
        GCLK_GENCTRL_DIV(1u) |
        GCLK_GENCTRL_IDC_Msk |
        GCLK_GENCTRL_GENEN_Msk;
    if ((GCLK_REGS->GCLK_SYNCBUSY &
         GCLK_SYNCBUSY_GENCTRL0_Msk) != 0u) {
        return MCU_HAL_EBUSY;
    }
    SystemCoreClock = PIC32CM_GC_CORE_CLOCK_HZ;

    enable_mclk(SERCOM4_MCLK_ID_APB);
    enable_mclk(SERCOM5_MCLK_ID_APB);
    enable_mclk(ADC_MCLK_ID_APB);
    GCLK_REGS->GCLK_PCHCTRL[SERCOM4_GCLK_ID_CORE] =
        GCLK_PCHCTRL_GEN_GCLK0 | GCLK_PCHCTRL_CHEN_Msk;
    GCLK_REGS->GCLK_PCHCTRL[SERCOM5_GCLK_ID_CORE] =
        GCLK_PCHCTRL_GEN_GCLK0 | GCLK_PCHCTRL_CHEN_Msk;
    GCLK_REGS->GCLK_PCHCTRL[ADC_GCLK_ID] =
        GCLK_PCHCTRL_GEN_GCLK0 | GCLK_PCHCTRL_CHEN_Msk;

    /* SPI4: PA03 MOSI/PAD0, PA04 SCK/PAD1, PA05 MISO/PAD2. */
    configure_mux(0u, 3u, MUX_PA03D_SERCOM4_PAD0, false, true, false);
    configure_mux(0u, 4u, MUX_PA04D_SERCOM4_PAD1, false, true, false);
    configure_mux(0u, 5u, MUX_PA05D_SERCOM4_PAD2, true, false, false);

    /* Software CS PB07: establish inactive high before output direction. */
    PORT_REGS->GROUP[1].PORT_OUTSET = UINT32_C(1) << 7u;
    PORT_REGS->GROUP[1].PORT_PINCFG[7] = 0u;
    PORT_REGS->GROUP[1].PORT_DIRSET = UINT32_C(1) << 7u;

    /* I2C5: PB03 SDA/PAD0, PB04 SCL/PAD1, external pull-ups required. */
    configure_mux(1u, 3u, MUX_PB03D_SERCOM5_PAD0, true, false, true);
    configure_mux(1u, 4u, MUX_PB04D_SERCOM5_PAD1, true, false, true);

    /* ADC channel 4 on PA07. */
    configure_mux(0u, 7u, MUX_PA07B_ADC_ADC0_AIN4,
                  false, false, false);

    s_platform_ready =
        (GCLK_REGS->GCLK_PCHCTRL[SERCOM4_GCLK_ID_CORE] &
         GCLK_PCHCTRL_CHEN_Msk) != 0u &&
        (GCLK_REGS->GCLK_PCHCTRL[SERCOM5_GCLK_ID_CORE] &
         GCLK_PCHCTRL_CHEN_Msk) != 0u &&
        (GCLK_REGS->GCLK_PCHCTRL[ADC_GCLK_ID] &
         GCLK_PCHCTRL_CHEN_Msk) != 0u;
    return s_platform_ready ? MCU_HAL_OK : MCU_HAL_ESTATE;
}
