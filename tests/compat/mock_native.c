#include <string.h>

#include "mock_native.h"

mock_native_state_t mock_native;

void mock_native_reset(void)
{
    memset(&mock_native, 0, sizeof(mock_native));
    mock_native.spi_reply = UINT8_C(0xA5);
    mock_native.i2c_reply = UINT8_C(0x5A);
    mock_native.adc_result = UINT16_C(0x0555);
    mock_native.spi_open_status = MCU_HAL_OK;
    mock_native.spi_transfer_status = MCU_HAL_OK;
    mock_native.i2c_open_status = MCU_HAL_OK;
    mock_native.i2c_transfer_status = MCU_HAL_OK;
    mock_native.adc_open_status = MCU_HAL_OK;
    mock_native.adc_read_status = MCU_HAL_OK;
    mock_native.pwm_status = MCU_HAL_OK;
    mock_native.wdt_status = MCU_HAL_OK;
}

/* Allow the focused GPIO regression to supply its own multi-pin fixture. */
#ifndef MCU_HAL_TEST_EXTERNAL_GPIO
mcu_hal_status_t mcu_hal_gpio_configure(
    mcu_hal_gpio_t pin,
    const mcu_hal_gpio_config_t *config)
{
    if (config == NULL) {
        return MCU_HAL_EINVAL;
    }
    ++mock_native.gpio_configure_calls;
    mock_native.gpio_token = pin;
    mock_native.gpio_config = *config;
    mock_native.gpio_level = config->initial_level;
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_gpio_write(mcu_hal_gpio_t pin, bool level)
{
    ++mock_native.gpio_write_calls;
    mock_native.gpio_token = pin;
    mock_native.gpio_level = level;
    return MCU_HAL_OK;
}

mcu_hal_status_t mcu_hal_gpio_read(mcu_hal_gpio_t pin, bool *level)
{
    if (level == NULL) {
        return MCU_HAL_EINVAL;
    }
    ++mock_native.gpio_read_calls;
    mock_native.gpio_token = pin;
    *level = mock_native.gpio_level;
    return MCU_HAL_OK;
}

#endif

mcu_hal_status_t mcu_hal_spi_open(
    uint8_t bus,
    const mcu_hal_spi_config_t *config)
{
    if (config == NULL) {
        return MCU_HAL_EINVAL;
    }
    ++mock_native.spi_open_calls;
    mock_native.spi_bus = bus;
    mock_native.spi_config = *config;
    return mock_native.spi_open_status;
}

mcu_hal_status_t mcu_hal_spi_transfer(
    uint8_t bus,
    const mcu_hal_spi_transfer_t *transfer)
{
    size_t index;

    if (transfer == NULL || transfer->length > sizeof(mock_native.spi_tx)) {
        return MCU_HAL_EINVAL;
    }
    ++mock_native.spi_transfer_calls;
    mock_native.spi_bus = bus;
    mock_native.spi_length = transfer->length;
    for (index = 0u; index < transfer->length; ++index) {
        mock_native.spi_tx[index] = transfer->tx == NULL ?
            transfer->fill_byte : transfer->tx[index];
        if (transfer->rx != NULL) {
            transfer->rx[index] = (uint8_t)(mock_native.spi_reply + index);
        }
    }
    return mock_native.spi_transfer_status;
}

void mcu_hal_spi_close(uint8_t bus)
{
    ++mock_native.spi_close_calls;
    mock_native.spi_bus = bus;
}

mcu_hal_status_t mcu_hal_i2c_open(
    uint8_t bus,
    const mcu_hal_i2c_config_t *config)
{
    if (config == NULL) {
        return MCU_HAL_EINVAL;
    }
    ++mock_native.i2c_open_calls;
    mock_native.i2c_bus = bus;
    mock_native.i2c_config = *config;
    return mock_native.i2c_open_status;
}

mcu_hal_status_t mcu_hal_i2c_transfer(
    uint8_t bus,
    const mcu_hal_i2c_transfer_t *transfer)
{
    size_t index;

    if (transfer == NULL ||
        transfer->write_length > sizeof(mock_native.i2c_write)) {
        return MCU_HAL_EINVAL;
    }
    ++mock_native.i2c_transfer_calls;
    mock_native.i2c_bus = bus;
    mock_native.i2c_address = transfer->address;
    mock_native.i2c_write_length = transfer->write_length;
    mock_native.i2c_read_length = transfer->read_length;
    if (transfer->write_length != 0u) {
        memcpy(
            mock_native.i2c_write,
            transfer->write_data,
            transfer->write_length);
    }
    for (index = 0u; index < transfer->read_length; ++index) {
        transfer->read_data[index] =
            (uint8_t)(mock_native.i2c_reply + index);
    }
    return mock_native.i2c_transfer_status;
}

void mcu_hal_i2c_close(uint8_t bus)
{
    ++mock_native.i2c_close_calls;
    mock_native.i2c_bus = bus;
}

mcu_hal_status_t mcu_hal_adc_open(
    uint8_t instance,
    const mcu_hal_adc_config_t *config)
{
    if (config == NULL) {
        return MCU_HAL_EINVAL;
    }
    ++mock_native.adc_open_calls;
    mock_native.adc_instance = instance;
    mock_native.adc_config = *config;
    return mock_native.adc_open_status;
}

mcu_hal_status_t mcu_hal_adc_read_raw(
    uint8_t instance,
    uint8_t channel,
    uint16_t *raw)
{
    if (raw == NULL) {
        return MCU_HAL_EINVAL;
    }
    ++mock_native.adc_read_calls;
    mock_native.adc_instance = instance;
    mock_native.adc_channel = channel;
    *raw = mock_native.adc_result;
    return mock_native.adc_read_status;
}

void mcu_hal_adc_close(uint8_t instance)
{
    ++mock_native.adc_close_calls;
    mock_native.adc_instance = instance;
}

mcu_hal_status_t mcu_hal_pwm_open(
    uint8_t instance,
    uint8_t channel,
    const mcu_hal_pwm_config_t *config,
    mcu_hal_pwm_actual_t *actual)
{
    ++mock_native.pwm_open_calls;
    mock_native.pwm_instance = instance;
    mock_native.pwm_channel = channel;
    if (config == NULL || actual == NULL) {
        return MCU_HAL_EINVAL;
    }
    mock_native.pwm_config = *config;
    memset(actual, 0, sizeof(*actual));
    actual->requested_frequency_hz = config->frequency_hz;
    actual->actual_frequency_hz = config->frequency_hz;
    actual->requested_duty_ppm = config->duty_ppm;
    actual->actual_duty_ppm = config->duty_ppm;
    return mock_native.pwm_status;
}

mcu_hal_status_t mcu_hal_pwm_set_duty(
    uint8_t instance,
    uint8_t channel,
    uint32_t duty_ppm,
    mcu_hal_pwm_actual_t *actual)
{
    ++mock_native.pwm_set_duty_calls;
    mock_native.pwm_instance = instance;
    mock_native.pwm_channel = channel;
    mock_native.pwm_duty_ppm = duty_ppm;
    if (actual != NULL) {
        actual->requested_duty_ppm = duty_ppm;
        actual->actual_duty_ppm = duty_ppm;
    }
    return mock_native.pwm_status;
}

mcu_hal_status_t mcu_hal_pwm_start(uint8_t instance, uint8_t channel)
{
    ++mock_native.pwm_start_calls;
    mock_native.pwm_instance = instance;
    mock_native.pwm_channel = channel;
    return mock_native.pwm_status;
}

mcu_hal_status_t mcu_hal_pwm_stop(uint8_t instance, uint8_t channel)
{
    ++mock_native.pwm_stop_calls;
    mock_native.pwm_instance = instance;
    mock_native.pwm_channel = channel;
    return mock_native.pwm_status;
}

void mcu_hal_pwm_close(uint8_t instance, uint8_t channel)
{
    ++mock_native.pwm_close_calls;
    mock_native.pwm_instance = instance;
    mock_native.pwm_channel = channel;
}

mcu_hal_status_t mcu_hal_wdt_get_capability(mcu_hal_wdt_capability_t *capability)
{
    if (capability == NULL) {
        return MCU_HAL_EINVAL;
    }
    *capability = mock_native.wdt_capability;
    return mock_native.wdt_status;
}

mcu_hal_status_t mcu_hal_wdt_kick(void)
{
    ++mock_native.wdt_kick_calls;
    return mock_native.wdt_status;
}
