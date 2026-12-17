# HAL Contract v0.4 (audit clarifications)

## Dependency rule
Public headers never expose vendor SFR/register types, compiler-specific types, generated-framework objects, interrupt-vector names, or mandatory CMSIS. Target capability and explicit error returns are authoritative; adapters must not fake unsupported semantics.

## Time
All deadlines use unsigned modular subtraction. A timeout is nonzero and no larger than `0x7fffffff` ticks. A platform binds an actually monotonic source and publishes its resolution; synchronous drivers refuse to open without it. Rebinding or unbinding is permitted only after all drivers are closed.

## SPI
`mcu_hal_spi_transfer` is synchronous and transaction-atomic for one bus instance. Its timeout applies to the complete transaction. For software-CS ownership, the board token is explicit, CS is asserted before byte zero, and it is deasserted on every success/error exit. The programmed divider must not make SCK faster than requested. DMA is a capability, never assumed. A target may reject unsupported bit order or CS ownership with `MCU_HAL_ENOTSUP`.

## I2C
Addresses are unshifted 7-bit values. Combined write/read is one transaction using repeated START. Address/data NACK, collision, timeout, busy, and generic I/O failure are distinguishable. Every poll is deadline-bounded. On an aborted host transaction, the adapter requests STOP when possible and resets/reapplies the peripheral profile before releasing ownership. Physical stuck-bus recovery by GPIO clock pulses is board policy and is not claimed here.

## ADC
A raw code has no engineering-unit meaning without its selected reference. Reference selection, `reference_uv`, supported channel set, and result width are target facts. Q35 exposes a 10-bit VDD-referenced result. Its external logical channel codes
follow DS40002671A table 43-6 (A0..A7, B0..B7, C0..C2, E0..E2, F0..F7).
SPI/I2C-reserved pins return EBUSY; reserved/internal mux codes return ENOTSUP.
The selected pin becomes analog input with its pull-up disabled and is reserved
until another ADC channel is selected or ADC is closed; old pins remain inputs.
The reference profile uses 32 ADC-clock acquisition periods, not an ST cycle
count or a claimed analog-accuracy qualification. CK currently exposes a 12-bit integer VDD-referenced AN0 result using common software trigger. Conversion and core-power waits are deadline-bounded.

## PWM
`frequency_hz` is nonzero, `duty_ppm` is in `[0, 1000000]`, and the whole operation uses a valid nonzero timeout. Edge and center alignment, active polarity and stop state are explicit. A target adapter returns the actual source clock, prescaler, period, compare, frequency and duty that it programmed. With fail-safe planning enabled, the selected carrier never exceeds the request. Unsupported alignment, polarity, high-impedance stop, complementary output, dead time or hardware fault behavior returns `MCU_HAL_ENOTSUP`; the HAL does not synthesize a misleading approximation. Stop establishes the configured safe state before ownership is released. Complementary, dead-time and fault-input support are independent capabilities, not implied by baseline PWM.

## WDT
The HAL never reports a watchdog as enabled merely because a service instruction exists. Boot configuration, nominal timeout, window semantics, and the silicon-specific service operation must be proven. Q35 has WWDT disabled. CK uses `FWDTEN=ON_SW`, starts with `WDTCON.ON=0`, and writes the dsPIC clear key only when software has already enabled the WDT.

## GPIO
Pin identity is an opaque board binding. Electrical mode, pull-up, analog/digital state, direction, and initial output value are explicit. LAT is established before output direction to avoid a direction-change glitch. Peripheral-reserved pins cannot be reconfigured through generic GPIO. A target with no proven generic bindings reports `gpio_binding_count=0` and returns `MCU_HAL_ENOTSUP`.

## Pin routing and board ownership
Device support and board support are separate authorities. An exact-device compile does not prove that an evaluation board mounts the device or exposes the selected signal. Board profiles identify the mounted device, debugger, power assumptions and probe locator. Q35 EV55P36A, CK DM330030 and MC00 EV15N46A are exact-device profiles. AK EV74H48A+EV02G02A, JH01 EV29G58A and GC00 EV17V75A are official family surrogates and remain `EXACT_HIL_BLOCKED`. A surrogate run cannot close an exact-device HIL gate.

## Exact-device authority
A target gate belongs to one exact device part number. Headers, linker script, configuration-bit definitions, errata, and DFP enumeration must all correspond to that exact part. A neighboring device or family-level compile cannot close the designated target gate.

## HIL promotion
Static compile, register-mock behavior and board availability are not HIL evidence. Promotion requires the board profile ID, exact mounted-device identity, debugger identity, firmware hash, measured supply, confirmed probe locator, requested and measured PWM frequency/duty, start/stop waveform and at least one negative/error case. Documentation promotion and harness-policy changes require explicit human review.

## Execution context and cancellation
The native synchronous API is single-owner and externally serialized. It is not
an ISR-safe or lock-free multi-client API. The monotonic source must progress
while a call waits. Readiness flags do not waive the whole-operation deadline.
On SPI timeout or I/O fault the backend disables the transfer engine and closes
the instance; reopen before retrying. Already transmitted bytes and received
buffer prefixes cannot be rolled back. "Transaction-atomic" describes ownership
and CS framing, not all-or-nothing peripheral/remote-device side effects.

## Resource ownership

The native PIC18F56Q35 binding in `targets/pic18f56q35/q35_board.h` selects
SPI master mode with CS on RA5, SDO on RC2, SDI on RC5 and SCK on RC6.
Check the routing against the actual board before use. Native PWM is
unavailable on this target. A device feature must have a validated implementation
before a portable capability can advertise it.

## Evidence scope
`build` proves only exact compile/link and produced artifact bytes. `gate` also
runs host/mock/compat tests in the same process, against the same source
inventory. Register mocks are partial behavioral models, not peripheral-wide
qualification; target PWM register behavior is separately marked `not_run`.
A failed build invalidates stale ELF/HEX/evidence before toolchain resolution.
Static manifests cannot self-promote to HIL accepted by editing a status label.
