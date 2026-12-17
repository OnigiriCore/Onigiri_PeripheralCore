#ifndef F446_TO_MC_MIGRATION_PLATFORM_H
#define F446_TO_MC_MIGRATION_PLATFORM_H

#include "mcu_hal/status.h"

mcu_hal_status_t migration_platform_initialize(void);
mcu_hal_status_t migration_stm32_bindings(void);

#endif
