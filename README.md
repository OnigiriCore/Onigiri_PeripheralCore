<img align="right" src="docs/icon.svg" width="104" alt="Onigiri_PeripheralCore">

# Onigiri PeripheralCore

**Portable C11 peripherals for PIC18, dsPIC33 and PIC32CM**

[日本語](README.ja.md) · [Device support](SUPPORT_MATRIX.md) · [HAL contract](docs/contracts/HAL_CONTRACT.md) · [Migration guide](docs/migration/ARM_MIGRATION.md)

Use one API across six MCU targets. Keep the register bindings, clock setup and pin routing in each device directory. Try the behavior of the drivers and check the effort of porting an STM32 application on a development machine before connecting a board.

[Try Pinbus](examples/pinbus/README.md) for lossless motion blocks, eight-channel ADC alignment and parallel UART reception using synthetic inputs.

## Try it locally

From the repository root, use Python 3.10+ and a C11 compiler on your PATH. The host checks run offline with the Python standard library. On Windows, use `python` if needed.

```sh
python3 tools/mcu.py smoke
python3 tools/migration_accelerator.py self-test
python3 examples/migration/stm32-representative/run_trials.py --check
```

The first command compiles C tests, checks device bindings and runs register mocks. The last replays four example assessments, including a case that must remain blocked. A nonzero exit indicates a failed check.

## Choose a starting point

| Goal | Start here | What to check |
| --- | --- | --- |
| Write portable firmware | [C headers](include/mcu_hal/) and [core](src/core/) | Deadline, chip select and error recovery |
| Select a board | [Device backends](targets/) and [board profiles](boards/profiles/) | Part number, power and pin routing |
| Port existing code | [STM32 HAL](docs/migration/STM32_HAL_PROFILE.md) or [CMSIS-Driver](docs/migration/CMSIS_DRIVER_PROFILE.md) | Supported subset, DMA and interrupt semantics |
| Estimate porting work | [Offline assessment](docs/MIGRATION_ACCELERATOR.md) | Static fit and work that still needs an engineer |
| Inspect a port | [Three application examples](examples/migration/actual/) | Clock, pin, watchdog and timer adaptations |

## A concrete rule

Pass the unshifted 7-bit address to the native I²C API. The STM32 adapter handles the shifted form at its boundary. A combined write/read keeps the repeated START. Check the [contract](docs/contracts/HAL_CONTRACT.md) for timeout and error semantics.

## Validation status

Development preview. Physical board validation is **HIL_NOT_RUN**. Each target exposes a different subset. See [support](SUPPORT_MATRIX.md), [local verification](docs/DEVELOPMENT.md) and the [board test plan](docs/migration/ARM_MIGRATION_HIL_PLAN.md) before using a target.

[Documentation](docs/README.md) · [Contributing](CONTRIBUTING.md) · [Apache-2.0](LICENSE) · [Notices](NOTICE) · [Third-party sources](docs/THIRD_PARTY.md)
