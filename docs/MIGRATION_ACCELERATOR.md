# Onigiri PeripheralCore Migration Accelerator

[日本語](MIGRATION_ACCELERATOR.ja.md)

The Migration Accelerator assesses technical migration work from STM32 HAL or
CMSIS-Driver source to the Onigiri PeripheralCore contract. It runs offline using
Python's standard library. It scans source; it does not edit the application or
implement a second hardware driver stack.

This Development Preview distributes tool version **0.1.0** and assessment
schema **1.2**. Technical fit, exact compiler evidence, and physical hardware
results remain separate.

## Requirements

Use Python 3.10 or newer on Linux or Windows. Assessment and report commands
need no vendor compiler or additional Python packages. Run commands from the
repository root. On Windows, use `python` in place of `python3` if appropriate
for the installed interpreter.

## Generate a sanitized technical report

```bash
python3 tools/migration_accelerator.py customer-report PATH_TO_PROJECT --out migration-report
```

| Output | Purpose |
|---|---|
| `assessment.customer.json` | Machine-readable technical assessment |
| `customer-readiness.html` | Standalone report with local styling |
| `customer-readiness.md` | Text report |
| `customer-report-package.zip` | Report files and SHA-256 manifest |

The historical command name `customer-report` selects sanitized output. Source
contents and file paths are omitted, and the project name is replaced by a
fingerprint-based label. Device metadata, API names, technical requirements,
and fingerprints remain. Review artifacts before sharing; the lexical scanner
is not a general-purpose anonymizer for arbitrary identifiers embedded in source.
No report is uploaded automatically.

## Detailed technical assessment

```bash
python3 tools/migration_accelerator.py assess PATH_TO_PROJECT --include-paths --output assessment.json
python3 tools/migration_accelerator.py report assessment.json --audience technical --out technical-report
python3 tools/migration_accelerator.py poc-plan assessment.json --output poc-plan.json
python3 tools/migration_accelerator.py nativeize assessment.json --output nativeization-plan.json
```

`--include-paths` explicitly includes relative source paths in the detailed
assessment. `--audience technical` produces a detailed technical appendix;
`--audience all` writes sanitized and detailed technical reports. The retained
`fae` audience alias selects the same technical content with the historical
`fae-technical` filenames. Sanitized reports remove the detailed path inventory
again before writing.

Only technical evaluation is available: source classification, static target
fit, effort estimates, validation plans, evidence packaging, and local technical
feedback. The tool does not assign business priorities.

## Classifications and their limits

| Classification | Meaning |
|---|---|
| `AUTO` | Observed calls fit the current blocking source profile |
| `AUTO_WITH_SERVICE` | Integrate the portable service and validate callback behavior |
| `NEEDS_DMA_BACKEND` | A real target DMA executor still needs implementation and proof |
| `NEEDS_ADAPTATION` | Target-specific integration or semantics need engineering work |
| `BLOCKED` | The current profile has no equivalent for observed functionality |
| `INSUFFICIENT_EVIDENCE` | Missing, skipped, or unrecognized evidence prevents a positive assessment |

The scanner is lexical rather than a C compiler. API-name recognition is not
semantic coverage or a whole-application portability guarantee. Clock/MSP,
IRQ, DMA links, watchdog policy, calibration/filter behavior, and advanced
timers require separate analysis. Unsupported scope and incomplete scans fail
closed. Input projects cannot replace the distribution's assessment rules.

## Static target shortlist

The six target profiles describe implementation scope and open gaps. Ranking
uses technical requirements, available HAL backends, async/DMA needs,
architecture, DSP/PWM hints, and exact-versus-surrogate evaluation hardware.
It does not measure performance, memory use, latency, electrical behavior,
functional safety, security, price, availability, or production readiness.

The retained evidence-state names are:

```text
performance_equivalence = NOT_ASSESSED_REQUIRES_FAE
board_hil              = NOT_RUN
```

These names require separate engineering measurements. A host test, report,
register mock, or successful vendor compile cannot promote hardware HIL.

## Evidence packages

```bash
python3 tools/migration_accelerator.py evidence-pack assessment.json --report-dir technical-report --hil-state NOT_RUN --output migration-evidence.zip
```

Add exact compiler receipts with `--build-evidence FILE` and hardware records
with `--hil-evidence FILE`. A requested `--hil-state PASS` requires an explicit
hardware evidence file. The command packages supplied evidence and its hashes;
it does not independently judge measurement quality or completeness.
Evidence packages can contain detailed reports and are not sanitized sharing
packages.

## Local technical feedback

```bash
python3 tools/migration_accelerator.py feedback-add --database migration-outcomes.json --record migration/examples/anonymized-outcome.json
python3 tools/migration_accelerator.py feedback-summary --database migration-outcomes.json
```

Only declared technical outcome fields are accepted. Identifying field names
and unknown fields are rejected. Keep values non-identifying as well. The
database stays local, and summaries never modify assessment rules.

## Reproducible host checks

```bash
python3 tools/migration_accelerator.py self-test
python3 -m unittest discover -s tests/migration_accelerator -v
python3 -m unittest discover -s tests/release -p test_assessment_release.py -v
python3 examples/migration/stm32-representative/run_trials.py --check
python3 examples/migration/actual/validate_migrations.py
```

Representative trials use a fixed `SOURCE_DATE_EPOCH` and compare complete
outputs and checksums. The tests include positive, adaptation,
incomplete-evidence, and blocked cases. To regenerate intentional fixture
changes, run `python3 examples/migration/stm32-representative/run_trials.py --write`
and review the resulting differences.

Three migration examples are included: STM32F446RET6 to PIC32CM1216MC00048,
STM32L476RGT6 to PIC32CM1216MC00048, and STM32G474RET6 to dsPIC33CK256MP508.
The validator reports vendor builds as not run when current compile receipts
are absent. After building with exact vendor toolchains, run
`python3 examples/migration/actual/validate_migrations.py --require-build` to
require matching ELF/HEX and source evidence. No command here flashes a board.

See [privacy and authority](MIGRATION_PRIVACY_AND_AUTHORITY.md) and
[standalone reporting](customer/OFFLINE_REPORTING.md).
