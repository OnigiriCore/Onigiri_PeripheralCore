#include "stm32f4xx_hal.h"
void app(void) {
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_RESET);
    (void)HAL_SPI_TransmitReceive(&hspi1, tx, rx, 4, 100);
    (void)HAL_I2C_Mem_Read(&hi2c1, 0xA0, 0x10, I2C_MEMADD_SIZE_8BIT, data, 2, 100);
    (void)HAL_ADC_Start(&hadc1);
    (void)HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
}
