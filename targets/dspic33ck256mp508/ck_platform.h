#ifndef CK_PLATFORM_H
#define CK_PLATFORM_H

#include <stdbool.h>
#include "mcu_hal/status.h"

/* Applies the fixed SPI1 PPS and safe RD2 software-CS profile once. */
mcu_hal_status_t ck_hal_platform_initialize(void);
bool ck_hal_platform_is_ready(void);

#endif
