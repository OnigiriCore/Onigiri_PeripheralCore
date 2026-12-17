#include "Driver_GPIO.h"
#include "Driver_I2C.h"
#include "Driver_SPI.h"

ARM_DRIVER_SPI *cmsis_spi_alias(void)
{
    return &ARM_Driver_SPI_(0);
}

ARM_DRIVER_I2C *cmsis_i2c_alias(void)
{
    return &ARM_Driver_I2C_(0);
}

ARM_DRIVER_GPIO *cmsis_gpio_alias(void)
{
    return &Driver_GPIO0;
}
