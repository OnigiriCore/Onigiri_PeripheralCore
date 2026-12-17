#ifndef MCU_HAL_FOC_H
#define MCU_HAL_FOC_H

#include <stdbool.h>
#include <stdint.h>
#include "status.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Portable 3-phase Field-Oriented Control (FOC) contract over MCU_HAL.
 * Fixed-point Q15 current/voltage representation [-32768, +32767].
 * Hardware PWM period, dead-time floor, and safe-off override are explicit.
 */
#define MCU_HAL_FOC_PWM_PERIOD_TICKS   UINT32_C(4000)  /* 20 kHz center-aligned @ 160 MHz */
#define MCU_HAL_FOC_PWM_MIN_DUTY_TICKS UINT32_C(120)   /* Bootstrap recharge floor */
#define MCU_HAL_FOC_PWM_MAX_DUTY_TICKS UINT32_C(3880)  /* Bootstrap recharge ceiling */
#define MCU_HAL_FOC_DEADTIME_MIN_TICKS UINT32_C(80)    /* 500 ns dead-time floor */

#define MCU_HAL_FOC_FAULT_NONE         UINT32_C(0x00)
#define MCU_HAL_FOC_FAULT_OVERCURRENT  UINT32_C(0x01)
#define MCU_HAL_FOC_FAULT_OVERVOLTAGE  UINT32_C(0x02)
#define MCU_HAL_FOC_FAULT_UNDERVOLTAGE UINT32_C(0x04)
#define MCU_HAL_FOC_FAULT_ECAT_WDT     UINT32_C(0x08)
#define MCU_HAL_FOC_FAULT_CLOCK        UINT32_C(0x10)
#define MCU_HAL_FOC_FAULT_CONFIG       UINT32_C(0x20)

typedef struct {
    int32_t kp_q15;
    int32_t ki_q15;
    int32_t integral;
    int32_t out_limit_q15;
} mcu_hal_foc_pi_t;

typedef struct {
    uint32_t pwm_period_ticks;
    uint32_t deadtime_ticks;
    int16_t max_current_q15;
    mcu_hal_foc_pi_t pi_d;
    mcu_hal_foc_pi_t pi_q;
    uint16_t elec_angle_u16; /* 0..65535 maps to 0..2*pi */
    int16_t id_meas_q15;
    int16_t iq_meas_q15;
    uint32_t duty_u;
    uint32_t duty_v;
    uint32_t duty_w;
    uint32_t fault_mask;
    bool outputs_enabled;
} mcu_hal_foc_t;

typedef struct {
    int16_t ia_q15;
    int16_t ib_q15;
    uint16_t vbus_raw;
    int16_t id_ref_q15;
    int16_t iq_ref_q15;
    uint16_t angle_step_u16;
    bool enable_outputs;
} mcu_hal_foc_input_t;

mcu_hal_status_t mcu_hal_foc_init(mcu_hal_foc_t *foc,
                                  uint32_t pwm_period_ticks,
                                  uint32_t deadtime_ticks,
                                  int32_t kp_q15,
                                  int32_t ki_q15);
mcu_hal_status_t mcu_hal_foc_step(mcu_hal_foc_t *foc, const mcu_hal_foc_input_t *in);
void mcu_hal_foc_safe_stop(mcu_hal_foc_t *foc, uint32_t fault_bit);

/* Target-provided 3-phase complementary HRPWM & synchronous current ADC hooks */
mcu_hal_status_t mcu_hal_foc_hw_open(uint32_t pwm_period_ticks, uint32_t deadtime_ticks);
void mcu_hal_foc_hw_apply_pwm(uint32_t du, uint32_t dv, uint32_t dw,
                              uint32_t ecat_state, uint32_t fault_mask);
mcu_hal_status_t mcu_hal_foc_hw_sample_currents(int16_t *ia_q15, int16_t *ib_q15, uint16_t *vbus_raw);
void mcu_hal_foc_hw_force_safe(void);

#ifdef __cplusplus
}
#endif

#endif
