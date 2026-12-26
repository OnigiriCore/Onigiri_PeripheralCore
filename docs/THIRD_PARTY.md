# Third-party provenance and licenses

Original OpenPeripheralCore code and documentation are licensed under
[Apache License 2.0](../LICENSE), Copyright 2026 nekonoe41.
The third-party material listed below retains its own copyright and notices.
The root [NOTICE](../NOTICE) summarizes these attributions.

## Arm CMSIS-Driver declarations

The compact declarations in `compat/cmsis-driver/include/Driver_*.h` derive from
[Arm CMSIS_6](https://github.com/ARM-software/CMSIS_6/tree/a35b6f64798d97779c69eac3f6d2a37c17455a12/CMSIS/Driver/Include),
pinned upstream commit `a35b6f64798d97779c69eac3f6d2a37c17455a12`.
The four upstream headers declare Apache-2.0.

| Header | Preserved upstream copyright |
| --- | --- |
| `Driver_Common.h` | Copyright (c) 2013-2017 ARM Limited. All rights reserved. |
| `Driver_GPIO.h` | Copyright (c) 2023-2025 ARM Limited. All rights reserved. |
| `Driver_I2C.h` | Copyright (c) 2013-2020 ARM Limited. All rights reserved. |
| `Driver_SPI.h` | Copyright (c) 2013-2020 ARM Limited. All rights reserved. |

These are modified compact declarations for the documented source profile.
Their relevant copyright and modification notices remain in each header.
The adapter implementation calls the project's native HAL. See the
[component notice](../compat/cmsis-driver/NOTICE.md) and
[implemented profile](migration/CMSIS_DRIVER_PROFILE.md).

## STM32 compatibility adapters

The STM32 source-migration adapters are independently implemented and include no
ST device register definitions. They do not implement an ST binary ABI.
See the [component notice](../compat/stm32-hal/NOTICE.md). Applications remain
responsible for the licenses of their original source and any SDKs they use.

## External build dependencies

### Compilers and device packs

Vendor compilers, complete device packs, optional SDKs, and tools are installed
separately. They retain their respective terms. Their downloaded archives,
toolchain trees, and generated binaries are not bundled in this source snapshot.
A build script referring to a public download does not grant a redistribution
license for that download.

Preserve relevant attribution when modifying derived files and identify the
changes. New third-party code requires a recorded origin and compatible license
before it enters a published snapshot. Vendor names and trademarks belong to
their owners; no endorsement is claimed.

## Pinbus examples

The [Pinbus sources and tests](../examples/pinbus/README.md) are original project examples under the existing Apache-2.0 license. NumPy, libngspice, Verilator, Yosys and the optional vendor tools are external dependencies. The examples include no vendor header or tool distribution.

Background reading includes [fixed prediction in RFC 9639](https://www.rfc-editor.org/rfc/rfc9639.html), [TI phase compensation](https://www.ti.com/tool/TIPD167) and [multi-UART reception](https://github.com/xmos/lib_uart). These references do not establish hardware performance for the examples.
