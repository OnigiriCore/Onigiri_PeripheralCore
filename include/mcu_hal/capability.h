#ifndef MCU_HAL_CAPABILITY_H
#define MCU_HAL_CAPABILITY_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t gpio_binding_count;
    uint8_t spi_count;
    uint8_t i2c_count;
    uint8_t adc_count;
    uint8_t pwm_count;
    bool spi_dma;
    bool i2c_repeated_start;
    bool monotonic_time;
    bool pwm_center_aligned;
    bool pwm_atomic_update;
    bool pwm_safe_stop;
    bool pwm_complementary;
    bool pwm_dead_time;
    bool pwm_fault_input;
    uint32_t time_resolution_us;
} mcu_hal_capability_t;

const mcu_hal_capability_t *mcu_hal_capabilities(void);

#endif
