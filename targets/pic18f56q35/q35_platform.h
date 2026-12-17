#ifndef Q35_PLATFORM_H
#define Q35_PLATFORM_H

#include <stdbool.h>
#include "mcu_hal/status.h"

/*
 * Applies the fixed board pin/PPS profile and locks PPS once. With PPS1WAY=ON,
 * a conflicting pre-existing lock cannot be repaired without reset.
 */
mcu_hal_status_t q35_hal_platform_initialize(void);
bool q35_hal_platform_is_ready(void);

#endif
