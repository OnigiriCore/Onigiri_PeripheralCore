#ifndef CK_BOARD_H
#define CK_BOARD_H

#include <stdint.h>
#include "mcu_hal/gpio.h"

/*
 * dsPIC33CK256MP508 Curiosity-style reference compile profile.
 * The reference image stays on the 8 MHz FRC clock, so FCY is 4 MHz.
 * Confirm the real oscillator, pinout, voltage domain, and peripheral wiring
 * before flash/HIL.
 */
#if defined(CK_NATIVE_TOUCH)
#define CK_FOSC_HZ UINT32_C(32000000)
#define CK_FCY_HZ UINT32_C(16000000)
#else
#define CK_FOSC_HZ UINT32_C(8000000)
#define CK_FCY_HZ UINT32_C(4000000)
#endif

/* Opaque board token reserved for the SPI1 software chip-select on RD2. */
#define CK_GPIO_SPI_CS ((mcu_hal_gpio_t)UINT16_C(0x0100))

/* Curiosity reference SPI1 PPS profile: RD6/RP70, RD7/RP71, RD8/RP72. */
#define CK_SPI1_SDO_RP UINT16_C(70)
#define CK_SPI1_SDI_RP UINT16_C(71)
#define CK_SPI1_SCK_RP UINT16_C(72)
#define CK_SPI1_SDO_FUNCTION UINT16_C(5)
#define CK_SPI1_SCK_FUNCTION UINT16_C(6)

#define CK_SPI_CS_MASK UINT16_C(0x0004)
#define CK_SPI_SDO_MASK UINT16_C(0x0040)
#define CK_SPI_SDI_MASK UINT16_C(0x0080)
#define CK_SPI_SCK_MASK UINT16_C(0x0100)
#define CK_GPIO_STATUS ((mcu_hal_gpio_t)UINT16_C(0x0101)) /* RD3 */
#define CK_GPIO_STATUS_MASK UINT16_C(0x0008)
#define CK_PWM1H_MASK UINT16_C(0x4000) /* RB14 / RP46 fixed PWM1H */

/* This image uses FWDTEN=ON_SW and leaves WDTCON.ON clear after reset. */
#define CK_WDT_ENABLED_AT_BOOT 0
#define CK_WDT_WINDOWED 0
#define CK_WDT_CLEAR_KEY UINT16_C(0x5743)

#endif
