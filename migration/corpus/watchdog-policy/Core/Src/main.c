#include "stm32f4xx_hal.h"
void app(void) {
    (void)HAL_IWDG_Init(&hiwdg);
    (void)HAL_IWDG_Refresh(&hiwdg);
}
