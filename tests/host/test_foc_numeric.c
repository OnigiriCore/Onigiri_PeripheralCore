/* Numerical regression of the actual portable FOC. No board or safety claim. */
#include "mcu_hal/foc.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <limits.h>
#include <stdlib.h>

static uint32_t rng = 0x934a122du;
static uint32_t next(void)
{
    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
    return rng;
}
static void stopped(const mcu_hal_foc_t *f)
{
    assert(!f->outputs_enabled && f->pi_d.integral == 0 && f->pi_q.integral == 0);
    assert(f->duty_u == f->pwm_period_ticks / 2u &&
           f->duty_v == f->duty_u && f->duty_w == f->duty_u);
}
int main(void)
{
    mcu_hal_foc_t f;
    mcu_hal_foc_input_t in = {.ia_q15=20000,.ib_q15=20000,.vbus_raw=2000,.enable_outputs=true};
    double worst = 0.0;
    unsigned enabled = 0, rejected = 0;
    assert(mcu_hal_foc_init(&f, 4000, 80, 8192, 512) == MCU_HAL_OK);
    assert(mcu_hal_foc_step(&f, &in) == MCU_HAL_ERANGE);
    assert(f.fault_mask & MCU_HAL_FOC_FAULT_OVERCURRENT); stopped(&f);
    in.ia_q15 = -28000; in.ib_q15 = 0; in.id_ref_q15 = 32767;
    in.iq_ref_q15 = 32767; in.angle_step_u16 = 0xe000;
    assert(mcu_hal_foc_init(&f, 4000, 80, 131072, 512) == MCU_HAL_OK);
    assert(mcu_hal_foc_step(&f, &in) == MCU_HAL_OK);
    assert(f.outputs_enabled);
    assert(mcu_hal_foc_init(&f, 4000, 2000, 1, 1) == MCU_HAL_EINVAL); stopped(&f);
    assert(mcu_hal_foc_init(&f, 4000, 80, -1, 1) == MCU_HAL_EINVAL); stopped(&f);
    assert(mcu_hal_foc_init(&f, 4000, 80, 0, 0) == MCU_HAL_OK);
    in.ia_q15 = 16000; in.ib_q15 = -8000; in.id_ref_q15 = 0; in.iq_ref_q15 = 0;
    for (uint32_t a = 0; a < 65536u; ++a) {
        double theta = (double)a * 6.2831853071795864769 / 65536.0;
        in.angle_step_u16 = (uint16_t)(a - f.elec_angle_u16);
        assert(mcu_hal_foc_step(&f, &in) == MCU_HAL_OK);
        double error = hypot(f.id_meas_q15 - 16000.0*cos(theta),
                             f.iq_meas_q15 + 16000.0*sin(theta));
        if (error > worst) worst = error;
    }
    printf("all 65536 angles: max dq error %.6f Q15 counts at amplitude 16000\n", worst);
    assert(worst < 5.0);
    /* Existing inverse-Clarke regression vectors, retained at quadrant boundaries. */
    const struct { uint16_t angle; int16_t id, iq; int32_t span; } legacy[] = {
        {0u, 16000, 0, 0}, {0u, 0, 16000, 1590}, {0u, 0, -16000, -1590},
        {16384u, 16000, 0, 1590}, {49152u, 16000, 0, -1590}
    };
    for (unsigned i=0; i<sizeof(legacy)/sizeof(legacy[0]); ++i) {
        assert(mcu_hal_foc_init(&f, 4000, 80, 32768, 0)==MCU_HAL_OK);
        in.ia_q15=0; in.ib_q15=0; in.id_ref_q15=legacy[i].id; in.iq_ref_q15=legacy[i].iq;
        in.angle_step_u16=legacy[i].angle;
        assert(mcu_hal_foc_step(&f,&in)==MCU_HAL_OK);
        assert(abs((int32_t)f.duty_v-(int32_t)f.duty_w-legacy[i].span)<=2);
    }
    /* Random and boundary configuration, including extreme gain and PWM period.
     * These are seeded finite tests, not exhaustive verification of all inputs. */
    for (unsigned k = 0; k < 200000u; ++k) {
        uint32_t period = k%4u == 0u ? UINT32_MAX : k%4u == 1u ? 400u : 4000u;
        int32_t kp = k%3u == 0u ? INT32_MAX : (int32_t)(next() & 0x7fffffffu);
        int32_t ki = k%7u == 0u ? INT32_MAX : (int32_t)(next() & 0x7fffffffu);
        assert(mcu_hal_foc_init(&f, period, 80, kp, ki) == MCU_HAL_OK);
        in.ia_q15 = (int16_t)((int32_t)(next() & 65535u)-32768);
        in.ib_q15 = (int16_t)((int32_t)(next() & 65535u)-32768);
        in.id_ref_q15 = (int16_t)((int32_t)(next() & 65535u)-32768);
        in.iq_ref_q15 = (int16_t)((int32_t)(next() & 65535u)-32768);
        in.angle_step_u16 = (uint16_t)next();
        in.enable_outputs = true; in.vbus_raw = 2000;
        int32_t ic = -(int32_t)in.ia_q15 - in.ib_q15;
        bool valid = abs((int)in.ia_q15) <= 28000 && abs((int)in.ib_q15) <= 28000 && abs((int)ic) <= 28000;
        mcu_hal_status_t rc = mcu_hal_foc_step(&f, &in);
        if (valid) {
            assert(rc == MCU_HAL_OK && f.outputs_enabled);
            assert(f.duty_u >= 120u && f.duty_u <= period - 120u);
            assert(f.duty_v >= 120u && f.duty_v <= period - 120u);
            assert(f.duty_w >= 120u && f.duty_w <= period - 120u);
            assert(abs(f.pi_d.integral) <= 24000 && abs(f.pi_q.integral) <= 24000);
            ++enabled;
        } else { assert(rc == MCU_HAL_ERANGE); stopped(&f); ++rejected; }
        /* A disabled request clears integrators and duty intent. */
        in.enable_outputs = false;
        (void)mcu_hal_foc_step(&f, &in); stopped(&f);
    }
    printf("seeded vectors: %u enabled, %u overcurrent rejected\n", enabled, rejected);
    for (unsigned k = 0; k < 3; ++k) {
        assert(mcu_hal_foc_init(&f, 4000, 80, 8192, 512) == MCU_HAL_OK);
        in.ia_q15=0; in.ib_q15=0; in.enable_outputs=true; in.vbus_raw=2000;
        if (k==0) in.vbus_raw=511;
        if (k==1) in.vbus_raw=3901;
        if (k==2) f.pi_d.out_limit_q15=INT32_MIN;
        assert(mcu_hal_foc_step(&f, &in) != MCU_HAL_OK); stopped(&f);
        in.vbus_raw=2000;
        (void)mcu_hal_foc_step(&f, &in); stopped(&f);
    }
    puts("FOC numeric and software-inhibit regression PASS");
    return 0;
}
