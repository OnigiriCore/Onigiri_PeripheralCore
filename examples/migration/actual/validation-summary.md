# Actual Migration Accelerator Validation

| Source | Original surface prediction | Corrected full-project prediction | Top target | Vendor build | Verdict |
|---|---|---|---|---|---|
| STM32F446RET6 | `AUTO` | `NEEDS_ADAPTATION` | PIC32CM1216MC00048 | `PASS` | `UNDERSTATED_PLATFORM_AND_WATCHDOG_ADAPTATION` |
| STM32L476RGT6 | `AUTO_WITH_SERVICE` | `NEEDS_ADAPTATION` | PIC32CM1216MC00048 | `PASS` | `UNDERSTATED_CLOCK_IRQ_FILTER_CALIBRATION_AND_WATCHDOG_WORK` |
| STM32G474RET6 | `NEEDS_ADAPTATION` | `NEEDS_ADAPTATION` | dsPIC33CK256MP508 | `PASS` | `CLASSIFICATION_CORRECT_DMA_AND_COMPLEMENTARY_PWM_GAPS_CONFIRMED` |

The original representative fixtures were API-surface trials, not complete-project
migration predictions. The current accelerator scans clock/MSP/NVIC/IRQ/DMA glue and
treats STM32 watchdog policy as target adaptation.

Board HIL remains `NOT_RUN`; performance equivalence remains
`NOT_ASSESSED_REQUIRES_FAE`.
