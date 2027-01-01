#include <stddef.h>
#include "mcu_hal/adc.h"

mcu_hal_status_t mcu_hal_adc_raw_to_uv(uint16_t raw, uint16_t full_scale,
                                       uint32_t reference_uv, uint32_t *uv) {
    if (uv == NULL || full_scale == 0u || raw > full_scale || reference_uv == 0u) {
        return MCU_HAL_EINVAL;
    }
    /* Round to nearest; 64-bit intermediate prevents overflow. */
    *uv = (uint32_t)((((uint64_t)raw * reference_uv) + ((uint64_t)full_scale / 2u)) / full_scale);
    return MCU_HAL_OK;
}
