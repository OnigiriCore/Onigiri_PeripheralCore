#ifndef MCU_HAL_WDT_H
#define MCU_HAL_WDT_H
#include <stdbool.h>
#include <stdint.h>
#include "status.h"

typedef struct {
    bool enabled_at_boot;
    uint32_t nominal_timeout_us;
    bool windowed;
} mcu_hal_wdt_capability_t;

mcu_hal_status_t mcu_hal_wdt_get_capability(mcu_hal_wdt_capability_t *cap);
mcu_hal_status_t mcu_hal_wdt_kick(void);
#endif
