# Representative STM32 Migration Accelerator trials

These four original fixtures exercise the Migration Accelerator against the
STM32 source profiles already supported by the repository: F4, G4, H7, and L4.
They cover adaptation requirements and unsupported peripheral scope as well as
calls within the implemented source profile.

| Exact STM32 part | Official board | Workload profile | Expected result |
|---|---|---|---|
| STM32F446RET6 | NUCLEO-F446RE | Blocking control/sensor + watchdog policy | `NEEDS_ADAPTATION` |
| STM32L476RGT6 | NUCLEO-L476RG | Interrupt-driven sensor + watchdog policy | `NEEDS_ADAPTATION` |
| STM32G474RET6 | NUCLEO-G474RE | ADC DMA + complementary PWM motor control | `NEEDS_ADAPTATION` |
| STM32H753ZIT6 | NUCLEO-H753ZI | Ethernet/SAI/QSPI connected gateway | `BLOCKED` |

`BLOCKED` means core-HAL source compatibility does not cover the full observed
peripheral scope. `NEEDS_ADAPTATION` identifies remaining work such as DMA,
advanced PWM, performance measurements, and physical HIL.

## Run all trials

```bash
python3 examples/migration/stm32-representative/run_trials.py --check
```

To regenerate checked-in sanitized outputs:

```bash
python3 examples/migration/stm32-representative/run_trials.py --write
```

The runner uses a fixed `SOURCE_DATE_EPOCH`, verifies the expected highest
classification, checks sanitized reports for private path and overlay fields,
and leaves board HIL as `NOT_RUN`. The scanner deliberately treats
STM32 watchdog configuration and platform glue as adaptation rather than `AUTO`.

## Real firmware build gate

F446, L476 and G474 now also have actual STM32 firmware sources under each
`firmware/` directory. See [FIRMWARE_BUILD.md](FIRMWARE_BUILD.md). H753 remains a
scanner-only blocked example and is not included in the firmware build matrix.
