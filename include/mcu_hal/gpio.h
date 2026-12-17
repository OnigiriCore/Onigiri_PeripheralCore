#ifndef MCU_HAL_GPIO_H
#define MCU_HAL_GPIO_H
#include <stdbool.h>
#include <stdint.h>
#include "status.h"

/* Opaque board-binding token. Portable code must not decode it. */
typedef uint16_t mcu_hal_gpio_t;
typedef enum { MCU_HAL_GPIO_INPUT = 0, MCU_HAL_GPIO_OUTPUT = 1 } mcu_hal_gpio_dir_t;
typedef enum { MCU_HAL_GPIO_PUSH_PULL = 0, MCU_HAL_GPIO_OPEN_DRAIN = 1 } mcu_hal_gpio_drive_t;

typedef struct {
    mcu_hal_gpio_dir_t direction;
    mcu_hal_gpio_drive_t drive;
    bool pull_up;
    bool analog;
    bool initial_level;
} mcu_hal_gpio_config_t;

mcu_hal_status_t mcu_hal_gpio_configure(mcu_hal_gpio_t pin, const mcu_hal_gpio_config_t *cfg);
mcu_hal_status_t mcu_hal_gpio_write(mcu_hal_gpio_t pin, bool level);
mcu_hal_status_t mcu_hal_gpio_read(mcu_hal_gpio_t pin, bool *level);
#endif
