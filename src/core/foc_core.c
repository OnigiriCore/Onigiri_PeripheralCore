#include "mcu_hal/foc.h"
#include <stddef.h>
#include <string.h>

static int32_t clamp_i32(int32_t x, int32_t lo, int32_t hi)
{
    if (x < lo) {
        return lo;
    }
    if (x > hi) {
        return hi;
    }
    return x;
}

static uint32_t clamp_u32(uint32_t x, uint32_t lo, uint32_t hi)
{
    if (x < lo) {
        return lo;
    }
    if (x > hi) {
        return hi;
    }
    return x;
}

static int16_t sin_q15(uint16_t angle_u16)
{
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
    uint32_t quadrant = (uint32_t)angle_u16 >> 14;
    uint32_t phase = (uint32_t)angle_u16 & 0x3fffu;
    uint32_t idx, frac;
    int32_t val;
    if ((quadrant & 1u) != 0u) {
        phase = 16384u - phase;
    }
    idx = phase >> 8;
    frac = phase & 255u;
    val = s_sin_q15[idx];
    if (idx < 64u) {
        val += ((s_sin_q15[idx + 1u] - val) * (int32_t)frac + 128) / 256;
    }
    return (int16_t)(quadrant >= 2u ? -val : val);
}

static int16_t cos_q15(uint16_t angle_u16)
{
    return sin_q15((uint16_t)(angle_u16 + 16384u));
}

/* Floor division by 2^bits (bits = 1, 14 or 15). For negative x,
 * floor(x / d) = -1 - floor((-(x + 1)) / d), including INT32_MIN.
 * Keep the shift unsigned and preserve the Q-format rounding direction. */
static inline int32_t floor_shift(int32_t x, uint8_t bits)
{
    if (x < 0) {
        const int32_t complement = -(x + 1);
        const uint32_t magnitude = (uint32_t)complement;
        const uint32_t scaled = magnitude >> bits;
        return -1 - (int32_t)scaled;
    }
    const uint32_t scaled = (uint32_t)x >> bits;
    return (int32_t)scaled;
}

static int64_t q15_mul(int32_t a, int32_t b)
{
    const int64_t product = (int64_t)a * b;
    if (product < 0) {
        const int64_t complement = -(product + INT64_C(1));
        const uint64_t magnitude = (uint64_t)complement;
        const uint64_t scaled = magnitude >> 15u;
        return -INT64_C(1) - (int64_t)scaled;
    }
    const uint64_t scaled = (uint64_t)product >> 15u;
    return (int64_t)scaled;
}

static bool valid_pi(const mcu_hal_foc_pi_t *pi)
{
    return pi->kp_q15 >= 0 && pi->ki_q15 >= 0 &&
           pi->out_limit_q15 > 0 && pi->out_limit_q15 <= 32767;
}

static bool valid_pwm(uint32_t period, uint32_t deadtime)
{
    return period >= 400u && deadtime >= MCU_HAL_FOC_DEADTIME_MIN_TICKS &&
           deadtime < period / 2u;
}

static int32_t pi_step(mcu_hal_foc_pi_t *pi, int32_t err_q15)
{
    int64_t p_term = q15_mul(pi->kp_q15, err_q15);
    int64_t i_delta = q15_mul(pi->ki_q15, err_q15);
    int64_t next_i = (int64_t)pi->integral + i_delta;
    int64_t out;
    if (next_i > pi->out_limit_q15) {
        next_i = pi->out_limit_q15;
    }
    if (next_i < -pi->out_limit_q15) {
        next_i = -pi->out_limit_q15;
    }
    out = p_term + next_i;
    /* This is still independent-axis anti-windup, not vector limiting. */
    if (out > pi->out_limit_q15) {
        return pi->out_limit_q15;
    }
    if (out < -pi->out_limit_q15) {
        return -pi->out_limit_q15;
    }
    pi->integral = (int32_t)next_i;
    return (int32_t)out;
}

mcu_hal_status_t mcu_hal_foc_init(mcu_hal_foc_t *foc,
                                  uint32_t pwm_period_ticks,
                                  uint32_t deadtime_ticks,
                                  int32_t kp_q15,
                                  int32_t ki_q15)
{
    if (foc == NULL) {
        return MCU_HAL_EINVAL;
    }
    (void)memset(foc, 0, sizeof(*foc));
    if (!valid_pwm(pwm_period_ticks, deadtime_ticks) || kp_q15 < 0 || ki_q15 < 0) {
        foc->fault_mask = MCU_HAL_FOC_FAULT_CONFIG;
        return MCU_HAL_EINVAL;
    }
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
    if (foc == NULL) {
        return;
    }
    foc->fault_mask |= fault_bit;
    foc->outputs_enabled = false;
    foc->pi_d.integral = 0;
    foc->pi_q.integral = 0;
    foc->duty_u = foc->pwm_period_ticks / 2u;
    foc->duty_v = foc->pwm_period_ticks / 2u;
    foc->duty_w = foc->pwm_period_ticks / 2u;
}

static inline uint32_t phase_duty(int32_t half, int32_t phase,
                                  int32_t scale, uint32_t period)
{
    /* |phase| <= 32767 and 0 <= scale <= half - minimum duty. */
    const int64_t ticks = (int64_t)half + q15_mul(phase, scale);
    return clamp_u32((uint32_t)ticks, MCU_HAL_FOC_PWM_MIN_DUTY_TICKS,
                     period - MCU_HAL_FOC_PWM_MIN_DUTY_TICKS);
}

mcu_hal_status_t mcu_hal_foc_step(mcu_hal_foc_t *foc, const mcu_hal_foc_input_t *in)
{
    int32_t i_alpha, i_beta, s, c, id, iq;
    int32_t vd, vq, v_alpha, v_beta;
    int32_t va, vb, vc, vmin, vmax, voff, sqrt3_beta;
    int32_t half_per, scale, ic;
    uint32_t du, dv, dw;

    if (foc == NULL) {
        return MCU_HAL_EINVAL;
    }
    if (in == NULL || !valid_pwm(foc->pwm_period_ticks, foc->deadtime_ticks) ||
        foc->max_current_q15 <= 0 || !valid_pi(&foc->pi_d) || !valid_pi(&foc->pi_q)) {
        mcu_hal_foc_safe_stop(foc, MCU_HAL_FOC_FAULT_CONFIG);
        return MCU_HAL_EINVAL;
    }
    /* Three-wire motor: reconstructed third phase must also be checked. */
    ic = -(int32_t)in->ia_q15 - (int32_t)in->ib_q15;

    if (in->ia_q15 > foc->max_current_q15 || in->ia_q15 < -foc->max_current_q15 ||
        in->ib_q15 > foc->max_current_q15 || in->ib_q15 < -foc->max_current_q15 ||
        ic > foc->max_current_q15 || ic < -foc->max_current_q15) {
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
    i_beta = floor_shift(((int32_t)in->ia_q15 + 2 * (int32_t)in->ib_q15) * 18919, 15u);

    id = floor_shift(i_alpha * c + i_beta * s, 15u);
    iq = floor_shift(-i_alpha * s + i_beta * c, 15u);
    foc->id_meas_q15 = (int16_t)clamp_i32(id, -32767, 32767);
    foc->iq_meas_q15 = (int16_t)clamp_i32(iq, -32767, 32767);

    vd = pi_step(&foc->pi_d, (int32_t)in->id_ref_q15 - id);
    vq = pi_step(&foc->pi_q, (int32_t)in->iq_ref_q15 - iq);

    v_alpha = floor_shift(vd * c - vq * s, 15u);
    v_beta = floor_shift(vd * s + vq * c, 15u);

    va = v_alpha;
    /* 28378 is sqrt(3) in Q14. The final shift supplies the phase's /2. */
    sqrt3_beta = floor_shift(v_beta * 28378, 14u);
    vb = floor_shift(-v_alpha + sqrt3_beta, 1u);
    vc = floor_shift(-v_alpha - sqrt3_beta, 1u);

    vmin = va;
    if (vb < vmin) {
        vmin = vb;
    }
    if (vc < vmin) {
        vmin = vc;
    }
    vmax = va;
    if (vb > vmax) {
        vmax = vb;
    }
    if (vc > vmax) {
        vmax = vc;
    }
    voff = floor_shift(vmin + vmax, 1u);

    va = clamp_i32(va - voff, -32767, 32767);
    vb = clamp_i32(vb - voff, -32767, 32767);
    vc = clamp_i32(vc - voff, -32767, 32767);

    half_per = (int32_t)(foc->pwm_period_ticks / 2u);
    scale = half_per - (int32_t)MCU_HAL_FOC_PWM_MIN_DUTY_TICKS;
    /* valid_pwm guarantees a half-period of at least 200 ticks. */
    _Static_assert(MCU_HAL_FOC_PWM_MIN_DUTY_TICKS <= 200u, "minimum period too small");

    du = phase_duty(half_per, va, scale, foc->pwm_period_ticks);
    dv = phase_duty(half_per, vb, scale, foc->pwm_period_ticks);
    dw = phase_duty(half_per, vc, scale, foc->pwm_period_ticks);

    foc->duty_u = du;
    foc->duty_v = dv;
    foc->duty_w = dw;
    foc->outputs_enabled = true;
    return MCU_HAL_OK;
}
