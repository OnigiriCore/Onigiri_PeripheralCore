# STM32L476RGT6 real firmware build

This is a real bare-metal STM32 HAL firmware image for NUCLEO-L476RG. It uses
interrupt-driven SPI, I2C and ADC plus GPIO and IWDG. Completion and error
callbacks are linked into the image, so the trial represents an actual STM32 IT
firmware rather than source-pattern-only input.

It has not been flashed or electrically tested. The build proves compile/link
against pinned official STM32CubeL4 sources only.
