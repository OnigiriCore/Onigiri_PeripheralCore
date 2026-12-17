# STM32L476RGT6 — interrupt-sensor trial fixture

- STM32 family: `STM32L4`
- Official evaluation board: `NUCLEO-L476RG`
- Expected highest migration classification: `AUTO_WITH_SERVICE`
- Purpose: Ultra-low-power Cortex-M4 application shape using IT-based SPI, I2C and ADC completion paths.

This is an original, minimal **source-profile fixture** for the offline
Migration Accelerator. It is not copied from ST example code, is not a full
CubeMX-generated project, and is not board-runnable firmware. The `.ioc`
fragment and `Core/Src/main.c` preserve realistic STM32 HAL call shapes so
that scanner classification, target recommendation, PoC planning, and
customer-report privacy can be regression-tested.

Regenerate the checked-in trial output from the repository root:

```bash
SOURCE_DATE_EPOCH=1787356800 python3 tools/migration_accelerator.py assess \
  examples/migration/stm32-representative/stm32l476rgt6-interrupt-sensor/project \
  --requirements examples/migration/stm32-representative/stm32l476rgt6-interrupt-sensor/requirements.json \
  --output examples/migration/stm32-representative/stm32l476rgt6-interrupt-sensor/trial/assessment.fae.json
```
