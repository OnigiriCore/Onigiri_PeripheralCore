# Actual STM32-to-Microchip migrations

These projects are compile/link migrations, not scanner-only fixtures. Each keeps
the STM32 HAL-facing application shape where the current compatibility contract
is proven and moves clock, pin, instance, watchdog, DMA and advanced PWM policy
into explicit target glue.

| Source | Microchip target | Preserved | Explicit adaptation |
|---|---|---|---|
| STM32F446RET6 | PIC32CM1216MC00048 | blocking GPIO/SPI/I2C/ADC/PWM calls | clock/pin/instance binding; STM32 IWDG programming is not portable |
| STM32L476RGT6 | PIC32CM1216MC00048 | SPI/I2C/ADC `_IT` calls and callbacks | service-driven progress; calibration/filter/IWDG policy |
| STM32G474RET6 | dsPIC33CK256MP508 | SPI, ADC sample loop, center-aligned high-side PWM | ADC DMA becomes service sampling; complementary/dead-time path remains open |

`vendor compile/link PASS` does not mean board HIL or performance equivalence.
Those remain `NOT_RUN` / `NOT_ASSESSED_REQUIRES_FAE`.

## Validate prediction versus the actual port

```bash
python3 examples/migration/actual/validate_migrations.py
```

After exact Microchip vendor builds are present under `build/actual-migrations`,
require all three compile/link receipts with:

```bash
python3 examples/migration/actual/validate_migrations.py --require-build
```

The validation found that the original F446 `AUTO` and L476
`AUTO_WITH_SERVICE` fixture results were API-surface-only and understated
clock/MSP/IRQ/watchdog adaptation. Accelerator v1.1 corrects both full-project
classifications to `NEEDS_ADAPTATION`. G474 remains `NEEDS_ADAPTATION`, and its
DMA/complementary-PWM gaps were confirmed by the actual port.
