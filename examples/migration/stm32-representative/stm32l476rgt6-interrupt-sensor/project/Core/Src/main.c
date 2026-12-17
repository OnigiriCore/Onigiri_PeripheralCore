#include "main.h"

SPI_HandleTypeDef hspi1;
I2C_HandleTypeDef hi2c1;
ADC_HandleTypeDef hadc1;
IWDG_HandleTypeDef hiwdg;
static uint8_t tx[2] = {0x80, 0x00};
static uint8_t rx[2];
static uint8_t sensor[4];

void app_init(void)
{
    GPIO_InitTypeDef gpio = {0};
    HAL_Init();
    HAL_GPIO_Init(GPIOA, &gpio);
    HAL_SPI_Init(&hspi1);
    HAL_I2C_Init(&hi2c1);
    HAL_ADC_Init(&hadc1);
    HAL_IWDG_Init(&hiwdg);
}

void app_submit(void)
{
    HAL_SPI_TransmitReceive_IT(&hspi1, tx, rx, 2);
    HAL_I2C_Mem_Read_IT(&hi2c1, (uint16_t)(0x44u << 1), 0x00, I2C_MEMADD_SIZE_8BIT, sensor, 4);
    HAL_ADC_Start_IT(&hadc1);
    HAL_IWDG_Refresh(&hiwdg);
}
