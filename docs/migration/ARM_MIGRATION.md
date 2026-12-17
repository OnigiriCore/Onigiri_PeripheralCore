# Migrating ARM firmware to Peripheral Core MCU HAL

The native `mcu_hal_*` contract remains the implementation authority. ARM
migration is provided by two thin front ends:

1. `compat/cmsis-driver/` for CMSIS-Driver SPI, I2C, and GPIO names.
2. `compat/stm32-hal/` for the commonly used STM32 blocking HAL names.

Both front ends call the same native backend used by PIC18, dsPIC33CK,
dsPIC33AK, and PIC32CM. There is no second peripheral implementation to drift.

## Choose the smallest migration surface

- Existing CMSIS middleware: include `Driver_SPI.h`, `Driver_I2C.h`, or
  `Driver_GPIO.h`, then use `Driver_SPI0`, `Driver_I2C0`, and `Driver_GPIO0`.
- Existing STM32 blocking code: put `compat/stm32-hal/include` before the ST
  device include directory and retain calls such as `HAL_SPI_TransmitReceive`,
  `HAL_I2C_Mem_Read`, `HAL_GPIO_WritePin`, `HAL_ADC_GetValue`,
  `HAL_TIM_PWM_Start`, and `HAL_IWDG_Refresh`.
- New code: prefer the native `mcu_hal_*` interface because its status and
  capability semantics are more explicit.

## Required one-time board binding

ARM APIs assume that startup code already knows clocks, pins, and peripheral
instances. The compatibility layers therefore require one-time board bindings:

- CMSIS SPI/I2C bus and timeout; software SS uses a board callback.
- STM32 GPIO pin tokens, SPI/TIM source clocks, I2C native bus/frequency fallback, ADC reference/channel facts,
  and TIM/PWM instance mapping.
- A bound monotonic time source for all blocking timeout values.

These bindings replace CubeMX-generated global state without exposing vendor SFR
names to migrated application code.

## Semantic differences that are intentional

- STM32 I2C addresses remain left-shifted at the STM32 API boundary. They are
  converted to the native unshifted 7-bit contract internally.
- `SPI_NSS_SOFT` means the application controls chip select with GPIO, matching
  the normal STM32 blocking-code pattern. The native SPI transfer therefore uses
  external-CS ownership and never changes the line.
- CMSIS callbacks are synchronous and execute before the transfer function
  returns. IRQ/DMA timing equivalence is not claimed.
- CMSIS I2C `MasterTransmit(..., xfer_pending=true)` stages the bytes. The next
  non-pending receive on the same address executes one native write/read with a
  repeated START.
- Unsupported functionality fails closed. It is not emulated by silently
  changing bus semantics.

## Validation

```bash
python3 tools/mcu.py arm-compat
python3 tools/validate_arm_migration.py
python3 harness/mcu_hal/run.py --mode migration
```

Every exact-target vendor gate also compiles and links both compatibility
front ends. Hardware CMSIS-Driver Validation and evaluation-board waveform tests
remain part of the unclosed HIL gate.

## Embedded memory profile

The compatibility layers use fixed-capacity static tables rather than dynamic
allocation. Defaults are intentionally small enough for PIC18-class targets and
can be overridden at compile time:

- `MCU_HAL_CMSIS_GPIO_SLOTS` (default 16)
- `MCU_HAL_CMSIS_I2C_PENDING_MAX` (default 32 bytes)
- `MCU_HAL_STM32_GPIO_BINDING_SLOTS` (default 16)
- `MCU_HAL_STM32_CLOCK_BINDING_SLOTS` (default 8)
- `MCU_HAL_STM32_I2C_SLOTS`, `MCU_HAL_STM32_ADC_SLOTS`,
  `MCU_HAL_STM32_TIM_SLOTS` (default 4 each)
- `MCU_HAL_STM32_I2C_MEM_MAX` (default 32 data bytes)

Increasing a limit increases static RAM use and must be rechecked with every
exact-device linker gate.
