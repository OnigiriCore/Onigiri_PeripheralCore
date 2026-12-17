#include "gc_platform.h"
#include "mcu_hal/capability.h"

int main(void)
{
    mcu_hal_status_t status = gc_hal_platform_initialize();
    if (status != MCU_HAL_OK && status != MCU_HAL_EBUSY) {
        return 1;
    }
    return mcu_hal_capabilities()->spi_count == 1u ? 0 : 2;
}
