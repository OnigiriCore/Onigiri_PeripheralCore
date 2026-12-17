/* Included by PIC32CM JH01/MC00 exact-device adapter source. */
#ifndef P32_MOCKING
#define P32_ADC_CLEAR_READY() \
    (ADC0_REGS->ADC_INTFLAG = ADC_INTFLAG_RESRDY_Msk)
#else
#define P32_ADC_CLEAR_READY() \
    (ADC0_REGS->ADC_INTFLAG &= (uint8_t)~ADC_INTFLAG_RESRDY_Msk)
#endif

static mcu_hal_status_t p32_adc_deadline_poll(
    const mcu_hal_deadline_t *deadline)
{
    bool expired = false;
    const mcu_hal_status_t status =
        mcu_hal_deadline_expired(deadline, &expired);
    if (status != MCU_HAL_OK) {
        return status;
    }
    return expired ? MCU_HAL_ETIMEOUT : MCU_HAL_OK;
}

static mcu_hal_status_t p32_adc_wait_sync(
    uint16_t mask,
    const mcu_hal_deadline_t *deadline)
{
    mcu_hal_status_t status;
    while ((ADC0_REGS->ADC_SYNCBUSY & mask) != 0u) {
        status = p32_adc_deadline_poll(deadline);
        if (status != MCU_HAL_OK) {
            return status;
        }
    }
    return MCU_HAL_OK;
}

static mcu_hal_status_t p32_target_adc_open(
    const mcu_hal_adc_config_t *cfg)
{
    mcu_hal_deadline_t deadline;
    mcu_hal_status_t status =
        mcu_hal_deadline_start(&deadline, cfg->timeout_ticks);
    if (status != MCU_HAL_OK) {
        return status;
    }

    ADC0_REGS->ADC_CTRLA = ADC_CTRLA_SWRST_Msk;
    status = p32_adc_wait_sync(ADC_SYNCBUSY_SWRST_Msk, &deadline);
    if (status != MCU_HAL_OK) {
        return status;
    }
    ADC0_REGS->ADC_CTRLB = ADC_CTRLB_PRESCALER_DIV4;
    ADC0_REGS->ADC_SAMPCTRL = (uint8_t)ADC_SAMPCTRL_SAMPLEN(6u);
    ADC0_REGS->ADC_REFCTRL = ADC_REFCTRL_REFSEL_INTVCC2;
    ADC0_REGS->ADC_INPUTCTRL = ADC_INPUTCTRL_MUXPOS_AIN0;
    ADC0_REGS->ADC_CTRLC = ADC_CTRLC_RESSEL_12BIT;
    P32_ADC_CLEAR_READY();
    ADC0_REGS->ADC_CTRLA = ADC_CTRLA_ENABLE_Msk;
    return p32_adc_wait_sync(ADC_SYNCBUSY_ENABLE_Msk, &deadline);
}

static mcu_hal_status_t p32_target_adc_read(
    uint16_t *raw,
    mcu_hal_tick_t timeout_ticks)
{
    mcu_hal_deadline_t deadline;
    mcu_hal_status_t status =
        mcu_hal_deadline_start(&deadline, timeout_ticks);
    if (status != MCU_HAL_OK) {
        return status;
    }

    P32_ADC_CLEAR_READY();
    ADC0_REGS->ADC_SWTRIG = ADC_SWTRIG_START_Msk;
    P32_HAL_TEST_HOOK(P32_HOOK_ADC_TRIGGER);
    status = p32_adc_wait_sync(ADC_SYNCBUSY_SWTRIG_Msk, &deadline);
    if (status != MCU_HAL_OK) {
        return status;
    }
    while ((ADC0_REGS->ADC_INTFLAG & ADC_INTFLAG_RESRDY_Msk) == 0u) {
        status = p32_adc_deadline_poll(&deadline);
        if (status != MCU_HAL_OK) {
            return status;
        }
    }
    *raw = (uint16_t)ADC0_REGS->ADC_RESULT;
    P32_ADC_CLEAR_READY();
    return MCU_HAL_OK;
}

static void p32_target_adc_close(void)
{
    ADC0_REGS->ADC_CTRLA &= (uint8_t)~ADC_CTRLA_ENABLE_Msk;
}
