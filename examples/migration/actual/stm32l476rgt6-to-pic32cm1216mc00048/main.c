#include <stdint.h>
#include <string.h>

#include "migration_platform.h"
#include "stm32l4xx_hal.h"

static SPI_HandleTypeDef hspi2;
static I2C_HandleTypeDef hi2c1;
static ADC_HandleTypeDef hadc1;
static uint8_t spi_tx[2] = { UINT8_C(0x80), 0u };
static uint8_t spi_rx[2];
static uint8_t sensor[4];
static volatile uint32_t adc_sample;
static volatile uint8_t spi_done = 1u;
static volatile uint8_t i2c_done = 1u;
static volatile uint8_t adc_done = 1u;
static volatile uint32_t migration_fault;

static void Error_Handler(uint32_t code)
{
    migration_fault = code;
    for (;;) {
    }
}

static void MX_GPIO_Init(void)
{
    GPIO_InitTypeDef gpio = {0};
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);
    gpio.Pin = GPIO_PIN_5;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &gpio);
    if (mcu_hal_stm32_last_status() != MCU_HAL_OK) Error_Handler(10u);
}

static void MX_SPI2_Init(void)
{
    memset(&hspi2, 0, sizeof(hspi2));
    hspi2.Instance = SPI2;
    hspi2.Init.Mode = SPI_MODE_MASTER;
    hspi2.Init.Direction = SPI_DIRECTION_2LINES;
    hspi2.Init.DataSize = SPI_DATASIZE_8BIT;
    hspi2.Init.CLKPolarity = SPI_POLARITY_LOW;
    hspi2.Init.CLKPhase = SPI_PHASE_1EDGE;
    hspi2.Init.NSS = SPI_NSS_SOFT;
    hspi2.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_16;
    hspi2.Init.FirstBit = SPI_FIRSTBIT_MSB;
    hspi2.Init.TIMode = SPI_TIMODE_DISABLE;
    hspi2.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
    if (HAL_SPI_Init(&hspi2) != HAL_OK) Error_Handler(20u);
}

static void MX_I2C1_Init(void)
{
    memset(&hi2c1, 0, sizeof(hi2c1));
    hi2c1.Instance = I2C1;
    hi2c1.Init.ClockSpeed = UINT32_C(100000);
    hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
    if (HAL_I2C_Init(&hi2c1) != HAL_OK) Error_Handler(30u);
    /* STM32 analog/digital filter controls are explicit target adaptations. */
}

static void MX_ADC1_Init(void)
{
    ADC_ChannelConfTypeDef channel = {0};
    memset(&hadc1, 0, sizeof(hadc1));
    hadc1.Instance = ADC1;
    hadc1.Init.Resolution = ADC_RESOLUTION_12B;
    if (HAL_ADC_Init(&hadc1) != HAL_OK) Error_Handler(40u);
    channel.Channel = ADC_CHANNEL_0;
    channel.Rank = ADC_REGULAR_RANK_1;
    if (HAL_ADC_ConfigChannel(&hadc1, &channel) != HAL_OK) Error_Handler(41u);
    /* STM32 ADC calibration is not claimed equivalent by this static port. */
}

void HAL_SPI_TxRxCpltCallback(SPI_HandleTypeDef *handle)
{
    if (handle == &hspi2) spi_done = 1u;
}
void HAL_SPI_ErrorCallback(SPI_HandleTypeDef *handle)
{
    if (handle == &hspi2) spi_done = 1u;
}
void HAL_I2C_MemRxCpltCallback(I2C_HandleTypeDef *handle)
{
    if (handle == &hi2c1) i2c_done = 1u;
}
void HAL_I2C_ErrorCallback(I2C_HandleTypeDef *handle)
{
    if (handle == &hi2c1) i2c_done = 1u;
}
void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *handle)
{
    if (handle == &hadc1) {
        adc_sample = HAL_ADC_GetValue(handle);
        (void)HAL_ADC_Stop_IT(handle);
        adc_done = 1u;
    }
}
void HAL_ADC_ErrorCallback(ADC_HandleTypeDef *handle)
{
    if (handle == &hadc1) adc_done = 1u;
}

int main(void)
{
    if (migration_platform_initialize() != MCU_HAL_OK) Error_Handler(1u);
    if (HAL_Init() != HAL_OK) Error_Handler(2u);
    if (migration_stm32_bindings() != MCU_HAL_OK) Error_Handler(3u);
    MX_GPIO_Init();
    MX_SPI2_Init();
    MX_I2C1_Init();
    MX_ADC1_Init();

    for (;;) {
        if (spi_done != 0u) {
            spi_done = 0u;
            if (HAL_SPI_TransmitReceive_IT(
                    &hspi2, spi_tx, spi_rx, (uint16_t)sizeof(spi_tx)) != HAL_OK) {
                spi_done = 1u;
            }
        }
        if (i2c_done != 0u) {
            i2c_done = 0u;
            if (HAL_I2C_Mem_Read_IT(
                    &hi2c1, (uint16_t)(UINT16_C(0x44) << 1), 0u,
                    I2C_MEMADD_SIZE_8BIT, sensor, (uint16_t)sizeof(sensor)) != HAL_OK) {
                i2c_done = 1u;
            }
        }
        if (adc_done != 0u) {
            adc_done = 0u;
            if (HAL_ADC_Start_IT(&hadc1) != HAL_OK) adc_done = 1u;
        }
        mcu_hal_stm32_service();
        HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_5);
        HAL_Delay(20u);
    }
}
