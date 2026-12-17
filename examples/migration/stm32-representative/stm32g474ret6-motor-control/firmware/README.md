# STM32G474RET6 real firmware build

This is a real bare-metal STM32 HAL firmware image for NUCLEO-G474RE. It links
ADC1 circular DMA, TIM1 main/complementary PWM and SPI2 gate-driver traffic. The
image deliberately exercises the migration areas that require target-specific
DMA and complementary-PWM review.

It has not been flashed, measured, or qualified as a motor-control design. The
build proves source/compile/link validity only.
