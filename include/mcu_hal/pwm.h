#ifndef MCU_HAL_PWM_H
#define MCU_HAL_PWM_H

#include <stdbool.h>
#include <stdint.h>
#include "status.h"
#include "time.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MCU_HAL_PWM_DUTY_SCALE_PPM UINT32_C(1000000)
#define MCU_HAL_PWM_MAX_PRESCALERS UINT8_C(8)

typedef enum {
    MCU_HAL_PWM_ALIGNMENT_EDGE = 0,
    MCU_HAL_PWM_ALIGNMENT_CENTER = 1
} mcu_hal_pwm_alignment_t;

typedef enum {
    MCU_HAL_PWM_POLARITY_ACTIVE_HIGH = 0,
    MCU_HAL_PWM_POLARITY_ACTIVE_LOW = 1
} mcu_hal_pwm_polarity_t;

typedef enum {
    MCU_HAL_PWM_STOP_INACTIVE = 0,
    MCU_HAL_PWM_STOP_ACTIVE = 1,
    MCU_HAL_PWM_STOP_HIGH_IMPEDANCE = 2
} mcu_hal_pwm_stop_state_t;

typedef struct {
    uint32_t frequency_hz;
    uint32_t duty_ppm;
    mcu_hal_pwm_alignment_t alignment;
    mcu_hal_pwm_polarity_t polarity;
    mcu_hal_pwm_stop_state_t stop_state;
    mcu_hal_tick_t timeout_ticks;
} mcu_hal_pwm_config_t;

typedef struct {
    uint32_t requested_frequency_hz;
    uint32_t actual_frequency_hz;
    uint32_t requested_duty_ppm;
    uint32_t actual_duty_ppm;
    uint32_t source_clock_hz;
    uint32_t prescaler;
    uint32_t period_ticks;
    uint32_t compare_ticks;
    mcu_hal_pwm_alignment_t alignment;
} mcu_hal_pwm_actual_t;

/*
 * Portable timer-planning constraints. period_ticks is the number of timer
 * increments in one edge-aligned cycle or one half of a center-aligned cycle.
 * Target adapters translate this hardware-independent value to their TOP/PER
 * register encoding.
 */
typedef struct {
    uint32_t source_clock_hz;
    uint32_t min_period_ticks;
    uint32_t max_period_ticks;
    uint32_t prescalers[MCU_HAL_PWM_MAX_PRESCALERS];
    uint8_t prescaler_count;
    bool supports_center_alignment;
    bool never_exceed_requested_frequency;
} mcu_hal_pwm_constraints_t;

mcu_hal_status_t mcu_hal_pwm_quantize(
    const mcu_hal_pwm_config_t *cfg,
    const mcu_hal_pwm_constraints_t *constraints,
    mcu_hal_pwm_actual_t *actual);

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
