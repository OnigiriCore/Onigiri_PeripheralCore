# CMSIS-Driver compatibility notice

The compact `Driver_Common.h`, `Driver_GPIO.h`, `Driver_I2C.h`, and
`Driver_SPI.h` declarations are derived from Arm CMSIS-Driver under Apache-2.0.

Upstream: [ARM-software/CMSIS_6, CMSIS/Driver/Include](https://github.com/ARM-software/CMSIS_6/tree/a35b6f64798d97779c69eac3f6d2a37c17455a12/CMSIS/Driver/Include)
Pinned reference commit: `a35b6f64798d97779c69eac3f6d2a37c17455a12`.

Preserved attributions:

- `Driver_Common.h`: Copyright (c) 2013-2017 ARM Limited. All rights reserved.
- `Driver_GPIO.h`: Copyright (c) 2023-2025 ARM Limited. All rights reserved.
- `Driver_I2C.h`, `Driver_SPI.h`: Copyright (c) 2013-2020 ARM Limited. All rights reserved.

Modified for OpenPeripheralCore: compact declarations for the supported
source-compatibility profile; these are not unmodified upstream headers.
Only the documented profile's declarations are retained. Relevant copyright,
SPDX, and modification notices remain in the headers.

The adapter implementation is independently implemented on top of the
OpenPeripheralCore native `mcu_hal_*` contract. Applications using other CMSIS
middleware remain responsible for the licenses of that middleware.

The full Apache-2.0 license is at [LICENSE](../../LICENSE).
See [third-party provenance](../../docs/THIRD_PARTY.md) for the complete source
snapshot attribution summary.
