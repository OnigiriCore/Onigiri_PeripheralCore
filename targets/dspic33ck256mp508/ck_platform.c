#include <xc.h>
#include <stdbool.h>
#include <stdint.h>
#include "ck_board.h"
#include "ck_platform.h"

static bool s_platform_ready;

static bool ck_pps_matches(void)
{
    if (RPINR20bits.SCK1R != CK_SPI1_SCK_RP) {
        return false;
    }
    if (RPINR20bits.SDI1R != CK_SPI1_SDI_RP) {
        return false;
    }
    if (RPOR20bits.RP72R != CK_SPI1_SCK_FUNCTION) {
        return false;
    }
    return RPOR19bits.RP70R == CK_SPI1_SDO_FUNCTION;
}

bool ck_hal_platform_is_ready(void)
{
    if (!s_platform_ready) {
        return false;
    }
    return ck_pps_matches();
}

mcu_hal_status_t ck_hal_platform_initialize(void)
{
    if (ck_hal_platform_is_ready()) {
        return MCU_HAL_OK;
    }

    /* PWM1H fixed RB14 starts high-impedance until the PWM backend opens. */
    ANSELB &= (uint16_t)~CK_PWM1H_MASK;
    TRISB |= CK_PWM1H_MASK;

    /* Status GPIO RD3 starts low and push-pull; header location remains HIL-open. */
    LATD &= (uint16_t)~CK_GPIO_STATUS_MASK;
    ANSELD &= (uint16_t)~CK_GPIO_STATUS_MASK;
    ODCD &= (uint16_t)~CK_GPIO_STATUS_MASK;
    TRISD &= (uint16_t)~CK_GPIO_STATUS_MASK;

    /* LAT first prevents a low-going glitch when RD2 becomes an output. */
    LATD |= CK_SPI_CS_MASK;
    ANSELD &= (uint16_t)~(CK_SPI_CS_MASK | CK_SPI_SDO_MASK |
                          CK_SPI_SDI_MASK | CK_SPI_SCK_MASK);
    ODCD &= (uint16_t)~(CK_SPI_CS_MASK | CK_SPI_SDO_MASK |
                        CK_SPI_SDI_MASK | CK_SPI_SCK_MASK);
    TRISD &= (uint16_t)~(CK_SPI_CS_MASK | CK_SPI_SDO_MASK |
                         CK_SPI_SCK_MASK);
    TRISD |= CK_SPI_SDI_MASK;

    __builtin_write_RPCON(UINT16_C(0x0000));
    RPINR20bits.SCK1R = CK_SPI1_SCK_RP;
    RPINR20bits.SDI1R = CK_SPI1_SDI_RP;
    RPOR20bits.RP72R = CK_SPI1_SCK_FUNCTION;
    RPOR19bits.RP70R = CK_SPI1_SDO_FUNCTION;
    __builtin_write_RPCON(UINT16_C(0x0800));

    s_platform_ready = ck_pps_matches();
    return s_platform_ready ? MCU_HAL_OK : MCU_HAL_ESTATE;
}
