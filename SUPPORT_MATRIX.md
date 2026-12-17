# Device support

[Home](README.md) · [Test instructions](docs/DEVELOPMENT.md) · [Board profiles](boards/profiles/)

The table lists the compiler and Device Family Pack (DFP) inputs for each build. All six native vendor builds and physical tests are **NOT_RUN for this snapshot**. Use a matching compiler, pack and device before drawing conclusions about target behavior.

| Key | Native MCU | Toolchain | DFP | Board qualification |
| --- | --- | --- | --- | --- |
| q35 | PIC18F56Q35 | XC8 4.00 | PIC18F-Q 1.30.487 | EV55P36A, partial native pin map |
| ck | dsPIC33CK256MP508 | XC-DSC 4.00 | dsPIC33CK-MP 1.16.521 | DM330030, exact part |
| ak | dsPIC33AK128MC105 | XC-DSC 4.00 | dsPIC33AK-MC 1.6.272 | EV74H48A + EV02G02A mounts MC106, blocked |
| jh | PIC32CM2532JH01048 | XC32 6.00 | PIC32CM-JH 1.7.296 | EV29G58A, different device, blocked |
| mc | PIC32CM1216MC00048 | XC32 6.00 | PIC32CM-MC 1.5.244 | EV15N46A, exact part |
| gc | PIC32CM5112GC00064 | XC32 6.00 | PIC32CM-GC00 1.0.27 | EV17V75A, different package, blocked |

## Limits to check first

- Query [device capabilities](include/mcu_hal/capability.h) before using a peripheral. Native PWM is implemented for ck and mc only. The [PWM guide](docs/PWM_AND_EVALUATION_BOARDS.md) describes coverage limits.
- The [STM32 profile](docs/migration/STM32_HAL_PROFILE.md) uses service-driven callbacks. Requests requiring unsupported DMA semantics fail explicitly.
- The [CMSIS-Driver profile](docs/migration/CMSIS_DRIVER_PROFILE.md) covers a source subset for SPI, I²C and GPIO.
- The optional [FOC and LAN9253 host test](tests/host/test_foc_lan9253.c) uses a simulated SPI device. The test does not qualify real-time control, a physical EtherCAT bus or a power stage.
- Migration examples include three source ports. The assessment results, exact-target compiler results and board measurements are independent.
