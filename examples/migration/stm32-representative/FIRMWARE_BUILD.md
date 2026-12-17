# Real STM32 firmware builds

The representative migration trials now include **real Arm GNU firmware
builds** for three STM32 devices:

| Key | Device | Board | Build pattern |
|---|---|---|---|
| `f446` | STM32F446RET6 | NUCLEO-F446RE | Blocking GPIO/SPI/I2C/ADC/PWM/IWDG |
| `l476` | STM32L476RGT6 | NUCLEO-L476RG | SPI/I2C/ADC interrupt callbacks plus IWDG |
| `g474` | STM32G474RET6 | NUCLEO-G474RE | ADC circular DMA, TIM1 complementary PWM, SPI |

STM32H753ZIT6 is intentionally not part of this firmware-build scope.

## What is real about the build

Each image uses:

- the exact STM32 device macro;
- official CMSIS device headers, startup assembly and system source;
- official STM32 HAL driver sources;
- an official exact-device STM32CubeIDE linker script;
- `arm-none-eabi-gcc`, `objcopy` and `size`;
- a complete vector table and reset path;
- application `main()`, MSP initialization and IRQ handlers;
- ELF, HEX, BIN, MAP, size report and SHA-256 evidence.

The official STM32Cube repositories are pinned by immutable commit SHA in
`build_firmware.py` and `firmware-builds.json`.

## Build locally

Install the Arm GNU bare-metal toolchain so that these programs are in `PATH`:

```text
arm-none-eabi-gcc
arm-none-eabi-objcopy
arm-none-eabi-size
```

Then run:

```bash
python3 examples/migration/stm32-representative/build_firmware.py f446
python3 examples/migration/stm32-representative/build_firmware.py l476
python3 examples/migration/stm32-representative/build_firmware.py g474
```

Or build all three:

```bash
python3 examples/migration/stm32-representative/build_firmware.py all
```

The first build downloads only the pinned STM32Cube board/CMSIS/HAL paths into
`examples/migration/stm32-representative/build/vendor/`. Generated output is
placed under `build/firmware/<key>/` and is not committed.

## Evidence boundary

A successful build proves that the representative STM32 source compiles and
links into a loadable image for the exact STM32 device. It does **not** prove:

- board flashing or reset entry;
- pin continuity or attached device presence;
- interrupt latency or DMA throughput;
- PWM waveform/dead-time correctness;
- current-loop or motor-control stability;
- performance equivalence with a Microchip target.

Those remain FAE and board-HIL work.
