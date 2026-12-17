# MCU HAL verification and self-improvement harness

This harness is deliberately **review-only**. It runs deterministic gates,
records normalized failures, and proposes candidate improvements. It never edits
source, changes Git state, installs packages, calls an LLM, uses the network, or
promotes a static result to hardware authority.

## Commands

```text
python harness/mcu_hal/run.py --self-test
python harness/mcu_hal/run.py --mode quick
python harness/mcu_hal/run.py --mode migration
python harness/mcu_hal/run.py --mode smoke
python harness/mcu_hal/run.py --mode gate --target ak
python harness/mcu_hal/propose_improvements.py --self-test
python harness/mcu_hal/propose_improvements.py
```

- `quick` runs native host contracts, CMSIS/STM32 compatibility, migration-profile
  validation, PWM contracts, and board-profile validation.
- `migration` focuses on the ARM migration surfaces and then runs the complete
  static smoke suite.
- `smoke` runs all portable, compatibility, semantic, and register-mock gates.
- `gate` additionally invokes one exact vendor-toolchain target gate when its
  compiler and DFP environment are present.

Failure fingerprints normalize repository paths, timestamps, PIDs, and
hexadecimal addresses so repeated defects cluster without hiding the original
output hash. Any proposal that changes source, harness policy, a board authority
statement, compatibility scope, or a promotion gate requires explicit human
review.
