# C:2025 screening for portable firmware

Run on Linux with Clang, GCC, binutils, Bash and Python 3.10 or newer.

```sh
python3 -m unittest discover -s tests/misra2025 -v
python3 tools/ci/misra_evidence.py
bash tests/misra2025/runtime.sh
python3 tools/ci/misra2025.py --gate
```

This project uses a C11 screening profile. The catalog records 201 rules and
22 directives. It contains short review topics. It does not supply the standard.
The analysis reports pattern matches, including advisory findings. A clean run
does not establish compliance. There is no finding baseline or suppression list.

## What fails CI

- A candidate from any of the 217 partial checks, a failed control or a missing
  source, catalog identity, compiler or test. The profile disapplies 15.5.
- Clang errors, including implicit function declarations, or a failed relocatable
  link of the host objects. These may stop the run before generation of JSON.
- A missing source, header or test anchor, an unexpected writable symbol, or
  loss of the incomplete PWM types in the unsupported backend.
- Failed host regressions for ADC, time, PWM, FOC, LAN9253 or Touch. Address
  and undefined behavior sanitizers run with leak checking disabled.

## Five decisions requiring review

The report in build/review-evidence.json describes checks that assist review.
Dir 2.1 needs production builds in addition to host compilation. Dir 3.1 needs
approved requirements beyond one local test and interface anchor per unit.
Dir 4.8 checks a specific opaque interface, with other types subject to review.
For Dir 5.1, the writable symbol inventory guards the time source. Bind and
unbind before concurrent operation. Verify interrupt, DMA and task ownership
in the actual application. Rule 8.7 requires application users of exported
functions. The relocatable object references show only other core units.

## Interpreting output

See build/misra2025.json for the scope of each partial check and profiles.
Findings use rule, file and line. Multiple expressions may share one location.
Diagnostics and AST nodes use the host ABI. Selected lexical checks also see
text under conditionals. Constant, direct-call, name and local block patterns
do not model all essential types, aliases, macro expansions or control paths.
Check production definitions, compiler behavior, indirect calls, buffer contracts,
requirements and permitted deviations separately. A failed check needs review
against the applicable edition. No automatic deviation or approval is granted.
