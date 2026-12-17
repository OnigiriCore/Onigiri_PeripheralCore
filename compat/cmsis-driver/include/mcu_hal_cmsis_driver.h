#ifndef MCU_HAL_CMSIS_DRIVER_H
#define MCU_HAL_CMSIS_DRIVER_H

#include <stdbool.h>
#include <stdint.h>

#include "Driver_GPIO.h"
#include "Driver_I2C.h"
#include "Driver_SPI.h"
#include "mcu_hal/status.h"
#include "mcu_hal/time.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifndef MCU_HAL_CMSIS_I2C_PENDING_MAX
#define MCU_HAL_CMSIS_I2C_PENDING_MAX 32u
#endif

#ifndef MCU_HAL_CMSIS_GPIO_SLOTS
#define MCU_HAL_CMSIS_GPIO_SLOTS 16u
#endif

/*
 * CMSIS-Driver normally leaves pin routing and chip-select wiring to the board
 * layer.  This callback lets any target board implement ARM_SPI_CONTROL_SS
 * without requiring the native MCU HAL to expose a particular GPIO binding.
 */
typedef mcu_hal_status_t (*mcu_hal_cmsis_spi_ss_fn_t)(
    bool asserted,
    void *context);

typedef struct {
    uint8_t bus;
    mcu_hal_tick_t timeout_ticks;
    mcu_hal_cmsis_spi_ss_fn_t set_ss;
    void *ss_context;
} mcu_hal_cmsis_spi_binding_t;

typedef struct {
    uint8_t bus;
    mcu_hal_tick_t timeout_ticks;
} mcu_hal_cmsis_i2c_binding_t;

void mcu_hal_cmsis_reset(void);

mcu_hal_status_t mcu_hal_cmsis_spi0_bind(
    const mcu_hal_cmsis_spi_binding_t *binding);

mcu_hal_status_t mcu_hal_cmsis_i2c0_bind(
    const mcu_hal_cmsis_i2c_binding_t *binding);

mcu_hal_status_t mcu_hal_cmsis_last_status(void);

/*
 * Transfer calls are deliberately synchronous.  When a callback is installed,
 * the completion event is delivered before the CMSIS function returns.  This
 * preserves source compatibility and bus semantics; it does not claim IRQ/DMA
 * timing equivalence.
 */
#define MCU_HAL_CMSIS_SYNCHRONOUS_PROFILE 1

#ifdef __cplusplus
}
#endif

#endif
