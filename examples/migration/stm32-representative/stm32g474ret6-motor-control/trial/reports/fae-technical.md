# Migration Technical Report — STM32G474RET6_Motor_Control

- Assessment ID: `035770ffdf5709fecfcd`
- Overall: `NEEDS_ADAPTATION`
- API-name recognition (not semantic coverage): 100.0%
- Effort band: `M` (HIGH confidence)
- Board HIL: `NOT_RUN`

## Target shortlist

| Target | Device | Score | Status | Open gaps |
|---|---|---:|---|---|
| ck | dsPIC33CK256MP508 | 67 | FAE_DMA_VALIDATION_REQUIRED | Target adaptation remains for: advanced_hal; Complementary PWM/dead-time/fault semantics are not implemented by this profile; No proven Migration Accelerator DMA executor for this target |
| mc | PIC32CM1216MC00048 | 17 | FAE_DMA_VALIDATION_REQUIRED | Target adaptation remains for: advanced_hal; Complementary PWM/dead-time/fault semantics are not implemented by this profile; No proven Migration Accelerator DMA executor for this target; DSP requirement needs FAE validation; High-speed PWM requirement needs target-specific review |
| ak | dsPIC33AK128MC105 | 0 | BLOCKED_STATIC | Missing proven HAL backends: pwm; Target adaptation remains for: advanced_hal; Complementary PWM/dead-time/fault semantics are not implemented by this profile; No proven Migration Accelerator DMA executor for this target; High-speed PWM requirement needs target-specific review; Selected evaluation hardware is a family/package surrogate |
| gc | PIC32CM5112GC00064 | 0 | BLOCKED_STATIC | Missing proven HAL backends: pwm; Target adaptation remains for: advanced_hal; Complementary PWM/dead-time/fault semantics are not implemented by this profile; No proven Migration Accelerator DMA executor for this target; DSP requirement needs FAE validation; High-speed PWM requirement needs target-specific review; Selected evaluation hardware is a family/package surrogate |
| jh | PIC32CM2532JH01048 | 0 | BLOCKED_STATIC | Missing proven HAL backends: pwm; Target adaptation remains for: advanced_hal; Complementary PWM/dead-time/fault semantics are not implemented by this profile; No proven Migration Accelerator DMA executor for this target; DSP requirement needs FAE validation; High-speed PWM requirement needs target-specific review; Selected evaluation hardware is a family/package surrogate |
| q35 | PIC18F56Q35 | 0 | BLOCKED_STATIC | Missing proven HAL backends: pwm; Target adaptation remains for: advanced_hal; Complementary PWM/dead-time/fault semantics are not implemented by this profile; No proven Migration Accelerator DMA executor for this target; DSP requirement needs FAE validation; High-speed PWM requirement needs target-specific review |

## Risks

- **HIGH — Requires a proven target DMA backend**: Select a target and prove a real DMA executor; do not emulate DMA with polling.
- **MEDIUM — Requires target adaptation**: Assign an FAE/software owner to close semantic differences.

## Boundaries

- board_hil: `NOT_RUN`
- functional_safety: `NOT_ASSESSED`
- performance_equivalence: `NOT_ASSESSED_REQUIRES_FAE`
- pricing_availability: `NOT_ASSESSED`
- security: `NOT_ASSESSED`
