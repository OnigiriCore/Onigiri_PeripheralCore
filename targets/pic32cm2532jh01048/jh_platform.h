#ifndef PIC32CM_JH_PLATFORM_H
#define PIC32CM_JH_PLATFORM_H

#include <stdbool.h>
#include "mcu_hal/status.h"

mcu_hal_status_t jh_hal_platform_initialize(void);
bool jh_hal_platform_is_ready(void);
void jh_hal_spi_cs_set(bool high);

#endif
