#ifndef PIC32CM_MC_PLATFORM_H
#define PIC32CM_MC_PLATFORM_H

#include <stdbool.h>
#include "mcu_hal/status.h"
#include "mcu_hal/gpio.h"

mcu_hal_status_t mc_hal_platform_initialize(void);
bool mc_hal_platform_is_ready(void);
void mc_hal_spi_cs_set(bool high);
void mc_hal_pwm_route(bool peripheral, bool high_z, bool level);
mcu_hal_status_t mc_hal_gpio_configure_token(
    mcu_hal_gpio_t pin, const mcu_hal_gpio_config_t *cfg);
mcu_hal_status_t mc_hal_gpio_write_token(mcu_hal_gpio_t pin, bool level);
mcu_hal_status_t mc_hal_gpio_read_token(mcu_hal_gpio_t pin, bool *level);

#endif
