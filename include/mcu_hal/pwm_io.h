#ifndef MCU_HAL_PWM_IO_H
#define MCU_HAL_PWM_IO_H

#include <stdint.h>
#include "status.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Backends that only reject unsupported operations need no timer layout. */
typedef struct mcu_hal_pwm_config mcu_hal_pwm_config_t;
typedef struct mcu_hal_pwm_actual mcu_hal_pwm_actual_t;

mcu_hal_status_t mcu_hal_pwm_open(
    uint8_t instance,
    uint8_t channel,
    const mcu_hal_pwm_config_t *cfg,
    mcu_hal_pwm_actual_t *actual);

mcu_hal_status_t mcu_hal_pwm_set_duty(
    uint8_t instance,
    uint8_t channel,
    uint32_t duty_ppm,
    mcu_hal_pwm_actual_t *actual);

mcu_hal_status_t mcu_hal_pwm_start(uint8_t instance, uint8_t channel);
mcu_hal_status_t mcu_hal_pwm_stop(uint8_t instance, uint8_t channel);
void mcu_hal_pwm_close(uint8_t instance, uint8_t channel);

#ifdef __cplusplus
}
#endif

#endif
