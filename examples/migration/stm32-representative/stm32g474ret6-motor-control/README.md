# STM32G474RET6 — motor-control trial fixture

- STM32 family: `STM32G4`
- Official evaluation board: `NUCLEO-G474RE`
- Expected highest migration classification: `NEEDS_ADAPTATION`
- Purpose: Motor-control/mixed-signal case with ADC DMA, calibration and complementary PWM that requires an FAE-owned semantic adaptation.

This is an original, minimal **source-profile fixture** for the offline
Migration Accelerator. It is not copied from ST example code, is not a full
CubeMX-generated project, and is not board-runnable firmware. The `.ioc`
fragment and `Core/Src/main.c` preserve realistic STM32 HAL call shapes so
that scanner classification, target recommendation, PoC planning, and
customer-report privacy can be regression-tested.

Regenerate the checked-in trial output from the repository root:

```bash
SOURCE_DATE_EPOCH=1787356800 python3 tools/migration_accelerator.py assess \
  examples/migration/stm32-representative/stm32g474ret6-motor-control/project \
  --requirements examples/migration/stm32-representative/stm32g474ret6-motor-control/requirements.json \
  --output examples/migration/stm32-representative/stm32g474ret6-motor-control/trial/assessment.fae.json
```
