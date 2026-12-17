# STM32H753ZIT6 — connected-gateway trial fixture

- STM32 family: `STM32H7`
- Official evaluation board: `NUCLEO-H753ZI`
- Expected highest migration classification: `BLOCKED`
- Purpose: High-performance connected-gateway shape that deliberately exposes Ethernet, SAI and QSPI scope gaps in addition to DMA requirements.

This is an original, minimal **source-profile fixture** for the offline
Migration Accelerator. It is not copied from ST example code, is not a full
CubeMX-generated project, and is not board-runnable firmware. The `.ioc`
fragment and `Core/Src/main.c` preserve realistic STM32 HAL call shapes so
that scanner classification, target recommendation, PoC planning, and
customer-report privacy can be regression-tested.

Regenerate the checked-in trial output from the repository root:

```bash
SOURCE_DATE_EPOCH=1787356800 python3 tools/migration_accelerator.py assess \
  examples/migration/stm32-representative/stm32h753zit6-connected-gateway/project \
  --requirements examples/migration/stm32-representative/stm32h753zit6-connected-gateway/requirements.json \
  --output examples/migration/stm32-representative/stm32h753zit6-connected-gateway/trial/assessment.fae.json
```
