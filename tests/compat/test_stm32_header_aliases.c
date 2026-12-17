#include "stm32f4xx_hal_def.h"
#include "stm32f4xx_hal_gpio.h"
#include "stm32f4xx_hal_spi.h"
#include "stm32f4xx_hal_i2c.h"
#include "stm32f4xx_hal_adc.h"
#include "stm32f4xx_hal_tim.h"
#include "stm32f4xx_hal_iwdg.h"
#include "stm32g4xx_hal.h"
#include "stm32g4xx_hal_spi.h"
#include "stm32h7xx_hal.h"
#include "stm32h7xx_hal_i2c.h"
#include "stm32l4xx_hal.h"
#include "stm32l4xx_hal_adc.h"

_Static_assert(MCU_HAL_STM32_BLOCKING_PROFILE == 1, "blocking profile");
_Static_assert(MCU_HAL_STM32_INTERRUPT_PROFILE == 1, "service-driven interrupt profile");
_Static_assert(MCU_HAL_STM32_DMA_PROFILE == 0, "DMA not claimed");

int stm32_header_aliases_compile(void)
{
    SPI_HandleTypeDef spi = {0};
    I2C_HandleTypeDef i2c = {0};
    ADC_HandleTypeDef adc = {0};
    TIM_HandleTypeDef tim = {0};
    IWDG_HandleTypeDef wdt = {0};
    return (int)(spi.ErrorCode + i2c.ErrorCode + adc.ErrorCode +
                 tim.ErrorCode + wdt.ErrorCode);
}
