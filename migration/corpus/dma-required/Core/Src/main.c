#include "stm32h7xx_hal.h"
void app(void) {
    (void)HAL_SPI_TransmitReceive_DMA(&hspi1, tx, rx, 128);
    (void)HAL_I2C_Mem_Read_DMA(&hi2c1, 0xA0, 0x20, I2C_MEMADD_SIZE_8BIT, data, 32);
    (void)HAL_ADC_Start_DMA(&hadc1, samples, 64);
}
