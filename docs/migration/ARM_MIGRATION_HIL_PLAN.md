# ARM migration board-HIL plan — open gate

Status: `NOT_RUN`

## Static baseline retained before HIL

The ARM migration source layers are now part of this repository:

- native `mcu_hal_*` remains the only hardware/semantic implementation authority
- CMSIS-Driver source profile forwards to the native HAL
- STM32 blocking-HAL source profile forwards to the native HAL
- host compatibility tests, exact-target register mocks, and vendor compiler
  gates are separate pre-HIL evidence

This file deliberately remains `NOT_RUN`. Publishing the compatibility source,
passing host tests, or compiling with an exact vendor compiler does not prove
physical GPIO, SPI, I2C, ADC, PWM, or watchdog behavior on an evaluation board.

The source-migration and exact-device compiler gates do not close physical ARM
compatibility. This plan is intentionally retained for later execution on the
selected evaluation hardware.

## Checks for a single source revision

The software migration closeout is valid only when these local checks are successful
on one identical repository commit:

- `host/smoke`
- `arm/migration`
- `pwm/evalboards`
- `xc8/q35`
- `xcdsc/ck`
- `xcdsc/ak`
- `xc32/jh`
- `xc32/mc`
- `xc32/gc`

These contexts prove source contracts, register mocks, exact vendor compilation,
linking, and generated ELF/HEX evidence. They do not change the HIL status above.

## Board authority

| Exact target | Evaluation hardware | Qualification | HIL authority |
|---|---|---|---|
| PIC18F56Q35 | EV55P36A | exact device | eligible, not run |
| dsPIC33CK256MP508 | DM330030 | exact device | eligible, not run |
| dsPIC33AK128MC105 | EV74H48A + EV02G02A | MC106 family surrogate | exploratory only |
| PIC32CM2532JH01048 | EV29G58A | JH family/package surrogate | exploratory only |
| PIC32CM1216MC00048 | EV15N46A | exact device | eligible, not run |
| PIC32CM5112GC00064 | EV17V75A | GC 100-pin surrogate | exploratory only |

## Required migrated applications

Each board run should build the same small applications through all applicable
front ends:

1. native `mcu_hal_*`
2. CMSIS `Driver_GPIO0`, `Driver_SPI0`, and `Driver_I2C0`
3. STM32 blocking GPIO, SPI, I2C, ADC, TIM PWM, and IWDG profile

The test must compare native and migrated paths rather than merely checking that
both produce activity.

## Measurement matrix

- GPIO: direction, initial latch, readback, push-pull/open-drain, pull-up, safe
  deinit, and reserved-pin rejection.
- SPI: all supported modes/bit orders, application-owned CS timing, external-CS
  non-interference, timeout cleanup, and re-open.
- I2C: 100/400 kHz, shifted STM32 address conversion, CMSIS pending
  transmit/receive repeated START, NACK, arbitration/collision, STOP cleanup,
  and pull-up/rise time.
- ADC: reference voltage, logical channel mapping, raw/full-scale conversion,
  acquisition time, and error bounds.
- PWM: frequency, duty, edge/center alignment, polarity, update glitch, stop
  state, and timeout fault-close when a native PWM backend is available.
- WDT: startup enable state, refresh, actual timeout, reset cause, and unsupported
  prescaler/reload requests.
- CMSIS events: verify the documented synchronous callback-before-return profile;
  do not claim asynchronous CMSIS-Driver Validation equivalence.

## Required evidence

- exact repository commit, compiler, DFP, board serial/revision, mounted device,
  supply voltage, probe map, and firmware hash
- Saleae/oscilloscope captures with decoded protocol and expected values
- programmer/reset log and reset-cause record
- machine-readable per-test result with measured versus requested values
- explicit `EXACT`, `SURROGATE_EXPLORATORY`, or `BLOCKED` authority label

No static or surrogate result may update this file to HIL accepted.
