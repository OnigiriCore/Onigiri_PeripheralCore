/* Included by the MC adapter after the HAL and device headers. */
#ifndef P32_PWM_TEST_HOOK
#define P32_PWM_TEST_HOOK(event) ((void)(event))
#endif
#define P32_PWM_HOOK_SYNC 10u
#define P32_PWM_HOOK_UPDATE 11u

static bool s_pwm_open;
static bool s_pwm_running;
static mcu_hal_pwm_config_t s_pwm_cfg;
static mcu_hal_pwm_actual_t s_pwm_actual;
static const mcu_hal_pwm_constraints_t s_pwm_constraints = {P32_PWM_SOURCE_CLOCK_HZ, 2u, P32_PWM_MAX_PERIOD, {1u, 2u, 4u, 8u, 16u, 64u, 256u, 1024u}, 8u, true, true};

static uint32_t p32_pwm_prescaler_bits(uint32_t prescaler)
{
    switch (prescaler) {
        case 1u:
            return TCC_CTRLA_PRESCALER_DIV1;
        case 2u:
            return TCC_CTRLA_PRESCALER_DIV2;
        case 4u:
            return TCC_CTRLA_PRESCALER_DIV4;
        case 8u:
            return TCC_CTRLA_PRESCALER_DIV8;
        case 16u:
            return TCC_CTRLA_PRESCALER_DIV16;
        case 64u:
            return TCC_CTRLA_PRESCALER_DIV64;
        case 256u:
            return TCC_CTRLA_PRESCALER_DIV256;
        case 1024u:
            return TCC_CTRLA_PRESCALER_DIV1024;
        default:
            return UINT32_MAX;
    }
}

static mcu_hal_status_t p32_pwm_poll(const mcu_hal_deadline_t *deadline)
{
    bool expired = false;
    mcu_hal_status_t status = mcu_hal_deadline_expired(deadline, &expired);
    if (status != MCU_HAL_OK) {
        return status;
    }
    return expired ? MCU_HAL_ETIMEOUT : MCU_HAL_OK;
}

static mcu_hal_status_t p32_pwm_wait(uint32_t mask, const mcu_hal_deadline_t *deadline)
{
    mcu_hal_status_t status;
    P32_PWM_TEST_HOOK(P32_PWM_HOOK_SYNC);
    while ((P32_PWM_REGS->TCC_SYNCBUSY & mask) != 0u) {
        status = p32_pwm_poll(deadline);
        if (status != MCU_HAL_OK) {
            return status;
        }
    }
    return MCU_HAL_OK;
}

static bool p32_pwm_active_level(void)
{
    return s_pwm_cfg.polarity == MCU_HAL_PWM_POLARITY_ACTIVE_HIGH;
}

static void p32_pwm_safe_route(void)
{
    bool level = p32_pwm_active_level();
    P32_PWM_REGS->TCC_CTRLA &= ~TCC_CTRLA_ENABLE_Msk;
    if (s_pwm_cfg.stop_state == MCU_HAL_PWM_STOP_INACTIVE) {
        level = !level;
    }
    P32_PWM_ROUTE(false, s_pwm_cfg.stop_state == MCU_HAL_PWM_STOP_HIGH_IMPEDANCE, level);
}

static void p32_pwm_fault_close(void)
{
    p32_pwm_safe_route();
    s_pwm_open = false;
    s_pwm_running = false;
}

mcu_hal_status_t mcu_hal_pwm_open(uint8_t instance, uint8_t channel,
    const mcu_hal_pwm_config_t *cfg, mcu_hal_pwm_actual_t *actual)
{
    mcu_hal_pwm_actual_t plan;
    mcu_hal_deadline_t deadline;
    mcu_hal_status_t status;
    uint32_t prescaler_bits;
    if ((instance != 0u) || (channel != 0u) || (cfg == NULL)) {
        return MCU_HAL_EINVAL;
    }
    if (s_pwm_open) {
        return MCU_HAL_EBUSY;
    }
    if ((!P32_PLATFORM_READY()) || (!mcu_hal_time_is_bound())) {
        return MCU_HAL_ESTATE;
    }
    status = mcu_hal_pwm_quantize(cfg, &s_pwm_constraints, &plan);
    if (status != MCU_HAL_OK) {
        return status;
    }
    prescaler_bits = p32_pwm_prescaler_bits(plan.prescaler);
    if (prescaler_bits == UINT32_MAX) {
        return MCU_HAL_ESTATE;
    }
    status = mcu_hal_deadline_start(&deadline, cfg->timeout_ticks);
    if (status != MCU_HAL_OK) {
        return status;
    }
    P32_PWM_REGS->TCC_CTRLA = TCC_CTRLA_SWRST_Msk;
    P32_PWM_TEST_HOOK(P32_PWM_HOOK_SYNC);
    status = p32_pwm_wait(TCC_SYNCBUSY_SWRST_Msk, &deadline);
    if (status != MCU_HAL_OK) {
        return status;
    }
    P32_PWM_REGS->TCC_CTRLA = prescaler_bits;
    P32_PWM_REGS->TCC_WAVE = (cfg->alignment == MCU_HAL_PWM_ALIGNMENT_CENTER) ? (TCC_WAVE_WAVEGEN_DSBOTTOM) : (TCC_WAVE_WAVEGEN_NPWM);
    status = p32_pwm_wait(TCC_SYNCBUSY_WAVE_Msk, &deadline);
    if (status != MCU_HAL_OK) {
        return status;
    }
    P32_PWM_REGS->TCC_DRVCTRL = (cfg->polarity == MCU_HAL_PWM_POLARITY_ACTIVE_LOW) ? (TCC_DRVCTRL_INVEN0_Msk) : (0u);
    P32_PWM_REGS->TCC_PER = plan.period_ticks - 1u;
    status = p32_pwm_wait(TCC_SYNCBUSY_PER_Msk, &deadline);
    if (status != MCU_HAL_OK) {
        return status;
    }
    P32_PWM_REGS->TCC_CC[0] = plan.compare_ticks;
    status = p32_pwm_wait(TCC_SYNCBUSY_CC0_Msk, &deadline);
    if (status != MCU_HAL_OK) {
        return status;
    }
    s_pwm_cfg = *cfg;
    s_pwm_actual = plan;
    s_pwm_open = true;
    s_pwm_running = false;
    p32_pwm_safe_route();
    if (actual != NULL) {
        *actual = s_pwm_actual;
    }
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_pwm_start(uint8_t instance, uint8_t channel)
{
    mcu_hal_deadline_t deadline;
    mcu_hal_status_t status;
    if ((instance != 0u) || (channel != 0u)) {
        return MCU_HAL_EINVAL;
    }
    if (!s_pwm_open) {
        return MCU_HAL_ESTATE;
    }
    P32_PWM_ROUTE(true, false, false);
    P32_PWM_REGS->TCC_CTRLA |= TCC_CTRLA_ENABLE_Msk;
    status = mcu_hal_deadline_start(&deadline, s_pwm_cfg.timeout_ticks);
    if (status != MCU_HAL_OK) {
        p32_pwm_fault_close();
        return status;
    }
    status = p32_pwm_wait(TCC_SYNCBUSY_ENABLE_Msk, &deadline);
    if (status != MCU_HAL_OK) {
        p32_pwm_fault_close();
        return status;
    }
    s_pwm_running = true;
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_pwm_set_duty(uint8_t instance, uint8_t channel,
    uint32_t duty, mcu_hal_pwm_actual_t *actual)
{
    mcu_hal_pwm_config_t cfg;
    mcu_hal_pwm_actual_t plan;
    mcu_hal_deadline_t deadline;
    mcu_hal_status_t status;
    if ((instance != 0u) || (channel != 0u) || (duty > MCU_HAL_PWM_DUTY_SCALE_PPM)) {
        return MCU_HAL_EINVAL;
    }
    if (!s_pwm_open) {
        return MCU_HAL_ESTATE;
    }
    cfg = s_pwm_cfg;
    cfg.duty_ppm = duty;
    status = mcu_hal_pwm_quantize(&cfg, &s_pwm_constraints, &plan);
    if (status != MCU_HAL_OK) {
        return status;
    }
    if (s_pwm_running) {
        status = mcu_hal_deadline_start(&deadline, s_pwm_cfg.timeout_ticks);
        if (status != MCU_HAL_OK) {
            p32_pwm_fault_close();
            return status;
        }
        P32_PWM_REGS->TCC_CCBUF[0] = plan.compare_ticks;
        P32_PWM_REGS->TCC_CTRLBSET = TCC_CTRLBSET_CMD_UPDATE;
        P32_PWM_TEST_HOOK(P32_PWM_HOOK_UPDATE);
        while ((P32_PWM_REGS->TCC_STATUS & TCC_STATUS_CCBUFV0_Msk) != 0u) {
            status = p32_pwm_poll(&deadline);
            if (status != MCU_HAL_OK) {
                p32_pwm_fault_close();
                return status;
            }
        }
    } else {
        P32_PWM_REGS->TCC_CC[0] = plan.compare_ticks;
    }
    s_pwm_cfg = cfg;
    s_pwm_actual = plan;
    if (actual != NULL) {
        *actual = s_pwm_actual;
    }
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_pwm_stop(uint8_t instance, uint8_t channel)
{
    if ((instance != 0u) || (channel != 0u)) {
        return MCU_HAL_EINVAL;
    }
    if (!s_pwm_open) {
        return MCU_HAL_ESTATE;
    }
    p32_pwm_safe_route();
    s_pwm_running = false;
    return MCU_HAL_OK;
}

void mcu_hal_pwm_close(uint8_t instance, uint8_t channel)
{
    if (((instance == 0u) && (channel == 0u)) && s_pwm_open) {
        p32_pwm_safe_route();
        s_pwm_open = false;
        s_pwm_running = false;
    }
}
