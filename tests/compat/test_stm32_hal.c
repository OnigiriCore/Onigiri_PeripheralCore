#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "stm32f4xx_hal.h"
#include "mcu_hal/time.h"
#include "mock_native.h"

static mcu_hal_tick_t s_tick;

static mcu_hal_tick_t fake_now(void)
{
    return s_tick++;
}

static void fixture(void)
{
    const mcu_hal_time_source_t time_source = { fake_now, 100u };

    mcu_hal_time_unbind();
    mock_native_reset();
    s_tick = 0u;
    assert(mcu_hal_time_bind(&time_source) == MCU_HAL_OK);
    assert(HAL_Init() == HAL_OK);
}

static void test_gpio(void)
{
    GPIO_InitTypeDef init;

    fixture();
    assert(mcu_hal_stm32_gpio_bind(
               GPIOA,
               GPIO_PIN_5,
               (mcu_hal_gpio_t)UINT16_C(0x1234),
               MCU_HAL_STM32_GPIO_GENERIC) == MCU_HAL_OK);

    memset(&init, 0, sizeof(init));
    init.Pin = GPIO_PIN_5;
    init.Mode = GPIO_MODE_OUTPUT_PP;
    init.Pull = GPIO_NOPULL;
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_SET);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_OK);
    assert(mock_native.gpio_write_calls == 0u); /* No illegal native input write. */
    HAL_GPIO_Init(GPIOA, &init);
    assert(mock_native.gpio_config.initial_level);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_OK);
    assert(mock_native.gpio_config.direction == MCU_HAL_GPIO_OUTPUT);

    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_SET);
    assert(HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_5) == GPIO_PIN_SET);
    mock_native.gpio_level = false; /* External sense disagrees with output latch. */
    HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_5);
    assert(!mock_native.gpio_level);
    {
        unsigned writes = mock_native.gpio_write_calls;
        HAL_GPIO_DeInit(GPIOA, GPIO_PIN_5);
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_SET);
        assert(mock_native.gpio_write_calls == writes);
        HAL_GPIO_Init(GPIOA, &init);
        assert(mock_native.gpio_config.initial_level);
    }

    init.Pull = GPIO_PULLDOWN;
    HAL_GPIO_Init(GPIOA, &init);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_ENOTSUP);
}

static void test_spi(void)
{
    SPI_HandleTypeDef handle;
    uint8_t tx[2] = { UINT8_C(0x9F), 0u };
    uint8_t rx[2] = { 0u, 0u };

    fixture();
    assert(mcu_hal_stm32_clock_bind(SPI1, UINT32_C(8000000)) ==
           MCU_HAL_OK);
    memset(&handle, 0, sizeof(handle));
    handle.Instance = SPI1;
    handle.Init.Mode = SPI_MODE_MASTER;
    handle.Init.Direction = SPI_DIRECTION_2LINES;
    handle.Init.DataSize = SPI_DATASIZE_8BIT;
    handle.Init.CLKPolarity = SPI_POLARITY_LOW;
    handle.Init.CLKPhase = SPI_PHASE_1EDGE;
    handle.Init.NSS = SPI_NSS_SOFT;
    handle.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_8;
    handle.Init.FirstBit = SPI_FIRSTBIT_MSB;
    handle.Init.TIMode = SPI_TIMODE_DISABLE;
    handle.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;

    assert(HAL_SPI_Init(&handle) == HAL_OK);
    assert(mock_native.spi_config.frequency_hz == UINT32_C(1000000));
    assert(mock_native.spi_config.cs_owner == MCU_HAL_SPI_CS_EXTERNAL);
    {
        unsigned opened = mock_native.spi_open_calls;
        unsigned closed = mock_native.spi_close_calls;
        handle.Init.CLKPolarity = 99u;
        assert(HAL_SPI_Init(&handle) == HAL_ERROR);
        assert(mcu_hal_stm32_last_status() == MCU_HAL_ENOTSUP);
        assert(mock_native.spi_open_calls == opened);
        assert(mock_native.spi_close_calls == closed);
        handle.Init.CLKPolarity = SPI_POLARITY_LOW;
    }

    assert(HAL_SPI_TransmitReceive(&handle, tx, rx, 2u, 5u) == HAL_OK);
    assert(HAL_SPI_TransmitReceive(&handle, tx, rx, 2u, HAL_MAX_DELAY) == HAL_ERROR);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_ENOTSUP);
    assert(HAL_SPI_TransmitReceive(&handle, tx, rx, 2u, 0u) == HAL_ERROR);
    assert(rx[0] == UINT8_C(0xA5));
    assert(HAL_SPI_GetState(&handle) == HAL_SPI_STATE_READY);
    {
        unsigned calls = mock_native.spi_transfer_calls;
        assert(HAL_SPI_TransmitReceive(&handle, tx, NULL, 2u, 5u) == HAL_ERROR);
        assert(mcu_hal_stm32_last_status() == MCU_HAL_EINVAL);
        assert(HAL_SPI_TransmitReceive_IT(&handle, NULL, rx, 2u) == HAL_ERROR);
        assert(mcu_hal_stm32_last_status() == MCU_HAL_EINVAL);
        assert(mock_native.spi_transfer_calls == calls);
    }
}

static void test_i2c(void)
{
    const mcu_hal_stm32_i2c_binding_t binding = {
        0u,
        UINT32_C(400000),
        20u,
    };
    I2C_HandleTypeDef handle;
    uint8_t data[2] = { 0u, 0u };

    fixture();
    assert(mcu_hal_stm32_i2c_bind(I2C1, &binding) == MCU_HAL_OK);
    memset(&handle, 0, sizeof(handle));
    handle.Instance = I2C1;
    handle.Init.ClockSpeed = UINT32_C(400000);
    handle.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    handle.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    handle.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    handle.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;

    assert(HAL_I2C_Init(&handle) == HAL_OK);
    assert(HAL_I2C_Mem_Read(
               &handle,
               (uint16_t)(UINT16_C(0x50) << 1),
               UINT16_C(0x10),
               I2C_MEMADD_SIZE_8BIT,
               data,
               2u,
               10u) == HAL_OK);
    assert(mock_native.i2c_address == UINT16_C(0x50));
    assert(mock_native.i2c_write_length == 1u);
    assert(mock_native.i2c_write[0] == UINT8_C(0x10));
    assert(mock_native.i2c_read_length == 2u);
    assert(data[0] == UINT8_C(0x5A));

    {
        unsigned calls = mock_native.i2c_transfer_calls;
        assert(HAL_I2C_Master_Transmit(&handle, 0x0Eu, data, 1u, 10u) == HAL_ERROR);
        assert(HAL_I2C_Master_Transmit(&handle, 0xF0u, data, 1u, 10u) == HAL_ERROR);
        assert(HAL_I2C_Master_Transmit(&handle, 0x11u, data, 1u, 10u) == HAL_ERROR);
        assert(mock_native.i2c_transfer_calls == calls);
        assert(HAL_I2C_Master_Transmit(&handle, 0x10u, data, 1u, 10u) == HAL_OK);
        assert(mock_native.i2c_address == 0x08u);
        assert(HAL_I2C_Master_Transmit(&handle, 0xEEu, data, 1u, 10u) == HAL_OK);
        assert(mock_native.i2c_address == 0x77u);
    }
    assert(HAL_I2C_DeInit(&handle) == HAL_OK);
    handle.Init.ClockSpeed = 0u;
    handle.Init.Timing = UINT32_C(0x00F07BFF);
    assert(HAL_I2C_Init(&handle) == HAL_OK);
    assert(mock_native.i2c_config.frequency_hz == UINT32_C(400000));

    assert(HAL_I2C_IsDeviceReady(
               &handle,
               (uint16_t)(UINT16_C(0x50) << 1),
               2u,
               10u) == HAL_ERROR);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_ENOTSUP);
}

static void test_adc(void)
{
    const mcu_hal_stm32_adc_binding_t binding = {
        0u,
        MCU_HAL_ADC_REF_VDD,
        UINT32_C(3300000),
        UINT16_C(4095),
        20u,
    };
    ADC_HandleTypeDef handle;
    ADC_ChannelConfTypeDef channel;

    fixture();
    assert(mcu_hal_stm32_adc_bind(ADC1, &binding) == MCU_HAL_OK);
    memset(&handle, 0, sizeof(handle));
    memset(&channel, 0, sizeof(channel));
    handle.Instance = ADC1;
    handle.Init.Resolution = ADC_RESOLUTION_12B;
    channel.Channel = ADC_CHANNEL_4;
    channel.Rank = ADC_REGULAR_RANK_1;

    handle.Init.Resolution = ADC_RESOLUTION_10B;
    assert(HAL_ADC_Init(&handle) == HAL_ERROR); /* binding is 12-bit */
    handle.Init.Resolution = ADC_RESOLUTION_12B;
    handle.Init.ContinuousConvMode = 1u;
    assert(HAL_ADC_Init(&handle) == HAL_ERROR);
    handle.Init.ContinuousConvMode = 0u;
    assert(HAL_ADC_Init(&handle) == HAL_OK);
    assert(HAL_ADC_ConfigChannel(&handle, &channel) == HAL_OK);
    assert(HAL_ADC_Start(&handle) == HAL_OK);
    assert(HAL_ADC_PollForConversion(&handle, 5u) == HAL_OK);
    assert(HAL_ADC_GetValue(&handle) == UINT16_C(0x0555));
    assert(mock_native.adc_channel == ADC_CHANNEL_4);
    assert(HAL_ADC_Stop(&handle) == HAL_OK);
}

static void test_pwm_and_wdt(void)
{
    const mcu_hal_stm32_tim_binding_t binding = {
        0u,
        UINT32_C(48000000),
        20u,
    };
    TIM_HandleTypeDef timer;
    TIM_OC_InitTypeDef output;
    IWDG_HandleTypeDef watchdog;

    fixture();
    assert(mcu_hal_stm32_tim_bind(TIM1, &binding) == MCU_HAL_OK);
    memset(&timer, 0, sizeof(timer));
    memset(&output, 0, sizeof(output));
    timer.Instance = TIM1;
    timer.Init.Prescaler = 47u;
    timer.Init.Period = 999u;
    timer.Init.CounterMode = TIM_COUNTERMODE_UP;
    output.OCMode = TIM_OCMODE_PWM1;
    output.Pulse = 250u;
    output.OCPolarity = TIM_OCPOLARITY_HIGH;

    assert(HAL_TIM_PWM_Init(&timer) == HAL_OK);
    assert(HAL_TIM_PWM_ConfigChannel(
               &timer,
               &output,
               TIM_CHANNEL_1) == HAL_OK);
    assert(mock_native.pwm_config.frequency_hz == UINT32_C(1000));
    assert(mock_native.pwm_config.duty_ppm == UINT32_C(250000));
    assert(HAL_TIM_PWM_Start(&timer, TIM_CHANNEL_1) == HAL_OK);
    __HAL_TIM_SET_COMPARE(&timer, TIM_CHANNEL_1, 500u);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_OK);
    assert(mock_native.pwm_duty_ppm == UINT32_C(500000));
    assert(HAL_TIM_PWM_Stop(&timer, TIM_CHANNEL_1) == HAL_OK);

    memset(&watchdog, 0, sizeof(watchdog));
    watchdog.Instance = IWDG;
    assert(HAL_IWDG_Init(&watchdog) == HAL_ERROR);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_ESTATE);
    mock_native.wdt_capability.enabled_at_boot = true;
    assert(HAL_IWDG_Init(&watchdog) == HAL_OK);
    assert(HAL_IWDG_Refresh(&watchdog) == HAL_OK);
    assert(mock_native.wdt_kick_calls == 1u);
}

static void test_tick_units_and_wrap(void)
{
    uint32_t before;
    fixture();
    s_tick = 10u; /* this fixture's native tick is 100 us */
    assert(HAL_GetTick() == 1u);
    s_tick = 20u;
    assert(HAL_GetTick() == 2u);
    fixture();
    s_tick = UINT32_MAX - 5u;
    before = HAL_GetTick();
    s_tick = 4u; /* ten native ticks across wrap = one millisecond */
    assert((uint32_t)(HAL_GetTick() - before) == 1u);
}

static void test_pwm_invalid_configuration(void)
{
    const mcu_hal_stm32_tim_binding_t binding = {0u, UINT32_C(48000000), 20u};
    TIM_HandleTypeDef timer = {0};
    TIM_OC_InitTypeDef output = {0};
    const uint32_t prescalers[] = {
        UINT32_C(2147549183), UINT32_C(2147549184), UINT32_C(2147549185)
    };
    size_t i;

    fixture();
    assert(mcu_hal_stm32_tim_bind(TIM1, &binding) == MCU_HAL_OK);
    timer.Instance = TIM1;
    timer.Init.CounterMode = TIM_COUNTERMODE_CENTERALIGNED1;
    timer.Init.Period = UINT32_C(4294836225);
    output.OCMode = TIM_OCMODE_PWM1;
    output.Pulse = UINT32_C(2147418113);
    output.OCPolarity = TIM_OCPOLARITY_HIGH;
    for (i = 0u; i < sizeof(prescalers) / sizeof(prescalers[0]); ++i) {
        /* Middle case would compute 2^64 + 4 before truncation. */
        timer.Init.Prescaler = prescalers[i];
        assert(HAL_TIM_PWM_ConfigChannel(&timer, &output, TIM_CHANNEL_1) == HAL_ERROR);
        assert(mcu_hal_stm32_last_status() == MCU_HAL_ERANGE);
        assert(mock_native.pwm_open_calls == 0u);
    }
    timer.Init.Prescaler = 47u;
    timer.Init.Period = 999u;
    output.Pulse = 250u;
    assert(HAL_TIM_PWM_Init(&timer) == HAL_OK);
    assert(HAL_TIM_PWM_ConfigChannel(&timer, &output, TIM_CHANNEL_1) == HAL_OK);
    assert(mock_native.pwm_config.frequency_hz == 500u);
    assert(mock_native.pwm_config.duty_ppm == 250000u);
    timer.Init.CounterMode = 4u;
    assert(HAL_TIM_PWM_Init(&timer) == HAL_ERROR);
    assert(HAL_TIM_PWM_ConfigChannel(&timer, &output, TIM_CHANNEL_1) == HAL_ERROR);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_ENOTSUP);
    timer.Init.CounterMode = TIM_COUNTERMODE_UP;
    output.OCPolarity = 2u;
    assert(HAL_TIM_PWM_ConfigChannel(&timer, &output, TIM_CHANNEL_1) == HAL_ERROR);
    assert(mcu_hal_stm32_last_status() == MCU_HAL_ENOTSUP);
    output.OCPolarity = TIM_OCPOLARITY_LOW;
    timer.Init.Period = UINT32_MAX;
    assert(HAL_TIM_PWM_ConfigChannel(&timer, &output, TIM_CHANNEL_1) == HAL_ERROR);
    assert(mock_native.pwm_open_calls == 1u);
    assert(mock_native.pwm_close_calls == 0u);
    assert(timer.CompatOpen[0]);
    timer.Init.Period = 999u;
    assert(HAL_TIM_PWM_ConfigChannel(&timer, &output, TIM_CHANNEL_1) == HAL_OK);
    assert(mock_native.pwm_config.polarity == MCU_HAL_PWM_POLARITY_ACTIVE_LOW);
    assert(HAL_TIM_PWM_DeInit(&timer) == HAL_OK);
}

int main(void)
{
    test_tick_units_and_wrap();
    test_gpio();
    test_spi();
    test_i2c();
    test_adc();
    test_pwm_and_wdt();
    test_pwm_invalid_configuration();
    puts("STM32 blocking HAL compatibility tests: PASS");
    return 0;
}
