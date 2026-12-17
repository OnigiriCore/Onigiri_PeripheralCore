#ifndef TESTS_COMPAT_MOCK_NATIVE_H
#define TESTS_COMPAT_MOCK_NATIVE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "mcu_hal/adc.h"
#include "mcu_hal/gpio.h"
#include "mcu_hal/i2c.h"
#include "mcu_hal/pwm.h"
#include "mcu_hal/spi.h"
#include "mcu_hal/status.h"
#include "mcu_hal/wdt.h"

typedef struct {
    unsigned gpio_configure_calls;
    unsigned gpio_write_calls;
    unsigned gpio_read_calls;
    mcu_hal_gpio_t gpio_token;
    mcu_hal_gpio_config_t gpio_config;
    bool gpio_level;

    unsigned spi_open_calls;
    unsigned spi_transfer_calls;
    unsigned spi_close_calls;
    uint8_t spi_bus;
    mcu_hal_spi_config_t spi_config;
    uint8_t spi_tx[128];
    size_t spi_length;
    uint8_t spi_reply;
    mcu_hal_status_t spi_open_status;
    mcu_hal_status_t spi_transfer_status;

    unsigned i2c_open_calls;
    unsigned i2c_transfer_calls;
    unsigned i2c_close_calls;
    uint8_t i2c_bus;
    mcu_hal_i2c_config_t i2c_config;
    uint16_t i2c_address;
    uint8_t i2c_write[128];
    size_t i2c_write_length;
    size_t i2c_read_length;
    uint8_t i2c_reply;
    mcu_hal_status_t i2c_open_status;
    mcu_hal_status_t i2c_transfer_status;

    unsigned adc_open_calls;
    unsigned adc_read_calls;
    unsigned adc_close_calls;
    uint8_t adc_instance;
    uint8_t adc_channel;
    mcu_hal_adc_config_t adc_config;
    uint16_t adc_result;
    mcu_hal_status_t adc_open_status;
    mcu_hal_status_t adc_read_status;

    unsigned pwm_open_calls;
    unsigned pwm_set_duty_calls;
    unsigned pwm_start_calls;
    unsigned pwm_stop_calls;
    unsigned pwm_close_calls;
    uint8_t pwm_instance;
    uint8_t pwm_channel;
    mcu_hal_pwm_config_t pwm_config;
    uint32_t pwm_duty_ppm;
    mcu_hal_status_t pwm_status;

    mcu_hal_wdt_capability_t wdt_capability;
    unsigned wdt_kick_calls;
    mcu_hal_status_t wdt_status;
} mock_native_state_t;

extern mock_native_state_t mock_native;

void mock_native_reset(void);

#endif
