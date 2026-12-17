#include "jh_platform.h"
#include "mcu_hal/capability.h"

int main(void)
{
    if (jh_hal_platform_initialize() != MCU_HAL_OK) {
        return 1;
    }
    return mcu_hal_capabilities()->spi_count == 1u ? 0 : 2;
}
