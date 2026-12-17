#include <stdint.h>
#include <string.h>

#include "migration_platform.h"
#include "stm32f4xx_hal.h"

static SPI_HandleTypeDef hspi2;
static I2C_HandleTypeDef hi2c1;
static ADC_HandleTypeDef hadc1;
static TIM_HandleTypeDef htim3;

static volatile uint32_t latest_adc;
static volatile HAL_StatusTypeDef last_bus_status;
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
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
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
}

static void MX_ADC1_Init(void)
{
    ADC_ChannelConfTypeDef channel = {0};
    memset(&hadc1, 0, sizeof(hadc1));
    hadc1.Instance = ADC1;
    hadc1.Init.Resolution = ADC_RESOLUTION_12B;
    hadc1.Init.ScanConvMode = DISABLE;
    hadc1.Init.ContinuousConvMode = DISABLE;
    hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
    if (HAL_ADC_Init(&hadc1) != HAL_OK) Error_Handler(40u);
    channel.Channel = ADC_CHANNEL_0;
    channel.Rank = ADC_REGULAR_RANK_1;
    channel.SamplingTime = 0u; /* Target binding owns acquisition timing, not ST cycles. */
    if (HAL_ADC_ConfigChannel(&hadc1, &channel) != HAL_OK) Error_Handler(41u);
}

static void MX_TIM3_Init(void)
{
    TIM_OC_InitTypeDef output = {0};
    memset(&htim3, 0, sizeof(htim3));
    htim3.Instance = TIM3;
    htim3.Init.Prescaler = 3u;
    htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
    htim3.Init.Period = 999u;
    if (HAL_TIM_PWM_Init(&htim3) != HAL_OK) Error_Handler(50u);
    output.OCMode = TIM_OCMODE_PWM1;
    output.Pulse = 500u;
    output.OCPolarity = TIM_OCPOLARITY_HIGH;
    output.OCFastMode = TIM_OCFAST_DISABLE;
    if (HAL_TIM_PWM_ConfigChannel(&htim3, &output, TIM_CHANNEL_1) != HAL_OK) {
        Error_Handler(51u);
    }
}

int main(void)
{
    uint8_t spi_tx[2] = { UINT8_C(0x9F), 0u };
    uint8_t spi_rx[2] = { 0u, 0u };
    uint8_t sensor[2] = { 0u, 0u };

    if (migration_platform_initialize() != MCU_HAL_OK) Error_Handler(1u);
    if (HAL_Init() != HAL_OK) Error_Handler(2u);
    if (migration_stm32_bindings() != MCU_HAL_OK) Error_Handler(3u);
    MX_GPIO_Init();
    MX_SPI2_Init();
    MX_I2C1_Init();
    MX_ADC1_Init();
    MX_TIM3_Init();

    /* STM32 IWDG prescaler/reload programming is an explicit migration gap. */
    if (HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1) != HAL_OK) Error_Handler(60u);

    for (;;) {
        HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_5);
        last_bus_status = HAL_SPI_TransmitReceive(
            &hspi2, spi_tx, spi_rx, (uint16_t)sizeof(spi_tx), 10u);
        last_bus_status = HAL_I2C_Mem_Read(
            &hi2c1, (uint16_t)(UINT16_C(0x48) << 1), 0u,
            I2C_MEMADD_SIZE_8BIT, sensor, (uint16_t)sizeof(sensor), 10u);
        if (HAL_ADC_Start(&hadc1) == HAL_OK &&
            HAL_ADC_PollForConversion(&hadc1, 10u) == HAL_OK) {
            latest_adc = HAL_ADC_GetValue(&hadc1);
            __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, latest_adc & 0x03FFu);
        }
        (void)HAL_ADC_Stop(&hadc1);
        HAL_Delay(10u);
    }
}
