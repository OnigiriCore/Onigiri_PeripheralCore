# STM32 blocking HAL compatibility profile

This layer targets practical source migration, not ST binary ABI compatibility.
It implements the familiar blocking function names and a compact subset of
handle/configuration fields used by typical peripheral drivers.

## Implemented families and functions

Umbrella headers are provided for F4, G4, H7, and L4 include names. They all map
to the same portable profile.

- GPIO: init/deinit/read/write/toggle.
- SPI: init/deinit/transmit/receive/transmit-receive/state/error.
- I2C: init/deinit/master transmit/receive/memory read/write/state/error.
- ADC: init/configure/start/poll/get/stop/deinit.
- TIM PWM: init/configure/start/stop/deinit and
  `__HAL_TIM_SET_COMPARE`.
- IWDG: init and refresh when the native watchdog was already enabled by
  authoritative startup configuration.
- Core time: `HAL_Init`, `HAL_GetTick`, and `HAL_Delay`.

## Migration rules

- Pass an even, shifted STM32 I2C address (`0x10..0xEE`, corresponding to native `0x08..0x77`); reserved addresses and general call are not supported.
- Bind the actual peripheral clock before `HAL_SPI_Init`; bind the native I2C bus/frequency before `HAL_I2C_Init`. An SPI prescaler that produces zero Hz is rejected and a native SPI timeout/I/O fault requires explicit reinitialization before retry.
- Bind board GPIO tokens before `HAL_GPIO_Init`. Board-owned alternate-function pins accept the existing pin setup with `GPIO_NOPULL`; the shim will not silently apply or ignore a pull override.
- Control software NSS with `HAL_GPIO_WritePin`; the SPI backend uses external
  CS ownership.
- Bind the ADC reference voltage/full-scale and TIM source clock once during
  board startup.

## Deliberately unsupported

Hardware-IRQ equivalence and unregistered DMA execution, SPI slave/16-bit/TI/CRC, I2C 10-bit/device-ready probe,
ADC scan/multirank, complementary/dead-time/break PWM, and programming IWDG
prescaler/reload through the current native WDT v1 contract.

Unsupported requests return `HAL_ERROR`; the precise native cause remains
available through `mcu_hal_stm32_last_status()`.

## F4 versus Timing-based I2C initialization

F4-style code can set `Init.ClockSpeed`. G4/H7/L4-style code can leave
`ClockSpeed` zero, set `Init.Timing`, and supply the authoritative native bus,
frequency, and timeout through `mcu_hal_stm32_i2c_bind()`. The compatibility
layer does not reverse-engineer an STM32 TIMINGR value because that encoding is
STM32-clock-tree-specific.

## Audited execution profile
Selected `_IT` APIs enqueue a borrowed buffer/handle. Only explicit foreground
`mcu_hal_stm32_service()` performs the native operation and completion callback.
`HAL_*_IRQHandler` stubs fail closed with `ENOTSUP`; they never run blocking work
or service unrelated queues from an ISR. Integrators must change their service
loop, not merely rename interrupt handlers. Calls are externally serialized;
the recursion guard is not a cross-thread/interrupt lock. Buffers and handles
must outlive the request. Busy SPI/I2C handles reject blocking calls, reinit and
deinit; ADC configuration/polling rejects a pending request. ADC stop/deinit
cancels its queued request, without a later completion callback.

`HAL_GetTick()` reports milliseconds, preserving sub-millisecond fractions and
unsigned native-tick wrap. Call it at least once per full native counter wrap;
multiple completely unobserved wraps cannot be inferred from a 32-bit clock.
Reset/rebind the time source only during quiescent startup. `HAL_Delay(0)` is a
no-op. Blocking timeout zero (ST no-poll semantics) and `HAL_MAX_DELAY` (infinite
wait) are unsupported; neither is silently approximated by a positive deadline.

SPI enum values and divisors are validated before changing hardware. ADC result
width must match the native binding; scan/continuous/external-trigger modes are
unsupported. `SamplingTime=0` explicitly adopts target-owned acquisition timing;
nonzero ST-cycle settings are rejected. Watchdog init with all timing fields zero
explicitly adopts the already-enabled native boot policy; nonzero prescaler,
reload or window requests are unsupported. This is not STM32 timing equivalence.

The GPIO compatibility binding retains the requested output latch, so a
WritePin-before-Init sequence preserves the initial level and TogglePin does not
mistake externally forced input sense for the output latch. Do not bypass the
binding with direct native writes to the same pin while using this shadow.

Before output configuration, GPIO writes stage only the compatibility-owned
output latch. Native `configure()` applies that level before enabling output;
no native write is attempted against an input or unconfigured pin. After output
configuration, native write failures preserve the previous latch.
