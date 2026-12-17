#include "main.h"

ETH_HandleTypeDef heth;
QSPI_HandleTypeDef hqspi;
SAI_HandleTypeDef hsai1;
SPI_HandleTypeDef hspi2;
I2C_HandleTypeDef hi2c1;
ADC_HandleTypeDef hadc1;
static uint8_t tx[256];
static uint8_t rx[256];
static uint32_t samples[128];

void gateway_init(void)
{
    HAL_Init();
    HAL_ETH_Init(&heth);
    HAL_QSPI_Init(&hqspi);
    HAL_SAI_Init(&hsai1);
    HAL_SPI_Init(&hspi2);
    HAL_I2C_Init(&hi2c1);
    HAL_ADC_Init(&hadc1);
}

void gateway_start(void)
{
    QSPI_CommandTypeDef command = {0};
    HAL_ETH_Start(&heth);
    HAL_QSPI_Command(&hqspi, &command, 10);
    HAL_SAI_Transmit_DMA(&hsai1, tx, 256);
    HAL_SPI_TransmitReceive_DMA(&hspi2, tx, rx, 256);
    HAL_I2C_Mem_Read_DMA(&hi2c1, (uint16_t)(0x50u << 1), 0, I2C_MEMADD_SIZE_16BIT, rx, 32);
    HAL_ADC_Start_DMA(&hadc1, samples, 128);
}
