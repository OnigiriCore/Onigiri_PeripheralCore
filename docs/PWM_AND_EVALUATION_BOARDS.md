# PWM and evaluation-board integration

## Scope

This project provides the portable PWM contract, deterministic timer planning,
evaluation-board authority profiles, a fail-closed profile validator, a
read-only verification/self-improvement harness.

The current tree includes native CK and MC baseline PWM adapters and advertises
one instance there; Q35/AK/JH/GC retain zero native PWM capability. The former
blanket statement that every target retained `pwm_count=0` was stale.
Portable planner and compatibility tests do not cover the CK PG1 or MC TCC
register implementation. Build evidence now reports this missing target-PWM
mock coverage explicitly. No board waveform, stop-state or fault-coverage
qualification is inferred from those counts, or from compile/link success.
Complementary/dead-time/fault-input features remain unsupported.

## Portable PWM contract

The common API defines:

- nonzero requested carrier frequency;
- duty in fixed-point ppm (`0..1000000`);
- edge or center alignment;
- active-high or active-low polarity;
- explicit inactive, active or high-impedance stop state;
- one whole-operation timeout;
- returned source clock, prescaler, period, compare, actual frequency and
  actual duty.

The planner can enforce a carrier that never exceeds the request. Center-
aligned planning accounts for the up/down factor. Complementary output, dead
time and hardware fault inputs are independent capabilities and are never
inferred from baseline PWM.

## Board qualification

- `exact_device`: the official evaluation board mounts the exact selected
  target.
- `official_family_surrogate`: the official board mounts a neighboring device.
  It may support exploratory runs but is permanently `EXACT_HIL_BLOCKED` until
  exact-device hardware is supplied and separately qualified.

| Exact target | Evaluation hardware | Qualification | Exact HIL gate |
|---|---|---|---|
| PIC18F56Q35 | EV55P36A | exact device | partial pin map, no native PWM, not run |
| dsPIC33CK256MP508 | DM330030 | exact device | eligible; not run |
| dsPIC33AK128MC105 | EV74H48A + EV02G02A, mounting MC106 | official family surrogate | blocked |
| PIC32CM2532JH01048 | EV29G58A, mounting PIC32CM5164JH01048 | official family/package surrogate | blocked |
| PIC32CM1216MC00048 | EV15N46A | exact device | eligible; not run |
| PIC32CM5112GC00064 | EV17V75A, mounting PIC32CM5112GC00100 | official family surrogate | blocked |

Probe locators marked `planned` must be confirmed against downloaded board
design files before a target is flashed. A surrogate run cannot close an exact-
device HIL gate.

## Vendor tool discovery

XC32 Device Family Packs do not all extract to the same directory shape. The
bootstrap now discovers exactly one compiler-support root by locating the exact
device linker script below an `xc32` directory, writes a relative marker and
rejects ambiguous or escaping paths. The bootstrap uses that marker rather
than assuming `$PACK/$DEVICE/xc32`. This prevents a warm cache from hiding an
incorrect DFP-root assumption.

Every closeout head must run:

- portable and target register-mock smoke;
- PWM contract and board-profile validator;
- XC8 exact PIC18F56Q35 compile/link/HEX;
- XC-DSC exact dsPIC33CK256MP508 compile/link/HEX;
- XC-DSC exact dsPIC33AK128MC105 compile/link/HEX;
- XC32 exact JH01, MC00 and GC00 compile/link/HEX matrix.

## HIL evidence minimum

Each run must capture board profile ID, mounted device identity, debugger serial,
firmware SHA-256, measured power voltage, confirmed probe locator, requested and
measured frequency, requested and measured duty, start/stop waveform, boundary
duty behavior and a negative/error test.

## Harness boundary

`harness/mcu_hal/` may verify, normalize failures and emit review-only proposals.
It may not edit source, change Git state, install tools, use the network or call
an LLM.
