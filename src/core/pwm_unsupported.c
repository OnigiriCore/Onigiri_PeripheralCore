#include <stddef.h>
#include <stdint.h>
#include "mcu_hal/pwm_io.h"

mcu_hal_status_t mcu_hal_pwm_open(
    uint8_t instance,
    uint8_t channel,
    const mcu_hal_pwm_config_t *cfg,
    mcu_hal_pwm_actual_t *actual)
{
    (void)instance;
    (void)channel;
    (void)cfg;
    (void)actual;
    return MCU_HAL_ENOTSUP;
}

mcu_hal_status_t mcu_hal_pwm_set_duty(
    uint8_t instance,
    uint8_t channel,
    uint32_t duty_ppm,
    mcu_hal_pwm_actual_t *actual)
{
    (void)instance;
    (void)channel;
    (void)duty_ppm;
    (void)actual;
    return MCU_HAL_ENOTSUP;
}

mcu_hal_status_t mcu_hal_pwm_start(uint8_t instance, uint8_t channel)
{
    (void)instance;
    (void)channel;
    return MCU_HAL_ENOTSUP;
}

mcu_hal_status_t mcu_hal_pwm_stop(uint8_t instance, uint8_t channel)
{
    (void)instance;
    (void)channel;
    return MCU_HAL_ENOTSUP;
}

void mcu_hal_pwm_close(uint8_t instance, uint8_t channel)
{
    (void)instance;
    (void)channel;
}
