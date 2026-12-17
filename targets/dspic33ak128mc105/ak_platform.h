#ifndef DSPIC33AK_PLATFORM_H
#define DSPIC33AK_PLATFORM_H

#include <stdbool.h>
#include "mcu_hal/status.h"

mcu_hal_status_t ak_hal_platform_initialize(void);
bool ak_hal_platform_is_ready(void);
void ak_hal_spi_cs_set(bool high);

#endif
