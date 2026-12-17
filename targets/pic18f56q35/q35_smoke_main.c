#include "q35_platform.h"
#include "mcu_hal/status.h"

int main(void)
{
    return q35_hal_platform_initialize() == MCU_HAL_OK ? 0 : 1;
}
