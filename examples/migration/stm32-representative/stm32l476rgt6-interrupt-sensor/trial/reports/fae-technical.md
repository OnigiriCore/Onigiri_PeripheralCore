# Migration Technical Report — STM32L476RGT6_Interrupt_Sensor

- Assessment ID: `4900cb795d4a8813eb1f`
- Overall: `NEEDS_ADAPTATION`
- API-name recognition (not semantic coverage): 100.0%
- Effort band: `M` (HIGH confidence)
- Board HIL: `NOT_RUN`

## Target shortlist

| Target | Device | Score | Status | Open gaps |
|---|---|---:|---|---|
| mc | PIC32CM1216MC00048 | 92 | FIT_WITH_ADAPTATION | Target adaptation remains for: wdt; STM32 watchdog prescaler/reload and enable policy require target-specific authority |
| ck | dsPIC33CK256MP508 | 87 | FIT_WITH_ADAPTATION | Target adaptation remains for: wdt; STM32 watchdog prescaler/reload and enable policy require target-specific authority |
| q35 | PIC18F56Q35 | 87 | FIT_WITH_ADAPTATION | Target adaptation remains for: wdt; STM32 watchdog prescaler/reload and enable policy require target-specific authority |
| gc | PIC32CM5112GC00064 | 15 | BLOCKED_STATIC | Missing proven HAL backends: gpio; Target adaptation remains for: wdt; STM32 watchdog prescaler/reload and enable policy require target-specific authority; Selected evaluation hardware is a family/package surrogate |
| jh | PIC32CM2532JH01048 | 15 | BLOCKED_STATIC | Missing proven HAL backends: gpio; Target adaptation remains for: wdt; STM32 watchdog prescaler/reload and enable policy require target-specific authority; Selected evaluation hardware is a family/package surrogate |
| ak | dsPIC33AK128MC105 | 10 | BLOCKED_STATIC | Missing proven HAL backends: gpio; Target adaptation remains for: wdt; STM32 watchdog prescaler/reload and enable policy require target-specific authority; Selected evaluation hardware is a family/package surrogate |

## Risks

- **MEDIUM — Requires target adaptation**: Assign an FAE/software owner to close semantic differences.
- **LOW — Portable with async service**: Integrate the portable async service and validate callback latency.

## Boundaries

- board_hil: `NOT_RUN`
- functional_safety: `NOT_ASSESSED`
- performance_equivalence: `NOT_ASSESSED_REQUIRES_FAE`
- pricing_availability: `NOT_ASSESSED`
- security: `NOT_ASSESSED`
