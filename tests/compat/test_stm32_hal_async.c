#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "stm32l4xx_hal.h"
#include "mcu_hal/time.h"
#include "mock_native.h"

static mcu_hal_tick_t s_tick;
static unsigned s_spi_done;
static unsigned s_i2c_done;
static unsigned s_adc_done;
static unsigned s_error;

static mcu_hal_tick_t fake_now(void)
{
    return s_tick++;
}

void HAL_SPI_TxRxCpltCallback(SPI_HandleTypeDef *handle)
{
    assert(handle != NULL);
    ++s_spi_done;
}

void HAL_I2C_MemRxCpltCallback(I2C_HandleTypeDef *handle)
{
    assert(handle != NULL);
    ++s_i2c_done;
}

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *handle)
{
    assert(handle != NULL);
    assert(HAL_ADC_GetValue(handle) == UINT16_C(0x0555));
    ++s_adc_done;
}

void HAL_SPI_ErrorCallback(SPI_HandleTypeDef *handle)
{
    (void)handle;
    ++s_error;
}

void HAL_I2C_ErrorCallback(I2C_HandleTypeDef *handle)
{
    (void)handle;
    ++s_error;
}

void HAL_ADC_ErrorCallback(ADC_HandleTypeDef *handle)
{
    (void)handle;
    ++s_error;
}

static void fixture(void)
{
    const mcu_hal_time_source_t time_source = { fake_now, 100u };
    const mcu_hal_stm32_i2c_binding_t i2c_binding = {
        0u, UINT32_C(100000), 100u,
    };
    const mcu_hal_stm32_adc_binding_t adc_binding = {
        0u, MCU_HAL_ADC_REF_VDD, UINT32_C(3300000), UINT16_C(4095), 100u,
    };

    mcu_hal_time_unbind();
    mock_native_reset();
    s_tick = 0u;
    s_spi_done = 0u;
    s_i2c_done = 0u;
    s_adc_done = 0u;
    s_error = 0u;
    assert(mcu_hal_time_bind(&time_source) == MCU_HAL_OK);
    assert(HAL_Init() == HAL_OK);
    assert(mcu_hal_stm32_clock_bind(SPI2, UINT32_C(8000000)) == MCU_HAL_OK);
    assert(mcu_hal_stm32_i2c_bind(I2C1, &i2c_binding) == MCU_HAL_OK);
    assert(mcu_hal_stm32_adc_bind(ADC1, &adc_binding) == MCU_HAL_OK);
}

int main(void)
{
    SPI_HandleTypeDef spi;
    I2C_HandleTypeDef i2c;
    ADC_HandleTypeDef adc;
    ADC_ChannelConfTypeDef channel;
    uint8_t tx[2] = { UINT8_C(0x80), 0u };
    uint8_t rx[2] = { 0u, 0u };
    uint8_t sensor[2] = { 0u, 0u };

    fixture();
    memset(&spi, 0, sizeof(spi));
    spi.Instance = SPI2;
    spi.Init.Mode = SPI_MODE_MASTER;
    spi.Init.Direction = SPI_DIRECTION_2LINES;
    spi.Init.DataSize = SPI_DATASIZE_8BIT;
    spi.Init.CLKPolarity = SPI_POLARITY_LOW;
    spi.Init.CLKPhase = SPI_PHASE_1EDGE;
    spi.Init.NSS = SPI_NSS_SOFT;
    spi.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_8;
    spi.Init.FirstBit = SPI_FIRSTBIT_MSB;
    spi.Init.TIMode = SPI_TIMODE_DISABLE;
    spi.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
    assert(HAL_SPI_Init(&spi) == HAL_OK);

    memset(&i2c, 0, sizeof(i2c));
    i2c.Instance = I2C1;
    i2c.Init.ClockSpeed = UINT32_C(100000);
    i2c.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    i2c.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    i2c.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    i2c.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
    assert(HAL_I2C_Init(&i2c) == HAL_OK);

    memset(&adc, 0, sizeof(adc));
    memset(&channel, 0, sizeof(channel));
    adc.Instance = ADC1;
    adc.Init.Resolution = ADC_RESOLUTION_12B;
    channel.Channel = ADC_CHANNEL_0;
    channel.Rank = ADC_REGULAR_RANK_1;
    assert(HAL_ADC_Init(&adc) == HAL_OK);
    assert(HAL_ADC_ConfigChannel(&adc, &channel) == HAL_OK);

    assert(HAL_SPI_TransmitReceive_IT(&spi, tx, rx, 2u) == HAL_OK);
    assert(HAL_I2C_Mem_Read_IT(
        &i2c, (uint16_t)(UINT16_C(0x44) << 1), 0u,
        I2C_MEMADD_SIZE_8BIT, sensor, 2u) == HAL_OK);
    assert(HAL_ADC_Start_IT(&adc) == HAL_OK);
    assert(mcu_hal_stm32_service_pending());
    assert(HAL_SPI_TransmitReceive(&spi, tx, rx, 2u, 1u) == HAL_BUSY);
    assert(HAL_SPI_Init(&spi) == HAL_BUSY);
    assert(HAL_SPI_DeInit(&spi) == HAL_BUSY);
    assert(HAL_I2C_Master_Receive(&i2c, 0x88u, sensor, 2u, 1u) == HAL_BUSY);
    assert(HAL_I2C_Init(&i2c) == HAL_BUSY);
    assert(HAL_I2C_DeInit(&i2c) == HAL_BUSY);
    assert(HAL_ADC_ConfigChannel(&adc, &channel) == HAL_BUSY);
    assert(HAL_ADC_PollForConversion(&adc, 1u) == HAL_BUSY);
    assert(mock_native.spi_transfer_calls == 0u);
    assert(mock_native.i2c_transfer_calls == 0u);
    assert(mock_native.adc_read_calls == 0u);

    HAL_SPI_IRQHandler(&spi);
    HAL_I2C_EV_IRQHandler(&i2c);
    HAL_ADC_IRQHandler(&adc);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_ENOTSUP);
    assert(mock_native.spi_transfer_calls == 0u);
    assert(mock_native.i2c_transfer_calls == 0u);
    assert(mock_native.adc_read_calls == 0u);
    assert(s_spi_done == 0u && s_i2c_done == 0u && s_adc_done == 0u);

    mcu_hal_stm32_service();
    assert(!mcu_hal_stm32_service_pending());
    assert(s_spi_done == 1u);
    assert(s_i2c_done == 1u);
    assert(s_adc_done == 1u);
    assert(s_error == 0u);
    assert(rx[0] == UINT8_C(0xA5));
    assert(sensor[0] == UINT8_C(0x5A));

    assert(HAL_ADC_Start_DMA(&adc, NULL, 4u) == HAL_ERROR);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_ENOTSUP);
    assert(HAL_TIMEx_PWMN_Start(NULL, TIM_CHANNEL_1) == HAL_ERROR);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_ENOTSUP);
    assert(HAL_ADCEx_Calibration_Start(&adc, 0u) == HAL_ERROR);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_ENOTSUP);

    assert(HAL_ADC_Start_IT(&adc) == HAL_OK);
    assert(HAL_ADC_DeInit(&adc) == HAL_OK);
    assert(!mcu_hal_stm32_service_pending());
    mcu_hal_stm32_service();
    assert(s_adc_done == 1u); /* No callback into a deinitialized handle. */
    puts("STM32 service-driven IT and DMA fail-closed tests: PASS");
    return 0;
}
