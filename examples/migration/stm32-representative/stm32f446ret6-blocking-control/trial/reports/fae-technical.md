# Migration Technical Report — STM32F446RET6_Blocking_Control

- Assessment ID: `488c7ac084ec4b31818b`
- Overall: `NEEDS_ADAPTATION`
- API-name recognition (not semantic coverage): 100.0%
- Effort band: `S` (HIGH confidence)
- Board HIL: `NOT_RUN`

## Target shortlist

| Target | Device | Score | Status | Open gaps |
|---|---|---:|---|---|
| mc | PIC32CM1216MC00048 | 92 | FIT_WITH_ADAPTATION | Target adaptation remains for: wdt; STM32 watchdog prescaler/reload and enable policy require target-specific authority |
| ck | dsPIC33CK256MP508 | 87 | FIT_WITH_ADAPTATION | Target adaptation remains for: wdt; STM32 watchdog prescaler/reload and enable policy require target-specific authority |
| q35 | PIC18F56Q35 | 37 | BLOCKED_STATIC | Missing proven HAL backends: pwm; Target adaptation remains for: wdt; STM32 watchdog prescaler/reload and enable policy require target-specific authority |
| gc | PIC32CM5112GC00064 | 10 | BLOCKED_STATIC | Missing proven HAL backends: gpio, pwm; Target adaptation remains for: wdt; STM32 watchdog prescaler/reload and enable policy require target-specific authority; Selected evaluation hardware is a family/package surrogate |
| jh | PIC32CM2532JH01048 | 10 | BLOCKED_STATIC | Missing proven HAL backends: gpio, pwm; Target adaptation remains for: wdt; STM32 watchdog prescaler/reload and enable policy require target-specific authority; Selected evaluation hardware is a family/package surrogate |
| ak | dsPIC33AK128MC105 | 5 | BLOCKED_STATIC | Missing proven HAL backends: gpio, pwm; Target adaptation remains for: wdt; STM32 watchdog prescaler/reload and enable policy require target-specific authority; Selected evaluation hardware is a family/package surrogate |

## Risks

- **MEDIUM — Requires target adaptation**: Assign an FAE/software owner to close semantic differences.

## Boundaries

- board_hil: `NOT_RUN`
- functional_safety: `NOT_ASSESSED`
- performance_equivalence: `NOT_ASSESSED_REQUIRES_FAE`
- pricing_availability: `NOT_ASSESSED`
- security: `NOT_ASSESSED`
