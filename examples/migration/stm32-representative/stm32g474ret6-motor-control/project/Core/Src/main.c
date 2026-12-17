#include "main.h"

ADC_HandleTypeDef hadc1;
TIM_HandleTypeDef htim1;
SPI_HandleTypeDef hspi1;
static uint32_t current_samples[64];

void motor_control_init(void)
{
    HAL_Init();
    HAL_ADC_Init(&hadc1);
    HAL_ADCEx_Calibration_Start(&hadc1, ADC_SINGLE_ENDED);
    HAL_TIM_PWM_Init(&htim1);
    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
    HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_1);
    HAL_SPI_Init(&hspi1);
}

void motor_control_start(void)
{
    HAL_ADC_Start_DMA(&hadc1, current_samples, 64);
}
