#include "mcu_hal/foc.h"
#include <stddef.h>
#include <string.h>

/* 65-entry Q15 quarter-wave sine LUT for angles [0, pi/2]. */
static const int16_t s_sin_q15[65] = {
        0,   804,  1608,  2410,  3212,  4011,  4808,  5602,
     6393,  7179,  7962,  8739,  9512, 10278, 11039, 11793,
    12539, 13279, 14010, 14732, 15446, 16151, 16846, 17530,
    18204, 18868, 19519, 20159, 20787, 21403, 22005, 22594,
    23170, 23731, 24279, 24811, 25329, 25832, 26319, 26790,
    27245, 27683, 28105, 28510, 28898, 29268, 29621, 29956,
    30273, 30571, 30852, 31113, 31356, 31580, 31785, 31971,
    32137, 32285, 32412, 32521, 32609, 32678, 32728, 32757,
    32767
};

static int32_t clamp_i32(int32_t x, int32_t lo, int32_t hi)
{
    if (x < lo) return lo;
    if (x > hi) return hi;
    return x;
}

static uint32_t clamp_u32(uint32_t x, uint32_t lo, uint32_t hi)
{
    if (x < lo) return lo;
    if (x > hi) return hi;
    return x;
}

static int16_t sin_q15(uint16_t angle_u16)
{
    uint32_t quadrant = (uint32_t)(angle_u16 >> 14) & 3u;
    uint32_t idx = (uint32_t)((angle_u16 >> 8) & 0x3Fu);
    int32_t val;
    switch (quadrant) {
    case 0u: val = s_sin_q15[idx]; break;
    case 1u: val = s_sin_q15[64u - idx]; break;
    case 2u: val = -s_sin_q15[idx]; break;
    default: val = -s_sin_q15[64u - idx]; break;
    }
    return (int16_t)val;
}

static int16_t cos_q15(uint16_t angle_u16)
{
    return sin_q15((uint16_t)(angle_u16 + 16384u));
}

static int32_t pi_step(mcu_hal_foc_pi_t *pi, int32_t err_q15)
{
    int32_t p_term = (pi->kp_q15 * err_q15) >> 15;
    int32_t i_delta = (pi->ki_q15 * err_q15) >> 15;
    int32_t next_i = clamp_i32(pi->integral + i_delta, -pi->out_limit_q15, pi->out_limit_q15);
    int32_t out = p_term + next_i;
    if (out > pi->out_limit_q15) {
        out = pi->out_limit_q15;
    } else if (out < -pi->out_limit_q15) {
        out = -pi->out_limit_q15;
    } else {
        pi->integral = next_i;
    }
    return out;
}

mcu_hal_status_t mcu_hal_foc_init(mcu_hal_foc_t *foc,
                                  uint32_t pwm_period_ticks,
                                  uint32_t deadtime_ticks,
                                  int32_t kp_q15,
                                  int32_t ki_q15)
{
    if (!foc || pwm_period_ticks < 400u || deadtime_ticks < MCU_HAL_FOC_DEADTIME_MIN_TICKS)
        return MCU_HAL_EINVAL;
    memset(foc, 0, sizeof(*foc));
    foc->pwm_period_ticks = pwm_period_ticks;
    foc->deadtime_ticks = deadtime_ticks;
    foc->max_current_q15 = 28000;
    foc->pi_d.kp_q15 = kp_q15;
    foc->pi_d.ki_q15 = ki_q15;
    foc->pi_d.out_limit_q15 = 24000;
    foc->pi_q.kp_q15 = kp_q15;
    foc->pi_q.ki_q15 = ki_q15;
    foc->pi_q.out_limit_q15 = 24000;
    foc->duty_u = pwm_period_ticks / 2u;
    foc->duty_v = pwm_period_ticks / 2u;
    foc->duty_w = pwm_period_ticks / 2u;
    return MCU_HAL_OK;
}

void mcu_hal_foc_safe_stop(mcu_hal_foc_t *foc, uint32_t fault_bit)
{
    if (!foc) return;
    foc->fault_mask |= fault_bit;
    foc->outputs_enabled = false;
    foc->pi_d.integral = 0;
    foc->pi_q.integral = 0;
    foc->duty_u = foc->pwm_period_ticks / 2u;
    foc->duty_v = foc->pwm_period_ticks / 2u;
    foc->duty_w = foc->pwm_period_ticks / 2u;
}

mcu_hal_status_t mcu_hal_foc_step(mcu_hal_foc_t *foc, const mcu_hal_foc_input_t *in)
{
    int32_t i_alpha, i_beta, s, c, id, iq;
    int32_t vd, vq, v_alpha, v_beta;
    int32_t va, vb, vc, vmin, vmax, voff, sqrt3_beta;
    int32_t half_per, scale;
    uint32_t du, dv, dw;

    if (!foc || !in) return MCU_HAL_EINVAL;

    if (in->ia_q15 > foc->max_current_q15 || in->ia_q15 < -foc->max_current_q15 ||
        in->ib_q15 > foc->max_current_q15 || in->ib_q15 < -foc->max_current_q15) {
        mcu_hal_foc_safe_stop(foc, MCU_HAL_FOC_FAULT_OVERCURRENT);
        return MCU_HAL_ERANGE;
    }
    if (in->vbus_raw < 512u) {
        mcu_hal_foc_safe_stop(foc, MCU_HAL_FOC_FAULT_UNDERVOLTAGE);
        return MCU_HAL_ERANGE;
    }
    if (in->vbus_raw > 3900u) {
        mcu_hal_foc_safe_stop(foc, MCU_HAL_FOC_FAULT_OVERVOLTAGE);
        return MCU_HAL_ERANGE;
    }

    if (!in->enable_outputs || foc->fault_mask != MCU_HAL_FOC_FAULT_NONE) {
        foc->outputs_enabled = false;
        foc->pi_d.integral = 0;
        foc->pi_q.integral = 0;
        foc->duty_u = foc->pwm_period_ticks / 2u;
        foc->duty_v = foc->pwm_period_ticks / 2u;
        foc->duty_w = foc->pwm_period_ticks / 2u;
        return MCU_HAL_OK;
    }

    foc->elec_angle_u16 = (uint16_t)(foc->elec_angle_u16 + in->angle_step_u16);
    s = sin_q15(foc->elec_angle_u16);
    c = cos_q15(foc->elec_angle_u16);

    i_alpha = (int32_t)in->ia_q15;
    i_beta = (((int32_t)in->ia_q15 + 2 * (int32_t)in->ib_q15) * 18919) >> 15;

    id = (i_alpha * c + i_beta * s) >> 15;
    iq = (-i_alpha * s + i_beta * c) >> 15;
    foc->id_meas_q15 = (int16_t)clamp_i32(id, -32767, 32767);
    foc->iq_meas_q15 = (int16_t)clamp_i32(iq, -32767, 32767);

    vd = pi_step(&foc->pi_d, (int32_t)in->id_ref_q15 - id);
    vq = pi_step(&foc->pi_q, (int32_t)in->iq_ref_q15 - iq);

    v_alpha = (vd * c - vq * s) >> 15;
    v_beta  = (vd * s + vq * c) >> 15;

    va = v_alpha;
    /* 28378 is sqrt(3) in Q14. The final shift supplies the phase's /2. */
    sqrt3_beta = (v_beta * 28378) >> 14;
    vb = (-v_alpha + sqrt3_beta) >> 1;
    vc = (-v_alpha - sqrt3_beta) >> 1;

    vmin = va; if (vb < vmin) vmin = vb; if (vc < vmin) vmin = vc;
    vmax = va; if (vb > vmax) vmax = vb; if (vc > vmax) vmax = vc;
    voff = (vmin + vmax) >> 1;

    va = clamp_i32(va - voff, -32767, 32767);
    vb = clamp_i32(vb - voff, -32767, 32767);
    vc = clamp_i32(vc - voff, -32767, 32767);

    half_per = (int32_t)(foc->pwm_period_ticks / 2u);
    scale = half_per - (int32_t)MCU_HAL_FOC_PWM_MIN_DUTY_TICKS;
    if (scale < 0) scale = 0;

    du = clamp_u32((uint32_t)(half_per + ((va * scale) >> 15)),
                   MCU_HAL_FOC_PWM_MIN_DUTY_TICKS,
                   foc->pwm_period_ticks - MCU_HAL_FOC_PWM_MIN_DUTY_TICKS);
    dv = clamp_u32((uint32_t)(half_per + ((vb * scale) >> 15)),
                   MCU_HAL_FOC_PWM_MIN_DUTY_TICKS,
                   foc->pwm_period_ticks - MCU_HAL_FOC_PWM_MIN_DUTY_TICKS);
    dw = clamp_u32((uint32_t)(half_per + ((vc * scale) >> 15)),
                   MCU_HAL_FOC_PWM_MIN_DUTY_TICKS,
                   foc->pwm_period_ticks - MCU_HAL_FOC_PWM_MIN_DUTY_TICKS);

    foc->duty_u = du;
    foc->duty_v = dv;
    foc->duty_w = dw;
    foc->outputs_enabled = true;
    return MCU_HAL_OK;
}
