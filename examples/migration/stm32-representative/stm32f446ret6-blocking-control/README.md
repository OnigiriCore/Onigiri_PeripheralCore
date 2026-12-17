# STM32F446RET6 — blocking-control trial fixture

- STM32 family: `STM32F4`
- Official evaluation board: `NUCLEO-F446RE`
- Expected highest migration classification: `AUTO`
- Purpose: Mainstream/high-performance Cortex-M4 baseline using only blocking GPIO, SPI, I2C, ADC, PWM and watchdog calls.

This is an original, minimal **source-profile fixture** for the offline
Migration Accelerator. It is not copied from ST example code, is not a full
CubeMX-generated project, and is not board-runnable firmware. The `.ioc`
fragment and `Core/Src/main.c` preserve realistic STM32 HAL call shapes so
that scanner classification, target recommendation, PoC planning, and
customer-report privacy can be regression-tested.

Regenerate the checked-in trial output from the repository root:

```bash
SOURCE_DATE_EPOCH=1787356800 python3 tools/migration_accelerator.py assess \
  examples/migration/stm32-representative/stm32f446ret6-blocking-control/project \
  --requirements examples/migration/stm32-representative/stm32f446ret6-blocking-control/requirements.json \
  --output examples/migration/stm32-representative/stm32f446ret6-blocking-control/trial/assessment.fae.json
```
