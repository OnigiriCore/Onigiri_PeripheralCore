# Migration PoC Plan — PIC32CM1216MC00048

Assessment: `488c7ac084ec4b31818b`

## Scope

- **P0 — Exact vendor compile/link**
  - compiler identity
  - DFP identity
  - ELF
  - HEX
  - source fingerprint
- **P1 — Board startup and safe GPIO defaults**
  - programmer log
  - reset entry
  - pin ownership
- **P2 — ADC migrated application proof**
  - native-vs-migrated behavior
  - requested-vs-measured
  - error-path result
- **P2 — GPIO migrated application proof**
  - native-vs-migrated behavior
  - requested-vs-measured
  - error-path result
- **P2 — I2C migrated application proof**
  - native-vs-migrated behavior
  - requested-vs-measured
  - error-path result
- **P2 — PWM migrated application proof**
  - native-vs-migrated behavior
  - requested-vs-measured
  - error-path result
- **P2 — SPI migrated application proof**
  - native-vs-migrated behavior
  - requested-vs-measured
  - error-path result

## Acceptance

- static: All selected exact vendor gates pass on one source commit.
- hil: Measured board evidence exists and authority is EXACT; surrogate evidence remains exploratory.
- performance: FAE records CPU load, memory, latency, throughput, and electrical measurements; no implicit equivalence claim.

HIL state: `NOT_RUN`
