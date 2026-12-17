#include "stm32h7xx_hal.h"
void app(void) {
    (void)HAL_LTDC_Init(&hltdc);
    (void)HAL_DCMI_Start_DMA(&hdcmi, DCMI_MODE_CONTINUOUS, frame, 1024);
}
