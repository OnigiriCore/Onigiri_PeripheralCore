#include "Driver_SPI.h"
#include "Driver_I2C.h"
void app(void) {
    (void)Driver_SPI0.Initialize(0);
    (void)Driver_SPI0.Transfer(tx, rx, 8);
    (void)Driver_I2C0.MasterTransmit(0x50, &reg, 1, true);
    (void)Driver_I2C0.MasterReceive(0x50, data, 4, false);
}
