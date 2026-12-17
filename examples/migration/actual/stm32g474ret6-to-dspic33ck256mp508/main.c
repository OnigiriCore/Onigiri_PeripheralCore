#include <stdint.h>
#include <string.h>

#include "migration_platform.h"
#include "stm32g4xx_hal.h"

static ADC_HandleTypeDef hadc1;
static TIM_HandleTypeDef htim1;
static SPI_HandleTypeDef hspi2;
static volatile uint32_t current_sample;
static volatile uint8_t adc_done = 1u;
static volatile uint32_t migration_fault;
static uint8_t gate_driver_command[2] = { UINT8_C(0x80), 0u };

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

static void MX_ADC1_Init(void)
{
    ADC_ChannelConfTypeDef channel = {0};
    memset(&hadc1, 0, sizeof(hadc1));
    hadc1.Instance = ADC1;
    hadc1.Init.Resolution = ADC_RESOLUTION_12B;
    hadc1.Init.ContinuousConvMode = DISABLE;
    if (HAL_ADC_Init(&hadc1) != HAL_OK) Error_Handler(20u);
    channel.Channel = ADC_CHANNEL_0;
    channel.Rank = ADC_REGULAR_RANK_1;
    if (HAL_ADC_ConfigChannel(&hadc1, &channel) != HAL_OK) Error_Handler(21u);
}

static void MX_TIM1_Init(void)
{
    TIM_OC_InitTypeDef output = {0};
    memset(&htim1, 0, sizeof(htim1));
    htim1.Instance = TIM1;
    htim1.Init.Prescaler = 0u;
    htim1.Init.CounterMode = TIM_COUNTERMODE_CENTERALIGNED1;
    htim1.Init.Period = 999u;
    if (HAL_TIM_PWM_Init(&htim1) != HAL_OK) Error_Handler(30u);
    output.OCMode = TIM_OCMODE_PWM1;
    output.Pulse = 500u;
    output.OCPolarity = TIM_OCPOLARITY_HIGH;
    if (HAL_TIM_PWM_ConfigChannel(&htim1, &output, TIM_CHANNEL_1) != HAL_OK) {
        Error_Handler(31u);
    }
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
    if (HAL_SPI_Init(&hspi2) != HAL_OK) Error_Handler(40u);
}

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *handle)
{
    if (handle == &hadc1) {
        current_sample = HAL_ADC_GetValue(handle);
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
    MX_ADC1_Init();
    MX_TIM1_Init();
    MX_SPI2_Init();

    /* High-side PWM is preserved. Complementary/dead-time/fault semantics stay open. */
    if (HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1) != HAL_OK) Error_Handler(50u);

    for (;;) {
        if (adc_done != 0u) {
            adc_done = 0u;
            if (HAL_ADC_Start_IT(&hadc1) != HAL_OK) adc_done = 1u;
        }
        mcu_hal_stm32_service();
        (void)HAL_SPI_Transmit(
            &hspi2, gate_driver_command,
            (uint16_t)sizeof(gate_driver_command), 10u);
        __HAL_TIM_SET_COMPARE(
            &htim1, TIM_CHANNEL_1,
            400u + (current_sample & UINT32_C(0x00FF)));
        HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_5);
        HAL_Delay(10u);
    }
}
