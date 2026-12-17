# Future port gates

Before adding a target adapter:

1. Fix the exact device part number and package-qualified suffix.
2. Record an authoritative compiler and DFP version that enumerates that exact device.
3. Recover the device header, linker script, configuration bits, errata authority, and pin/PPS authority.
4. Add register-mock behavior for timeout, SPI CS cleanup, I2C repeated START/error recovery, ADC reference/result width, and WDT state.
5. Pass the real vendor compiler/linker and produce non-empty ELF/HEX plus JSON evidence.
6. Keep flash/HIL/electrical/timing as a separate terminal gate.

No nearby device may close another target's gate.
