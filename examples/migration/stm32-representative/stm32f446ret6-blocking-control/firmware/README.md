# STM32F446RET6 real firmware build

This is a real bare-metal STM32 HAL firmware image for NUCLEO-F446RE. It uses
blocking GPIO, SPI, I2C, ADC, PWM and IWDG calls matching the migration fixture.
The build consumes the official STM32CubeF4 sources at the commit pinned by
`build_firmware.py` and emits ELF, HEX, BIN, MAP and build evidence.

It has not been flashed or electrically tested. I2C/SPI devices are intentionally
not assumed to be present on the board.
