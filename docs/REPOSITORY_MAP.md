# Repository map

| Directory | Responsibility |
| --- | --- |
| [include/mcu_hal](../include/mcu_hal/) | Public C interfaces and capability flags |
| [src/core](../src/core/) | Portable algorithms |
| [targets](../targets/) | MCU registers, clocks, startup, pin bindings |
| [boards](../boards/) | Device identity and evaluation limits |
| [compat](../compat/) | Source adapters calling the native API |
| [migration](../migration/) | Offline rules, schemas and assessment inputs |
| [examples](../examples/migration/) | Application ports and reproducible trials |
| [tests](../tests/) | Host validation, register mocks and negative cases |
| [tools](../tools/) | Build and verification commands |

[Development guide](DEVELOPMENT.md) · [Home](../README.md)
