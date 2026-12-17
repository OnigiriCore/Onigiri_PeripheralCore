#!/usr/bin/env python3
"""Semantic/static verifier for exact PIC32CM JH01, MC00 and GC00 adapters."""

from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
checks: list[tuple[str, str, bool]] = []


def require(path: str, patterns: list[tuple[str, str]]) -> None:
    text = (ROOT / path).read_text(encoding="utf-8")
    for description, pattern in patterns:
        checks.append((path, description, re.search(pattern, text, re.M) is not None))


def forbid(path: str, patterns: list[tuple[str, str]]) -> None:
    text = (ROOT / path).read_text(encoding="utf-8")
    for description, pattern in patterns:
        checks.append((path, description, re.search(pattern, text, re.M) is None))


common = "targets/pic32cm_common/pic32cm_sercom_hal.inc"
require(common, [
    ("shared SERCOM adapter uses a bound deadline", r'mcu_hal_deadline_start'),
    ("SPI divider is a ceiling divider", r'P32_SERCOM_CLOCK_HZ\s*\+\s*denominator\s*-\s*1u'),
    ("SPI CS is restored at the common exit", r'(?s)done:.*?P32_SPI_CS_SET\(true\)'),
    ("SERCOM I2C address is an unshifted 7-bit input", r'address\s*<<\s*1u'),
    ("combined transfer issues repeated START by rewriting ADDR", r'Writing ADDR while the bus is owned issues the repeated START'),
    ("I2C arbitration lost is distinct", r'(?s)ARBLOST.*?MCU_HAL_ECOLLISION'),
    ("I2C NACK is distinct", r'(?s)RXNACK.*?MCU_HAL_ENACK'),
    ("I2C abort attempts STOP and reapplies profile", r'(?s)p32_i2c_abort.*?p32_i2c_stop.*?p32_i2c_apply_profile'),
    ("GPIO is target-hooked with an explicit fail-closed fallback", r'(?s)#ifndef P32_GPIO_BINDING_COUNT.*?#define P32_GPIO_BINDING_COUNT 0u.*?gpio_binding_count\s*=\s*P32_GPIO_BINDING_COUNT'),
    ("disabled reference WDT cannot report success", r'(?s)mcu_hal_wdt_kick.*?MCU_HAL_ESTATE'),
])
forbid(common, [
    ("no arbitrary spin timeout", r'10000u'),
    ("no unbounded empty polling loop", r'while\s*\([^)]*\)\s*;'),
])

for prefix, target, device in (
    ("jh", "pic32cm2532jh01048", "PIC32CM2532JH01048"),
    ("mc", "pic32cm1216mc00048", "PIC32CM1216MC00048"),
):
    board = f"targets/{target}/{prefix}_board.h"
    platform = f"targets/{target}/{prefix}_platform.c"
    hal = f"targets/{target}/{prefix}_hal.c"
    require(board, [
        (f"{prefix.upper()} exact device is fixed", re.escape(device)),
        (f"{prefix.upper()} uses 4 MHz SERCOM clock authority", r'SERCOM_CLOCK_HZ\s+UINT32_C\(4000000\)'),
        (f"{prefix.upper()} ADC channel 0 is explicit", r'ADC_CHANNEL\s+UINT8_C\(0\)'),
    ])
    require(platform, [
        (f"{prefix.upper()} SPI0 PA04/PA05/PA06 mux is fixed", r'(?s)MUX_PA04D_SERCOM0_PAD0.*?MUX_PA05D_SERCOM0_PAD1.*?MUX_PA06D_SERCOM0_PAD2'),
        (f"{prefix.upper()} CS PA15 is high before output", r'(?s)PORT_OUTSET\s*=\s*UINT32_C\(1\)\s*<<\s*15u.*?PORT_DIRSET'),
        (f"{prefix.upper()} I2C1 PA16/PA17 mux is fixed", r'(?s)MUX_PA16C_SERCOM1_PAD0.*?MUX_PA17C_SERCOM1_PAD1'),
        (f"{prefix.upper()} ADC0 AIN0 PA02 mux is fixed", r'MUX_PA02B_ADC0_AIN0'),
    ])
    require(hal, [
        (f"{prefix.upper()} uses the shared SERCOM contract", r'pic32cm_sercom_hal\.inc'),
        (f"{prefix.upper()} uses the shared standard ADC contract", r'pic32cm_standard_adc\.inc'),
        (f"{prefix.upper()} declares target ADC reference authority", r'P32_ADC_REFERENCE'),
    ])


require("targets/pic32cm1216mc00048/mc_board.h", [
    ("MC status GPIO is explicitly bound", r'PIC32CM_MC_GPIO_STATUS'),
    ("MC TCC0 PWM clock is explicit", r'PIC32CM_MC_PWM_CLOCK_HZ'),
])
require("targets/pic32cm1216mc00048/mc_platform.c", [
    ("MC status GPIO is initialized", r'PIC32CM_MC_GPIO_STATUS'),
    ("MC PWM route uses PA08 TCC0 WO0", r'(?s)MUX_PA08E_TCC0_WO0.*?TCC0'),
])
require("targets/pic32cm1216mc00048/mc_hal.c", [
    ("MC enables one GPIO binding", r'P32_GPIO_BINDING_COUNT\s+1u'),
    ("MC enables one PWM instance", r'P32_PWM_COUNT\s+1u'),
    ("MC uses the shared TCC PWM contract", r'pic32cm_tcc_pwm\.inc'),
])

require("targets/pic32cm_common/pic32cm_standard_adc.inc", [
    ("JH/MC ADC uses VDD/2 internal reference authority", r'ADC_REFCTRL_REFSEL_INTVCC2'),
    ("JH/MC ADC is 12-bit", r'ADC_CTRLC_RESSEL_12BIT'),
    ("JH/MC ADC uses AIN0", r'ADC_INPUTCTRL_MUXPOS_AIN0'),
    ("JH/MC ADC conversion is deadline bounded", r'(?s)ADC_INTFLAG_RESRDY_Msk.*?p32_adc_deadline_poll'),
])

require("targets/pic32cm5112gc00064/gc_board.h", [
    ("GC exact device is fixed", r'PIC32CM5112GC00064'),
    ("GC 48 MHz clock authority is explicit", r'SERCOM_CLOCK_HZ\s+UINT32_C\(48000000\)'),
    ("GC ADC channel 4 is explicit", r'ADC_CHANNEL\s+UINT8_C\(4\)'),
])
require("targets/pic32cm5112gc00064/gc_platform.c", [
    ("GC DFLL readiness is fail-closed", r'(?s)DFLLRDY.*?MCU_HAL_EBUSY'),
    ("GC DFLL failure is an I/O error", r'(?s)DFLLFAIL.*?MCU_HAL_EIO'),
    ("GC GCLK0 is switched to DFLL48M", r'GCLK_GENCTRL_SRC_DFLL48M'),
    ("GC SPI4 PA03/PA04/PA05 mux is fixed", r'(?s)MUX_PA03D_SERCOM4_PAD0.*?MUX_PA04D_SERCOM4_PAD1.*?MUX_PA05D_SERCOM4_PAD2'),
    ("GC CS PB07 is high before output", r'(?s)GROUP\[1\].*?PORT_OUTSET.*?7u.*?PORT_DIRSET'),
    ("GC I2C5 PB03/PB04 mux is fixed", r'(?s)MUX_PB03D_SERCOM5_PAD0.*?MUX_PB04D_SERCOM5_PAD1'),
    ("GC ADC AIN4 PA07 mux is fixed", r'MUX_PA07B_ADC_ADC0_AIN4'),
])
require("targets/pic32cm5112gc00064/gc_hal.c", [
    ("GC uses shared SERCOM contract", r'pic32cm_sercom_hal\.inc'),
    ("GC ADC is 12-bit", r'ADC_CORCTRL_SELRES_12_BITS'),
    ("GC ADC reference is AVDD/AVSS", r'ADC_CTRLD_VREFSEL_AVDD_AVSS'),
    ("GC ADC uses channel 4 global software trigger", r'ADC_CHNCFG4_TRGSRC4_GLOBAL_SOFTWARE_TRIGGER'),
    ("GC ADC readiness is deadline bounded", r'(?s)ADC_INTFLAG_CHRDY.*?p32_deadline_poll'),
])
require("tests/pic32cm_mock/test_pic32cm.c", [
    ("PIC32CM shared behavior harness exists", r'PIC32CM shared behavioral tests: PASS'),
    ("SPI timeout is tested", r'MCU_HAL_ETIMEOUT'),
    ("I2C repeated START sequence is tested", r'p32_mock_events\[2\]\s*==\s*\(0x100u\s*\|\s*0xA1u\)'),
    ("I2C collision is tested", r'MCU_HAL_ECOLLISION'),
    ("ADC and disabled WDT are tested", r'(?s)mcu_hal_wdt_kick.*mcu_hal_adc_read_raw'),
])

failed = [entry for entry in checks if not entry[2]]
for path, description, ok in checks:
    print(("PASS" if ok else "FAIL"), path, "-", description)
if failed:
    print(f"PIC32CM semantic verifier: FAIL ({len(failed)} failures / {len(checks)} checks)")
    sys.exit(1)
print(f"PIC32CM semantic verifier: PASS ({len(checks)} checks)")
