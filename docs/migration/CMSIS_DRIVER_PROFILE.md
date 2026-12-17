# CMSIS-Driver compatibility profile

The repository exposes source-compatible CMSIS-Driver API v2.3 SPI, v2.4 I2C,
and v1.0 GPIO surfaces. The compact headers retain the official type and member
names needed by the implemented profile and are licensed under Apache-2.0.

## Implemented

- `Driver_SPI0`: master, 8-bit, modes 0-3, transfer/send/receive, MSB-first,
  target-dependent LSB-first, software SS callback, SS-unused, bus speed, and
  default transmit value. If native reopen fails after closing the old setup,
  the driver is left unconfigured; an explicit successful configuration is
  required before a transfer. A native timeout/I/O fault also closes it.
- `Driver_I2C0`: 7-bit master, 100/400 kHz, transmit, receive, and staged
  write/read repeated-START sequences. Staging requires an initialized, powered,
  open driver.
- `Driver_GPIO0`: setup, direction, push-pull/open-drain, none/pull-up, and
  read/write.

## Deliberately unsupported

SPI slave, hardware SS, TI/SSI, Microwire, non-8-bit frames, asynchronous timing,
I2C slave/10-bit/general-call/bus-clear, pending receive chains, GPIO interrupts,
and pull-down.

`ARM_DRIVER_ERROR_UNSUPPORTED` is returned where the CMSIS function has a return
value. For the CMSIS GPIO void/read operations, call
`mcu_hal_cmsis_last_status()` to inspect the native result.

The full Arm CMSIS-Driver Validation hardware suite is not claimed until a board
HIL setup supplies loopback/slave fixtures and event timing evidence.
