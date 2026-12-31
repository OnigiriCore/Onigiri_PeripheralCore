<img align="right" src="docs/icon.svg" width="104" alt="Onigiri_PeripheralCore">

# Onigiri PeripheralCore

[![Public regression](https://github.com/OnigiriCore/Onigiri_PeripheralCore/actions/workflows/regression.yml/badge.svg?branch=main)](https://github.com/OnigiriCore/Onigiri_PeripheralCore/actions/workflows/regression.yml)

**One C11 API across PIC18, dsPIC33 and PIC32CM.**

[Quick start](#try-it-locally) · [Performance counters](#dspic33ak-performance-counters) · [Validation](#validation-status)

| Task | Start here |
|---|---|
| Check driver behavior on your laptop | [Host tests](#try-it-locally) |
| Plan an STM32 port | [Migration guide](docs/migration/ARM_MIGRATION.md) |
| Count cycles and stalls on dsPIC33AK | [PMU probe](tests/pmu/probe.c) · [AK Profiler](https://github.com/OnigiriCore/AKProfiler) |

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

## dsPIC33AK performance counters

Include `mcu_hal/ak_pmu.h` and the exact target's `ak_pmu_device.h`.
See [a one-window example](tests/pmu/probe.c). The default eight events
use selector words 0x060d0201 and 0x0c040a07. Each reading is a 64-bit
unsigned delta between stopped snapshots, including instrumentation
and any interrupts. Measure an otherwise identical empty window and retain
the raw counts. Prevent the compiler from deleting the measured work.
Stalls may overlap. Do not sum them as a partition of elapsed cycles.

Reserve the PMU exclusively, including against debugger and interrupt users.
Begin replaces both selectors. End leaves counting off and selectors set.
Use the same zero-initialized session and valid output storage. Discard
samples on errors. Ending a live session with a null output stops counting
and returns EINVAL. The register addresses must all be distinct. Keep
each window below counter saturation. Mock modulo arithmetic does not
establish wrap behavior on silicon. Check event support against the exact device data sheet
(dsPIC33AK512MPS512 family, DS70005591, Performance Monitor Unit).
This adds PMU-only bindings, with no board startup or pin configuration.

Host register test (GCC or Clang, from the repository root):

```sh
mkdir -p build
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/pmu/test_ak_pmu.c -o build/pmu
./build/pmu
```

Separate compile probes require XC-DSC and the matching MP DFP.
Set DFP to the pack's compiler support directory (xc16 for MP 1.6.273).
The exact MP headers declare HPSEL0 and HPSEL1.

```sh
mkdir -p build
for part in 506 512; do
  xc-dsc-gcc -mcpu=33AK512MPS$part -mdfp="$DFP" -std=gnu11 -Wall -Werror \
    -Iinclude -Itargets/dspic33ak512mps$part -c tests/pmu/probe.c -o build/pmu$part.o || exit 1
done
```

XC-DSC 4.00 with MP DFP 1.6.273 compiled and linked the probe for both MPS506 and MPS512.

Host tests do not verify register definitions, device timing or hardware counts.
