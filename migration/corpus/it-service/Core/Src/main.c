#include "stm32g4xx_hal.h"
void app(void) {
    (void)HAL_SPI_TransmitReceive_IT(&hspi1, tx, rx, 16);
    (void)HAL_I2C_Mem_Read_IT(&hi2c1, 0xA0, 0x20, I2C_MEMADD_SIZE_8BIT, data, 8);
    (void)HAL_ADC_Start_IT(&hadc1);
}
