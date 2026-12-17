#include "main.h"

SPI_HandleTypeDef hspi1;
I2C_HandleTypeDef hi2c1;
ADC_HandleTypeDef hadc1;
TIM_HandleTypeDef htim3;
IWDG_HandleTypeDef hiwdg;

void app_init(void)
{
    GPIO_InitTypeDef gpio = {0};
    HAL_Init();
    HAL_GPIO_Init(GPIOA, &gpio);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_SET);
    HAL_SPI_Init(&hspi1);
    HAL_I2C_Init(&hi2c1);
    HAL_ADC_Init(&hadc1);
    HAL_TIM_PWM_Init(&htim3);
    HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1);
    HAL_IWDG_Init(&hiwdg);
}

uint32_t app_cycle(void)
{
    uint8_t tx[2] = {0x9f, 0x00};
    uint8_t rx[2] = {0};
    uint8_t sensor[2] = {0};
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_RESET);
    HAL_SPI_TransmitReceive(&hspi1, tx, rx, 2, 10);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_SET);
    HAL_I2C_Mem_Read(&hi2c1, (uint16_t)(0x48u << 1), 0x00, I2C_MEMADD_SIZE_8BIT, sensor, 2, 10);
    HAL_ADC_Start(&hadc1);
    HAL_ADC_PollForConversion(&hadc1, 10);
    HAL_IWDG_Refresh(&hiwdg);
    HAL_Delay(1);
    return HAL_ADC_GetValue(&hadc1);
}
