# Onigiri PeripheralCore contributor guide

## Authority and dependency direction

- `include/mcu_hal/` is the only portable implementation contract authority.
- `src/core/` contains MCU-independent algorithms only.
- `targets/<exact-device>/` contains vendor headers, SFRs, configuration bits,
  pin/PPS/PMUX authority, and exact-device behavior.
- `compat/cmsis-driver/` and `compat/stm32-hal/` are thin migration front ends.
  They must call the native contract; they must not implement a second hardware
  driver stack.
- `tools/migration_accelerator.py` assesses migration and generates reports. It
  must not become a second peripheral implementation or silently edit customer
  source.
- A neighboring MCU or surrogate board cannot close an exact-device compile or
  HIL gate.

## Non-negotiable semantics

- No loop-count timeout may masquerade as time.
- Synchronous operations use a bound monotonic source and one whole-operation
  deadline.
- SPI software CS is restored on every exit. External-CS ownership means the
  backend never changes the CS line.
- Native I2C addresses are unshifted 7-bit values; write/read uses repeated
  START. STM32 shifted addresses are converted only at the compatibility edge.
- I2C NACK, collision/arbitration loss, timeout, and generic I/O failure remain
  distinguishable; abort restores a reusable peripheral profile.
- ADC reference source, voltage, result width, and logical-channel mapping are
  explicit target facts.
- A disabled watchdog cannot return success from `kick()` or refresh.
- Unsupported CMSIS/STM32 behavior fails closed; source compatibility never
  authorizes semantic approximation.
- Pin/PPS/PMUX configuration is exact target/board authority.

## ARM migration profile

- STM32 `_IT` calls use a reviewed service-driven queue. Completion callbacks
  occur only after `mcu_hal_stm32_service()` progresses the request; this is not
  hardware IRQ latency equivalence.
- STM32 `_DMA` calls fail closed until a target-specific DMA executor is reviewed
  and registered. CPU polling must never masquerade as DMA.
- CMSIS staged I2C transmit + receive must become one native repeated-START
  transaction.
- STM32 `SPI_NSS_SOFT` maps to native external-CS ownership; migrated GPIO code
  owns the line.
- STM32 compatibility is a source subset, not ST binary ABI.
- CMSIS hardware validation and evaluation-board HIL remain open until physical
  evidence exists.

## Migration Accelerator authority

- Customer assessment is offline and must not upload source or use telemetry.
- Customer outputs must not contain source paths, source contents, repository
  URLs, customer identity, CRM data, opportunity score, volume, or margin data.
- Customer tool bundles contain only the offline assessor, reviewed rules,
  schemas, documentation, and checksums; they must never contain customer source
  or commercial overlays.
- Customer report packages require closed checksums and a passing ZIP CRC check.
- Detailed technical reports may include relative source paths only when explicitly requested
  with `--include-paths`.
- Assessment and reporting are technical-only; commercial ranking is outside
  the public project.
- Target ranking is static fit only. Performance, memory, timing, electrical,
  safety, security, price, and availability remain separate authorities.
- Whole-project assessment must include clock, RCC/MSP, NVIC/IRQ, DMA-link,
  watchdog-policy, calibration/filter, and advanced-timer glue. A peripheral-call
  surface scan alone cannot authorize `AUTO` or `AUTO_WITH_SERVICE`.
- Actual migration validation requires the migrated application to compile and
  link with the exact Microchip vendor compiler/DFP. A generated report alone is
  not actual migration evidence.
- `HIL=PASS` requires explicit HIL evidence. Static evidence cannot promote HIL.
- Anonymized feedback may generate reviewed rule-change proposals; it must never
  mutate migration rules automatically.

## Required local commands

```bash
python3 tools/mcu.py arm-compat
python3 tools/validate_arm_migration.py
python3 harness/mcu_hal/run.py --mode migration
python3 tools/mcu.py smoke
python3 tools/migration_accelerator.py self-test
python3 -m unittest discover -s tests/migration_accelerator -v
python3 examples/migration/stm32-representative/run_trials.py --check
python3 examples/migration/actual/validate_migrations.py
python3 -m py_compile tools/*.py harness/mcu_hal/*.py
bash -n tools/*.sh
```

With vendor toolchains and exact DFPs:

```bash
python3 tools/mcu.py gate q35
python3 tools/mcu.py gate ck
python3 tools/mcu.py gate ak
python3 tools/mcu.py gate jh
python3 tools/mcu.py gate mc
python3 tools/mcu.py gate gc
python3 tools/mcu.py build-actual-migration f446-mc
python3 tools/mcu.py build-actual-migration l476-mc
python3 tools/mcu.py build-actual-migration g474-ck
```

## Evidence and HIL boundary

Do not claim `PREHIL_STATIC_READY_FOR_HARDWARE[target]` without the real
compiler/DFP gate and `build/<target>/build-evidence.json`. Never describe host,
register-mock, compatibility, assessment, report, or vendor-compile success as
physical HIL.

## Source boundary

Only add independently reviewed, redistributable code. Keep deployment-specific
projects, board applications, recordings and internal design notes separate.
Never import another repository's history or generated build inventory.
Check the staged files against the approved source list before publishing.

## Git discipline

Never commit generated `build/`, report outputs, customer source, feedback DBs,
caches, downloaded compilers/DFPs, ELF/HEX outputs, temporary transfer machinery,
credentials, or secrets. Keep static and hardware terminal states separate in
commit and PR descriptions.
