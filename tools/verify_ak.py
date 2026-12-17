#!/usr/bin/env python3
"""Semantic/static verifier for the exact dsPIC33AK128MC105 adapter."""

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


require("targets/dspic33ak128mc105/ak_board.h", [
    ("exact device is fixed", r'dsPIC33AK128MC105'),
    ("FRC/FCY authority is explicit", r'AK_FCY_HZ\s+UINT32_C\(4000000\)'),
    ("SPI CS token is explicit", r'AK_SPI_CS\s+\(\(mcu_hal_gpio_t\)'),
    ("ADC1 AN0 is bound to RA2", r'AK_ADC1_AN0_MASK\s+UINT32_C\(0x0004\)'),
])
require("targets/dspic33ak128mc105/ak_platform.c", [
    ("software CS is high before output direction", r'(?s)LATD\s*\|=.*?TRISD\s*&='),
    ("PPS lock is controlled with the dsPIC33A IOLOCK bit", r'(?s)RPCONbits\.IOLOCK\s*=\s*0u.*?RPCONbits\.IOLOCK\s*=\s*1u'),
    ("SPI PPS input routing is explicit", r'(?s)RPINR10bits\.SDI1R.*?RPINR10bits\.SCK1R'),
    ("SPI PPS output routing is explicit", r'(?s)RPOR12bits\.RP49R.*?RPOR12bits\.RP50R'),
    ("ADC1 AN0 analog state is explicit", r'ANSELA\s*\|=\s*AK_ADC1_AN0_MASK'),
])
require("targets/dspic33ak128mc105/ak_hal.c", [
    ("whole-operation deadline is used", r'mcu_hal_deadline_start'),
    ("SPI divider is a ceiling divider", r'AK_FCY_HZ\s*\+\s*denominator\s*-\s*1u'),
    ("unsupported LSB-first is explicit", r'bit_order\s*!=\s*MCU_HAL_SPI_MSB_FIRST'),
    ("SPI CS is restored on all transfer exits", r'(?s)done:.*?ak_hal_spi_cs_set\(true\)'),
    ("I2C only claims proven 100 kHz profile", r'frequency_hz\s*!=\s*UINT32_C\(100000\)'),
    ("I2C exact BRG values are explicit", r'(?s)I2C1LBRG\s*=\s*UINT32_C\(16\).*?I2C1HBRG\s*=\s*UINT32_C\(16\)'),
    ("I2C repeated START uses RSEN", r'I2C1CON1bits\.RSEN\s*=\s*1u'),
    ("I2C STOP uses PEN", r'I2C1CON1bits\.PEN\s*=\s*1u'),
    ("I2C collision remains distinguishable", r'(?s)BCL.*?IWCOL.*?MCU_HAL_ECOLLISION'),
    ("ADC1 software trigger is explicit", r'AD1SWTRGbits\.CH0TRG\s*=\s*1u'),
    ("ADC1 readiness is deadline bounded", r'(?s)AD1STATbits\.CH0RDY.*?ak_deadline_poll'),
    ("disabled WDT returns state error", r'(?s)WDTCONbits\.ON\s*==\s*0u.*?MCU_HAL_ESTATE'),
    ("WDT is serviced with the target builtin", r'__builtin_clrwdt\(\)'),
])
forbid("targets/dspic33ak128mc105/ak_platform.c", [
    ("Port D is digital-only and does not invent ANSELD", r'ANSELD'),
])
forbid("targets/dspic33ak128mc105/ak_hal.c", [
    ("no arbitrary spin timeout", r'10000u'),
    ("no unbounded empty polling loop", r'while\s*\([^)]*\)\s*;'),
])
require("targets/dspic33ak128mc105/ak_config_bits.c", [
    ("primary I2C1 pins are selected", r'ALTI2C1\s*=\s*OFF'),
    ("watchdog is software controlled", r'WDTEN\s*=\s*SW'),
    ("JTAG is disabled", r'JTAGEN\s*=\s*OFF'),
])
require("tests/ak_mock/test_ak.c", [
    ("AK target behavior harness exists", r'AK mock behavioral tests: PASS'),
    ("SPI timeout is tested", r'MCU_HAL_ETIMEOUT'),
    ("I2C repeated START is tested", r'ak_mock_events\[3\]\s*==\s*3u'),
    ("I2C collision is tested", r'MCU_HAL_ECOLLISION'),
    ("ADC and WDT paths are tested", r'(?s)mcu_hal_adc_read_raw.*mcu_hal_wdt_kick'),
])

failed = [entry for entry in checks if not entry[2]]
for path, description, ok in checks:
    print(("PASS" if ok else "FAIL"), path, "-", description)
if failed:
    print(f"AK semantic verifier: FAIL ({len(failed)} failures / {len(checks)} checks)")
    sys.exit(1)
print(f"AK semantic verifier: PASS ({len(checks)} checks)")
