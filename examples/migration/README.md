# Migration examples

This directory contains two kinds of examples:

- `cmsis_driver_example.c` and `stm32_blocking_example.c` show the supported
  compatibility API surfaces in compact C form.
- `stm32-representative/` contains four representative STM32 project fixtures,
  checked-in Migration Accelerator assessments, customer-safe HTML reports,
  FAE reports, PoC plans, and nativeization plans.

The representative matrix intentionally includes easy and difficult cases:

| Exact STM32 part | Profile | Trial result |
|---|---|---|
| STM32F446RET6 | blocking control/sensor | `AUTO` |
| STM32L476RGT6 | interrupt-driven sensor | `AUTO_WITH_SERVICE` |
| STM32G474RET6 | DMA + complementary-PWM motor control | `NEEDS_ADAPTATION` |
| STM32H753ZIT6 | Ethernet/SAI/QSPI connected gateway | `BLOCKED` |

Run the reproducibility check from the repository root:

```bash
python3 examples/migration/stm32-representative/run_trials.py --check
```

These are original scanner fixtures, not copied ST examples and not
board-runnable firmware. Physical performance and board HIL remain open.
