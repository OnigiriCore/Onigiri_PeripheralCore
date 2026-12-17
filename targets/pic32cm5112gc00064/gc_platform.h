#ifndef PIC32CM_GC_PLATFORM_H
#define PIC32CM_GC_PLATFORM_H

#include <stdbool.h>
#include "mcu_hal/status.h"

/*
 * The first call may return MCU_HAL_EBUSY while the DFLL48M starts.
 * The application must retry under its own startup deadline.
 */
mcu_hal_status_t gc_hal_platform_initialize(void);
bool gc_hal_platform_is_ready(void);
void gc_hal_spi_cs_set(bool high);

#endif
