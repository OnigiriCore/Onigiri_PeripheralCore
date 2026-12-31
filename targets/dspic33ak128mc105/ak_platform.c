#include <xc.h>
#include <stdbool.h>
#include <stdint.h>
#include "ak_board.h"
#include "ak_platform.h"

static bool s_platform_ready;

static bool pps_matches(void)
{
    if (RPINR10bits.SDI1R != AK_SPI_SDI_RP) {
        return false;
    }
    if (RPINR10bits.SCK1R != AK_SPI_SCK_RP) {
        return false;
    }
    if (RPOR12bits.RP49R != AK_SPI_SDO_FUNCTION) {
        return false;
    }
    return RPOR12bits.RP50R == AK_SPI_SCK_FUNCTION;
}

void ak_hal_spi_cs_set(bool high)
{
    if (high) {
        LATD |= AK_SPI_CS_MASK;
    } else {
        LATD &= ~AK_SPI_CS_MASK;
    }
}

bool ak_hal_platform_is_ready(void)
{
    if (!s_platform_ready) {
        return false;
    }
    return pps_matches();
}

mcu_hal_status_t ak_hal_platform_initialize(void)
{
    if (ak_hal_platform_is_ready()) {
        return MCU_HAL_OK;
    }

    /* SPI1 RD0/RD1/RD2 and software CS RD3. */
    LATD |= AK_SPI_CS_MASK;
    ODCD &= ~(AK_SPI_CS_MASK | AK_SPI_SDO_MASK |
              AK_SPI_SCK_MASK | AK_SPI_SDI_MASK);
    TRISD &= ~(AK_SPI_CS_MASK | AK_SPI_SDO_MASK | AK_SPI_SCK_MASK);
    TRISD |= AK_SPI_SDI_MASK;

    /* Primary I2C1 pins RB3/RB4; external pull-ups required. */
    ANSELB &= ~UINT32_C(0x0018);
    TRISB |= UINT32_C(0x0018);
    ODCB |= UINT32_C(0x0018);
    CNPUB &= ~UINT32_C(0x0018);
    CNPDB &= ~UINT32_C(0x0018);

    /* ADC1 AN0 on RA2. */
    ANSELA |= AK_ADC1_AN0_MASK;
    TRISA |= AK_ADC1_AN0_MASK;

    RPCONbits.IOLOCK = 0u;
    RPINR10bits.SDI1R = AK_SPI_SDI_RP;
    RPINR10bits.SCK1R = AK_SPI_SCK_RP;
    RPOR12bits.RP49R = AK_SPI_SDO_FUNCTION;
    RPOR12bits.RP50R = AK_SPI_SCK_FUNCTION;
    RPCONbits.IOLOCK = 1u;

    s_platform_ready = pps_matches();
    return s_platform_ready ? MCU_HAL_OK : MCU_HAL_ESTATE;
}
