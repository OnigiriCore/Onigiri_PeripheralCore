#ifndef Q35_BOARD_H
#define Q35_BOARD_H

#include <stdint.h>
#include "mcu_hal/gpio.h"

/*
 * PIC18F56Q35 48-pin reference compile profile.
 * Validate every pin and electrical assumption against the actual schematic
 * before flash/HIL.
 */
#define Q35_FOSC_HZ UINT32_C(64000000)

#define Q35_GPIO_ENCODE(port_index, bit_index) \
    ((mcu_hal_gpio_t)((((uint16_t)(port_index)) << 8) | ((uint16_t)(bit_index))))
#define Q35_GPIO_PORT(pin) ((uint8_t)(((uint16_t)(pin) >> 8) & 0xFFu))
#define Q35_GPIO_BIT(pin)  ((uint8_t)((uint16_t)(pin) & 0xFFu))

enum {
    Q35_PORT_A = 0u,
    Q35_PORT_B = 1u,
    Q35_PORT_C = 2u,
    Q35_PORT_D = 3u,
    Q35_PORT_E = 4u,
    Q35_PORT_F = 5u
};

/* Board bindings used by the reference peripheral profile. */
#define Q35_GPIO_SPI_CS Q35_GPIO_ENCODE(Q35_PORT_A, 5u)
#define Q35_GPIO_SPI_SDO Q35_GPIO_ENCODE(Q35_PORT_C, 2u)
#define Q35_GPIO_I2C_SCL Q35_GPIO_ENCODE(Q35_PORT_C, 3u)
#define Q35_GPIO_I2C_SDA Q35_GPIO_ENCODE(Q35_PORT_C, 4u)
#define Q35_GPIO_SPI_SDI Q35_GPIO_ENCODE(Q35_PORT_C, 5u)
#define Q35_GPIO_SPI_SCK Q35_GPIO_ENCODE(Q35_PORT_C, 6u)

/* PIC18F56Q35 PPS output function selectors. */
#define Q35_SPI1_SCK_PPS 0x1Au
#define Q35_SPI1_SDO_PPS 0x1Bu
#define Q35_SPI1_SS_PPS  0x1Cu
#define Q35_I2C1_SCL_PPS 0x1Du
#define Q35_I2C1_SDA_PPS 0x1Eu

/* PIC18F56Q35 PPS input pin selectors. */
#define Q35_PPS_INPUT_RC3 0x13u
#define Q35_PPS_INPUT_RC4 0x14u
#define Q35_PPS_INPUT_RC5 0x15u

/* This repository's target configuration intentionally disables WWDT. */
#define Q35_WDT_ENABLED_AT_BOOT 0

#endif
