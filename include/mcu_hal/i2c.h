#ifndef MCU_HAL_I2C_H
#define MCU_HAL_I2C_H
#include <stddef.h>
#include <stdint.h>
#include "status.h"
#include "time.h"

typedef struct {
    uint32_t frequency_hz;
    mcu_hal_tick_t timeout_ticks;
} mcu_hal_i2c_config_t;

typedef struct {
    uint16_t address;       /* Unshifted 7-bit address, 0x08..0x77 for normal devices. */
    const uint8_t *write_data;
    size_t write_length;
    uint8_t *read_data;
    size_t read_length;
} mcu_hal_i2c_transfer_t;

mcu_hal_status_t mcu_hal_i2c_open(uint8_t bus, const mcu_hal_i2c_config_t *cfg);
/* write+read is one transaction and MUST use a repeated START, not STOP+START. */
mcu_hal_status_t mcu_hal_i2c_transfer(uint8_t bus, const mcu_hal_i2c_transfer_t *xfer);
void mcu_hal_i2c_close(uint8_t bus);
#endif
