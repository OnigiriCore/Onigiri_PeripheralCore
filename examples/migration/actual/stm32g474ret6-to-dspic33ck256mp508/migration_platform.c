#include <xc.h>
#include <stdint.h>

#include "ck_board.h"
#include "ck_platform.h"
#include "migration_platform.h"
#include "mcu_hal/time.h"
#include "stm32g4xx_hal.h"

static volatile mcu_hal_tick_t s_tick;

static mcu_hal_tick_t migration_now(void)
{
    return s_tick;
}

void __attribute__((interrupt, no_auto_psv)) _T1Interrupt(void)
{
    IFS0bits.T1IF = 0u;
    ++s_tick;
}

mcu_hal_status_t migration_platform_initialize(void)
{
    const mcu_hal_time_source_t source = { migration_now, UINT32_C(1000) };
    mcu_hal_status_t status = ck_hal_platform_initialize();
    if (status != MCU_HAL_OK) return status;

    mcu_hal_time_unbind();
    s_tick = 0u;
    T1CON = 0u;
    TMR1 = 0u;
    PR1 = (uint16_t)(CK_FCY_HZ / UINT32_C(1000) - 1u);
    IPC0bits.T1IP = 1u;
    IFS0bits.T1IF = 0u;
    IEC0bits.T1IE = 1u;
    T1CONbits.TON = 1u;
    __builtin_enable_interrupts();
    return mcu_hal_time_bind(&source);
}

mcu_hal_status_t migration_stm32_bindings(void)
{
    const mcu_hal_stm32_adc_binding_t adc = {
        0u, MCU_HAL_ADC_REF_VDD, UINT32_C(3300000),
        UINT16_C(4095), UINT32_C(100),
    };
    const mcu_hal_stm32_tim_binding_t timer = {
        0u, CK_FCY_HZ, UINT32_C(100),
    };
    mcu_hal_status_t status;

    status = mcu_hal_stm32_gpio_bind(
        GPIOA, GPIO_PIN_5, CK_GPIO_STATUS, MCU_HAL_STM32_GPIO_GENERIC);
    if (status != MCU_HAL_OK) return status;
    status = mcu_hal_stm32_clock_bind(SPI2, CK_FCY_HZ);
    if (status != MCU_HAL_OK) return status;
    status = mcu_hal_stm32_adc_bind(ADC1, &adc);
    if (status != MCU_HAL_OK) return status;
    return mcu_hal_stm32_tim_bind(TIM1, &timer);
}
