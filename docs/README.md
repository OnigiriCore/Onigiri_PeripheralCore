# Documentation

[Home](../README.md) · [Japanese overview](../README.ja.md) · [Repository map](REPOSITORY_MAP.md)

## Firmware

Start with the [HAL contract](contracts/HAL_CONTRACT.md) for ownership, timing and error semantics. Then check the [device list](../SUPPORT_MATRIX.md), [board guide](PWM_AND_EVALUATION_BOARDS.md) and [porting requirements](PORT_AUTHORITY.md).

## Application migration

1. [Assess the source offline](MIGRATION_ACCELERATOR.md) or [read the Japanese guide](MIGRATION_ACCELERATOR.ja.md).
2. Choose the [STM32](migration/STM32_HAL_PROFILE.md) or [CMSIS](migration/CMSIS_DRIVER_PROFILE.md) adapter.
3. Inspect the [application examples](../examples/migration/actual/) and [hardware test plan](migration/ARM_MIGRATION_HIL_PLAN.md).

## Development

Read [local verification](DEVELOPMENT.md), [contribution guidelines](../CONTRIBUTING.md) and [third-party notices](THIRD_PARTY.md).
