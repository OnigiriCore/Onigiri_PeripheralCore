#include <xc.h>
#include <stdint.h>

#include "mc_board.h"
#include "mc_platform.h"
#include "migration_platform.h"
#include "mcu_hal/time.h"
#include "stm32l4xx_hal.h"

#define MIGRATION_SYSTICK_CTRL (*(volatile uint32_t *)UINT32_C(0xE000E010))
#define MIGRATION_SYSTICK_LOAD (*(volatile uint32_t *)UINT32_C(0xE000E014))
#define MIGRATION_SYSTICK_VAL  (*(volatile uint32_t *)UINT32_C(0xE000E018))
#define MIGRATION_SYSTICK_ENABLE UINT32_C(0x7)

static volatile mcu_hal_tick_t s_tick;

static mcu_hal_tick_t migration_now(void)
{
    return s_tick;
}

void SysTick_Handler(void)
{
    ++s_tick;
}

mcu_hal_status_t migration_platform_initialize(void)
{
    const mcu_hal_time_source_t source = { migration_now, UINT32_C(1000) };
    mcu_hal_status_t status;

    status = mc_hal_platform_initialize();
    if (status != MCU_HAL_OK) {
        return status;
    }
    mcu_hal_time_unbind();
    s_tick = 0u;
    MIGRATION_SYSTICK_CTRL = 0u;
    MIGRATION_SYSTICK_LOAD = PIC32CM_MC_CORE_CLOCK_HZ / UINT32_C(1000) - 1u;
    MIGRATION_SYSTICK_VAL = 0u;
    MIGRATION_SYSTICK_CTRL = MIGRATION_SYSTICK_ENABLE;
    return mcu_hal_time_bind(&source);
}

mcu_hal_status_t migration_stm32_bindings(void)
{
    const mcu_hal_stm32_i2c_binding_t i2c = {
        0u, UINT32_C(100000), UINT32_C(100),
    };
    const mcu_hal_stm32_adc_binding_t adc = {
        0u, MCU_HAL_ADC_REF_INTERNAL, UINT32_C(1650000),
        UINT16_C(4095), UINT32_C(100),
    };
    const mcu_hal_stm32_tim_binding_t timer = {
        0u, PIC32CM_MC_PWM_CLOCK_HZ, UINT32_C(100),
    };
    mcu_hal_status_t status;

    status = mcu_hal_stm32_gpio_bind(
        GPIOA, GPIO_PIN_5, PIC32CM_MC_GPIO_STATUS,
        MCU_HAL_STM32_GPIO_GENERIC);
    if (status != MCU_HAL_OK) return status;
    status = mcu_hal_stm32_clock_bind(SPI2, PIC32CM_MC_SERCOM_CLOCK_HZ);
    if (status != MCU_HAL_OK) return status;
    status = mcu_hal_stm32_i2c_bind(I2C1, &i2c);
    if (status != MCU_HAL_OK) return status;
    status = mcu_hal_stm32_adc_bind(ADC1, &adc);
    if (status != MCU_HAL_OK) return status;
    return mcu_hal_stm32_tim_bind(TIM3, &timer);
}
