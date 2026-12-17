# Migration PoC Plan — dsPIC33CK256MP508

Assessment: `035770ffdf5709fecfcd`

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
- **P2 — PWM migrated application proof**
  - native-vs-migrated behavior
  - requested-vs-measured
  - error-path result
- **P2 — SPI migrated application proof**
  - native-vs-migrated behavior
  - requested-vs-measured
  - error-path result
- **P3 — True DMA executor and interrupt proof**
  - DMA channel mapping
  - IRQ completion
  - alignment
  - throughput
  - CPU load

## Acceptance

- static: All selected exact vendor gates pass on one source commit.
- hil: Measured board evidence exists and authority is EXACT; surrogate evidence remains exploratory.
- performance: FAE records CPU load, memory, latency, throughput, and electrical measurements; no implicit equivalence claim.

HIL state: `NOT_RUN`
