#include <xc.h>
#include <stdbool.h>
#include <stdint.h>
#include "q35_board.h"
#include "q35_platform.h"

#define Q35_SPI_OUTPUT_MASK ((uint8_t)((1u << 2) | (1u << 6)))
#define Q35_SPI_INPUT_MASK  ((uint8_t)(1u << 5))
#define Q35_I2C_MASK        ((uint8_t)((1u << 3) | (1u << 4)))
#define Q35_SPI_CS_MASK     ((uint8_t)(1u << 5))

static bool s_platform_ready;

static bool q35_pps_matches(void)
{
    return RC2PPS == Q35_SPI1_SDO_PPS &&
           RC6PPS == Q35_SPI1_SCK_PPS &&
           SPI1SDIPPS == Q35_PPS_INPUT_RC5 &&
           RC3PPS == Q35_I2C1_SCL_PPS &&
           RC4PPS == Q35_I2C1_SDA_PPS &&
           I2C1SCLPPS == Q35_PPS_INPUT_RC3 &&
           I2C1SDAPPS == Q35_PPS_INPUT_RC4;
}

bool q35_hal_platform_is_ready(void)
{
    return s_platform_ready && q35_pps_matches() &&
           PPSLOCKbits.PPSLOCKED != 0u;
}

mcu_hal_status_t q35_hal_platform_initialize(void)
{
    bool gie_was_enabled;

    if (q35_hal_platform_is_ready()) {
        return MCU_HAL_OK;
    }

    /* PPS1WAY=ON means a conflicting locked profile is terminal until reset. */
    if (PPSLOCKbits.PPSLOCKED != 0u) {
        return MCU_HAL_ESTATE;
    }

    /* Establish safe output levels before changing direction or PPS ownership. */
    LATA |= Q35_SPI_CS_MASK;
    ANSELA &= (uint8_t)~Q35_SPI_CS_MASK;
    ODCONA &= (uint8_t)~Q35_SPI_CS_MASK;
    TRISA &= (uint8_t)~Q35_SPI_CS_MASK;

    /* SPI1: RC2=SDO, RC5=SDI, RC6=SCK. */
    ANSELC &= (uint8_t)~(Q35_SPI_OUTPUT_MASK | Q35_SPI_INPUT_MASK | Q35_I2C_MASK);
    ODCONC &= (uint8_t)~(Q35_SPI_OUTPUT_MASK | Q35_SPI_INPUT_MASK);
    TRISC &= (uint8_t)~Q35_SPI_OUTPUT_MASK;
    TRISC |= Q35_SPI_INPUT_MASK;

    /* I2C1: RC3=SCL, RC4=SDA, external pull-ups required. */
    LATC |= Q35_I2C_MASK;
    ODCONC |= Q35_I2C_MASK;
    WPUC &= (uint8_t)~Q35_I2C_MASK;
    INLVLC |= Q35_I2C_MASK;
    SLRCONC |= Q35_I2C_MASK;
    TRISC &= (uint8_t)~Q35_I2C_MASK;

    gie_was_enabled = INTCON0bits.GIE != 0u;
    INTCON0bits.GIE = 0u;

    /* PPS is already unlocked after reset; configure, then consume the one-way lock. */
    RC2PPS = Q35_SPI1_SDO_PPS;
    RC6PPS = Q35_SPI1_SCK_PPS;
    SPI1SDIPPS = Q35_PPS_INPUT_RC5;
    RC3PPS = Q35_I2C1_SCL_PPS;
    RC4PPS = Q35_I2C1_SDA_PPS;
    I2C1SCLPPS = Q35_PPS_INPUT_RC3;
    I2C1SDAPPS = Q35_PPS_INPUT_RC4;

    PPSLOCK = 0x55u;
    PPSLOCK = 0xAAu;
    PPSLOCKbits.PPSLOCKED = 1u;

    INTCON0bits.GIE = gie_was_enabled ? 1u : 0u;

    s_platform_ready = q35_pps_matches() && PPSLOCKbits.PPSLOCKED != 0u;
    return s_platform_ready ? MCU_HAL_OK : MCU_HAL_ESTATE;
}
