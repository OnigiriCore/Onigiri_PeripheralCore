#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "mcu_hal/pwm.h"

static mcu_hal_pwm_constraints_t constraints_48mhz(void)
{
    mcu_hal_pwm_constraints_t constraints;
    memset(&constraints, 0, sizeof(constraints));
    constraints.source_clock_hz = UINT32_C(48000000);
    constraints.min_period_ticks = 2u;
    constraints.max_period_ticks = UINT32_C(65536);
    constraints.prescalers[0] = 1u;
    constraints.prescalers[1] = 2u;
    constraints.prescalers[2] = 4u;
    constraints.prescalers[3] = 8u;
    constraints.prescalers[4] = 16u;
    constraints.prescalers[5] = 64u;
    constraints.prescalers[6] = 256u;
    constraints.prescalers[7] = 1024u;
    constraints.prescaler_count = 8u;
    constraints.supports_center_alignment = true;
    constraints.never_exceed_requested_frequency = true;
    return constraints;
}

static mcu_hal_pwm_config_t config(uint32_t frequency_hz,
                                   uint32_t duty_ppm,
                                   mcu_hal_pwm_alignment_t alignment)
{
    mcu_hal_pwm_config_t cfg;
    cfg.frequency_hz = frequency_hz;
    cfg.duty_ppm = duty_ppm;
    cfg.alignment = alignment;
    cfg.polarity = MCU_HAL_PWM_POLARITY_ACTIVE_HIGH;
    cfg.stop_state = MCU_HAL_PWM_STOP_INACTIVE;
    cfg.timeout_ticks = 100u;
    return cfg;
}

static void test_exact_edge_plan(void)
{
    mcu_hal_pwm_constraints_t constraints = constraints_48mhz();
    mcu_hal_pwm_config_t cfg = config(20000u, 250000u,
                                      MCU_HAL_PWM_ALIGNMENT_EDGE);
    mcu_hal_pwm_actual_t actual;
    assert(mcu_hal_pwm_quantize(&cfg, &constraints, &actual) == MCU_HAL_OK);
    assert(actual.prescaler == 1u);
    assert(actual.period_ticks == 2400u);
    assert(actual.compare_ticks == 600u);
    assert(actual.actual_frequency_hz == 20000u);
    assert(actual.actual_duty_ppm == 250000u);
}

static void test_center_alignment_factor(void)
{
    mcu_hal_pwm_constraints_t constraints = constraints_48mhz();
    mcu_hal_pwm_config_t cfg = config(20000u, 500000u,
                                      MCU_HAL_PWM_ALIGNMENT_CENTER);
    mcu_hal_pwm_actual_t actual;
    assert(mcu_hal_pwm_quantize(&cfg, &constraints, &actual) == MCU_HAL_OK);
    assert(actual.period_ticks == 1200u);
    assert(actual.compare_ticks == 600u);
    assert(actual.actual_frequency_hz == 20000u);
}

static void test_no_faster_than_requested(void)
{
    mcu_hal_pwm_constraints_t constraints = constraints_48mhz();
    mcu_hal_pwm_config_t cfg = config(17003u, 333333u,
                                      MCU_HAL_PWM_ALIGNMENT_EDGE);
    mcu_hal_pwm_actual_t actual;
    uint64_t lhs;
    uint64_t rhs;
    assert(mcu_hal_pwm_quantize(&cfg, &constraints, &actual) == MCU_HAL_OK);
    lhs = constraints.source_clock_hz;
    rhs = (uint64_t)cfg.frequency_hz * actual.prescaler * actual.period_ticks;
    assert(lhs <= rhs);
    assert(actual.compare_ticks <= actual.period_ticks);
}

static void test_boundary_duty(void)
{
    mcu_hal_pwm_constraints_t constraints = constraints_48mhz();
    mcu_hal_pwm_actual_t actual;
    mcu_hal_pwm_config_t zero = config(1000u, 0u, MCU_HAL_PWM_ALIGNMENT_EDGE);
    mcu_hal_pwm_config_t full = config(1000u, MCU_HAL_PWM_DUTY_SCALE_PPM,
                                      MCU_HAL_PWM_ALIGNMENT_EDGE);
    assert(mcu_hal_pwm_quantize(&zero, &constraints, &actual) == MCU_HAL_OK);
    assert(actual.compare_ticks == 0u && actual.actual_duty_ppm == 0u);
    assert(mcu_hal_pwm_quantize(&full, &constraints, &actual) == MCU_HAL_OK);
    assert(actual.compare_ticks == actual.period_ticks);
    assert(actual.actual_duty_ppm == MCU_HAL_PWM_DUTY_SCALE_PPM);
}

static void test_unsupported_backend(void)
{
    mcu_hal_pwm_config_t cfg = config(1000u, 500000u, MCU_HAL_PWM_ALIGNMENT_EDGE);
    mcu_hal_pwm_actual_t actual;
    assert(mcu_hal_pwm_open(0u, 0u, &cfg, &actual) == MCU_HAL_ENOTSUP);
    assert(mcu_hal_pwm_set_duty(0u, 0u, 100000u, &actual) == MCU_HAL_ENOTSUP);
    assert(mcu_hal_pwm_start(0u, 0u) == MCU_HAL_ENOTSUP);
    assert(mcu_hal_pwm_stop(0u, 0u) == MCU_HAL_ENOTSUP);
    mcu_hal_pwm_close(0u, 0u);
}

static void test_rejections(void)
{
    mcu_hal_pwm_constraints_t constraints = constraints_48mhz();
    mcu_hal_pwm_actual_t actual;
    mcu_hal_pwm_config_t cfg = config(1000u, 500000u,
                                      MCU_HAL_PWM_ALIGNMENT_EDGE);
    assert(mcu_hal_pwm_quantize(NULL, &constraints, &actual) == MCU_HAL_EINVAL);
    cfg.frequency_hz = 0u;
    assert(mcu_hal_pwm_quantize(&cfg, &constraints, &actual) == MCU_HAL_EINVAL);
    cfg = config(1000u, MCU_HAL_PWM_DUTY_SCALE_PPM + 1u,
                 MCU_HAL_PWM_ALIGNMENT_EDGE);
    assert(mcu_hal_pwm_quantize(&cfg, &constraints, &actual) == MCU_HAL_EINVAL);
    cfg = config(1000u, 500000u, MCU_HAL_PWM_ALIGNMENT_CENTER);
    constraints.supports_center_alignment = false;
    assert(mcu_hal_pwm_quantize(&cfg, &constraints, &actual) == MCU_HAL_ENOTSUP);
    constraints = constraints_48mhz();
    constraints.max_period_ticks = 10u;
    cfg = config(1u, 500000u, MCU_HAL_PWM_ALIGNMENT_EDGE);
    assert(mcu_hal_pwm_quantize(&cfg, &constraints, &actual) == MCU_HAL_ERANGE);
}

static void test_denominator_overflow_fails_closed(void)
{
    mcu_hal_pwm_constraints_t constraints = constraints_48mhz();
    mcu_hal_pwm_actual_t actual;
    mcu_hal_pwm_config_t cfg = config(UINT32_MAX, 500000u,
                                      MCU_HAL_PWM_ALIGNMENT_CENTER);
    constraints.prescaler_count = 1u;
    constraints.prescalers[0] = UINT32_MAX;
    assert(mcu_hal_pwm_quantize(&cfg, &constraints, &actual) == MCU_HAL_ERANGE);
}

int main(void)
{
    test_exact_edge_plan();
    test_center_alignment_factor();
    test_no_faster_than_requested();
    test_boundary_duty();
    test_rejections();
    test_unsupported_backend();
    test_denominator_overflow_fails_closed();
    puts("host PWM contract tests: PASS");
    return 0;
}
