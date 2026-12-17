#ifndef MCU_HAL_ADC_H
#define MCU_HAL_ADC_H
#include <stdint.h>
#include "status.h"
#include "time.h"

typedef enum { MCU_HAL_ADC_REF_VDD=0, MCU_HAL_ADC_REF_EXTERNAL=1, MCU_HAL_ADC_REF_INTERNAL=2 } mcu_hal_adc_reference_t;
typedef struct {
    mcu_hal_adc_reference_t reference;
    uint32_t reference_uv; /* Contract value used for engineering-unit conversion. Must match HW selection. */
    mcu_hal_tick_t timeout_ticks;
} mcu_hal_adc_config_t;

mcu_hal_status_t mcu_hal_adc_open(uint8_t instance, const mcu_hal_adc_config_t *cfg);
mcu_hal_status_t mcu_hal_adc_read_raw(uint8_t instance, uint8_t channel, uint16_t *raw);
mcu_hal_status_t mcu_hal_adc_raw_to_uv(uint16_t raw, uint16_t full_scale, uint32_t reference_uv, uint32_t *uv);
void mcu_hal_adc_close(uint8_t instance);
#endif
