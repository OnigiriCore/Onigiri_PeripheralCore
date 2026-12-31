#include <stddef.h>
#include <stdint.h>
#include "mcu_hal/pwm.h"

static uint64_t div_round_nearest_u64(uint64_t numerator, uint64_t denominator)
{
    const uint64_t half_up = denominator / UINT64_C(2) + denominator % UINT64_C(2);
    const uint64_t correction = numerator % denominator >= half_up ?
                                UINT64_C(1) : UINT64_C(0);
    return numerator / denominator + correction;
}

static uint64_t div_ceil_u64(uint64_t numerator, uint64_t denominator)
{
    const uint64_t correction = numerator % denominator != 0u ?
                                UINT64_C(1) : UINT64_C(0);
    return numerator / denominator + correction;
}

static uint64_t abs_diff_u64(uint64_t a, uint64_t b)
{
    return a >= b ? a - b : b - a;
}

mcu_hal_status_t mcu_hal_pwm_quantize(
    const mcu_hal_pwm_config_t *cfg,
    const mcu_hal_pwm_constraints_t *constraints,
    mcu_hal_pwm_actual_t *actual)
{
    uint64_t best_metric = UINT64_MAX;
    uint32_t best_prescaler = 0u;
    uint32_t best_period = 0u;
    uint8_t index;
    uint32_t alignment_factor;

    if (cfg == NULL || constraints == NULL || actual == NULL ||
        cfg->frequency_hz == 0u || cfg->duty_ppm > MCU_HAL_PWM_DUTY_SCALE_PPM ||
        cfg->alignment > MCU_HAL_PWM_ALIGNMENT_CENTER ||
        cfg->polarity > MCU_HAL_PWM_POLARITY_ACTIVE_LOW ||
        cfg->stop_state > MCU_HAL_PWM_STOP_HIGH_IMPEDANCE ||
        !mcu_hal_timeout_is_valid(cfg->timeout_ticks) ||
        constraints->source_clock_hz == 0u ||
        constraints->min_period_ticks == 0u ||
        constraints->max_period_ticks < constraints->min_period_ticks ||
        constraints->prescaler_count == 0u ||
        constraints->prescaler_count > MCU_HAL_PWM_MAX_PRESCALERS) {
        return MCU_HAL_EINVAL;
    }
    if (cfg->alignment == MCU_HAL_PWM_ALIGNMENT_CENTER &&
        !constraints->supports_center_alignment) {
        return MCU_HAL_ENOTSUP;
    }

    alignment_factor = cfg->alignment == MCU_HAL_PWM_ALIGNMENT_CENTER ? 2u : 1u;

    for (index = 0u; index < constraints->prescaler_count; ++index) {
        const uint32_t prescaler = constraints->prescalers[index];
        uint64_t requested_denominator;
        uint64_t period;
        uint64_t full_denominator;
        uint64_t metric;

        if (prescaler == 0u) {
            return MCU_HAL_EINVAL;
        }
        if ((uint64_t)cfg->frequency_hz > UINT64_MAX / alignment_factor / prescaler) {
            continue; /* Never let wraparound turn an impossible plan into success. */
        }
        requested_denominator = (uint64_t)cfg->frequency_hz *
                                (uint64_t)alignment_factor *
                                (uint64_t)prescaler;
        if (requested_denominator == 0u) {
            continue;
        }
        period = constraints->never_exceed_requested_frequency ?
            div_ceil_u64(constraints->source_clock_hz, requested_denominator) :
            div_round_nearest_u64(constraints->source_clock_hz, requested_denominator);

        if (period < constraints->min_period_ticks) {
            period = constraints->min_period_ticks;
        }
        if (period > constraints->max_period_ticks ||
            period > UINT64_MAX / alignment_factor / prescaler) {
            continue;
        }

        full_denominator = (uint64_t)alignment_factor * prescaler * period;
        if (constraints->never_exceed_requested_frequency) {
            metric = full_denominator;
        } else {
            const uint64_t actual_frequency = div_round_nearest_u64(
                constraints->source_clock_hz, full_denominator);
            metric = abs_diff_u64(actual_frequency, cfg->frequency_hz);
        }

        if (best_period == 0u || metric < best_metric ||
            (metric == best_metric && prescaler < best_prescaler)) {
            best_metric = metric;
            best_prescaler = prescaler;
            best_period = (uint32_t)period;
        }
    }

    if (best_period == 0u) {
        return MCU_HAL_ERANGE;
    }

    {
        const uint64_t full_denominator =
            (uint64_t)alignment_factor * best_prescaler * best_period;
        uint64_t compare = div_round_nearest_u64(
            (uint64_t)best_period * cfg->duty_ppm,
            MCU_HAL_PWM_DUTY_SCALE_PPM);
        uint64_t actual_duty;

        if (compare > best_period) {
            compare = best_period;
        }
        actual_duty = div_round_nearest_u64(
            compare * MCU_HAL_PWM_DUTY_SCALE_PPM,
            best_period);

        actual->requested_frequency_hz = cfg->frequency_hz;
        actual->actual_frequency_hz = (uint32_t)(
            constraints->source_clock_hz / full_denominator);
        actual->requested_duty_ppm = cfg->duty_ppm;
        actual->actual_duty_ppm = (uint32_t)actual_duty;
        actual->source_clock_hz = constraints->source_clock_hz;
        actual->prescaler = best_prescaler;
        actual->period_ticks = best_period;
        actual->compare_ticks = (uint32_t)compare;
        actual->alignment = cfg->alignment;
    }

    return MCU_HAL_OK;
}
