#!/usr/bin/env python3
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
checks = []


def require(path, patterns):
    text = (ROOT / path).read_text(encoding='utf-8')
    for description, pattern in patterns:
        checks.append((str(path), description, re.search(pattern, text, re.M) is not None))


def forbid(path, patterns):
    text = (ROOT / path).read_text(encoding='utf-8')
    for description, pattern in patterns:
        checks.append((str(path), description, re.search(pattern, text, re.M) is None))


require(Path('targets/dspic33ck256mp508/ck_board.h'), [
    ('FRC/FCY reference is explicit', r'CK_FCY_HZ\s+UINT32_C\(4000000\)'),
    ('software CS is RD2', r'CK_SPI_CS_MASK\s+UINT16_C\(0x0004\)'),
    ('SPI PPS profile is explicit', r'CK_SPI1_SCK_RP\s+UINT16_C\(72\)'),
])
require(Path('targets/dspic33ck256mp508/ck_platform.c'), [
    ('safe CS level precedes direction', r'(?s)LATD\s*\|=.*?TRISD\s*&='),
    ('PPS unlock and lock are explicit', r'(?s)__builtin_write_RPCON\(UINT16_C\(0x0000\)\).*?__builtin_write_RPCON\(UINT16_C\(0x0800\)\)'),
    ('official RD6/RD7/RD8 SPI mapping', r'(?s)SCK1R.*?SDI1R.*?RP72R.*?RP70R'),
])
require(Path('targets/dspic33ck256mp508/ck_hal.c'), [
    ('deadline source gates synchronous drivers', r'mcu_hal_deadline_start'),
    ('SPI ceiling divider', r'CK_FCY_HZ\s*\+\s*denominator\s*-\s*1u'),
    ('LSB-first is rejected rather than emulated silently', r'bit_order\s*!=\s*MCU_HAL_SPI_MSB_FIRST'),
    ('SPI timeout restores CS', r'(?s)done:.*?LATD\s*\|=\s*CK_SPI_CS_MASK'),
    ('I2C 100 kHz profile', r'(?s)100000.*?39'),
    ('I2C 400 kHz profile', r'(?s)400000.*?9'),
    ('I2C repeated START uses RSEN', r'I2C1CONLbits\.RSEN\s*=\s*1u'),
    ('I2C STOP uses PEN', r'I2C1CONLbits\.PEN\s*=\s*1u'),
    ('I2C collision is distinguishable', r'(?s)BCL.*?IWCOL.*?MCU_HAL_ECOLLISION'),
    ('ADC is integer 12-bit', r'ADCON1H\s*=\s*UINT16_C\(0x0060\)'),
    ('ADC uses a bounded power-ready wait', r'(?s)C0PWR.*?C0RDY.*?ck_deadline_poll'),
    ('disabled software WDT kick returns state error', r'(?s)WDTCONLbits\.ON\s*==\s*0u.*?MCU_HAL_ESTATE'),
    ('WDT clear key is used', r'WDTCONH\s*=\s*CK_WDT_CLEAR_KEY'),
])
forbid(Path('targets/dspic33ck256mp508/ck_hal.c'), [
    ('no arbitrary timeout spin multiplier', r'10000u'),
    ('no unbounded polling loop', r'while\s*\([^)]*\)\s*;'),
])
require(Path('targets/dspic33ck256mp508/ck_config_bits.c'), [
    ('FRC reset clock configured', r'FNOSC\s*=\s*FRC'),
    ('primary oscillator disabled', r'POSCMD\s*=\s*NONE'),
    ('WDT is software controlled', r'FWDTEN\s*=\s*ON_SW'),
    ('I2C1 primary fixed pins selected', r'ALTI2C1\s*=\s*OFF'),
])
require(Path('tests/ck_mock/test_ck.c'), [
    ('target behavior harness exists', r'CK mock behavioral tests: PASS'),
    ('SPI timeout is tested', r'MCU_HAL_ETIMEOUT'),
    ('I2C repeated-start sequence is tested', r'ck_mock_i2c_events\[3\]\s*==\s*3u'),
    ('I2C collision recovery is tested', r'MCU_HAL_ECOLLISION'),
    ('WDT disabled and enabled paths are tested', r'WDTCONLbits\.ON\s*=\s*1u'),
])

failed = [entry for entry in checks if not entry[2]]
for path, description, ok in checks:
    print(('PASS' if ok else 'FAIL'), path, '-', description)
if failed:
    print(f'CK semantic verifier: FAIL ({len(failed)} failures / {len(checks)} checks)')
    sys.exit(1)
print(f'CK semantic verifier: PASS ({len(checks)} checks)')
