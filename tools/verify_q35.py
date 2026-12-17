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


require(Path('targets/pic18f56q35/q35_board.h'), [
    ('Q35 SPI1 SCK PPS selector', r'Q35_SPI1_SCK_PPS\s+0x1Au'),
    ('Q35 SPI1 SDO PPS selector', r'Q35_SPI1_SDO_PPS\s+0x1Bu'),
    ('Q35 I2C1 SCL PPS selector', r'Q35_I2C1_SCL_PPS\s+0x1Du'),
    ('Q35 I2C1 SDA PPS selector', r'Q35_I2C1_SDA_PPS\s+0x1Eu'),
])
require(Path('targets/pic18f56q35/q35_platform.c'), [
    ('PPS one-way conflict is rejected', r'(?s)PPSLOCKbits\.PPSLOCKED\s*!=\s*0u.*?return\s+MCU_HAL_ESTATE'),
    ('PPS lock sequence uses 0x55/0xAA', r'PPSLOCK\s*=\s*0x55u;\s*PPSLOCK\s*=\s*0xAAu;'),
    ('SPI and I2C use disjoint pins', r'(?s)RC2PPS.*?RC6PPS.*?RC3PPS.*?RC4PPS'),
    ('I2C pins are open drain', r'ODCONC\s*\|=\s*Q35_I2C_MASK'),
])
require(Path('targets/pic18f56q35/q35_hal.c'), [
    ('uses XC8 device header', r'#include\s*<xc\.h>'),
    ('deadline source gates synchronous drivers', r'mcu_hal_deadline_start'),
    ('SPI ceiling divider', r'Q35_FOSC_HZ\s*\+\s*denominator\s*-\s*1u'),
    ('SPI CS deasserts on timeout path', r'LATA\s*\|=.*1u\s*<<\s*5'),
    ('I2C 100 kHz profile', r'(?s)100000UL.*?159u'),
    ('I2C 400 kHz profile', r'(?s)400000UL.*?39u'),
    ('I2C 1 MHz profile', r'(?s)1000000UL.*?3u'),
    ('I2C FME is programmed', r'I2C1CON3\s*=\s*\(uint8_t\)\(fme\s*<<\s*2\)'),
    ('I2C repeated-start enable', r'I2C1CON0bits\.RSEN\s*=\s*restart_pending'),
    ('I2C collision is distinguishable', r'(?s)BCLIF.*?MCU_HAL_ECOLLISION'),
    ('I2C abort requests STOP through S clear', r'(?s)q35_i2c_abort.*?I2C1CON0bits\.RSEN\s*=\s*0u;.*?I2C1CON0bits\.S\s*=\s*0u;'),
    ('ADC VDD reference is explicit', r'ADREF\s*=\s*0x00u'),
    ('disabled WDT kick returns state error', r'#else\s*return\s+MCU_HAL_ESTATE'),
])
forbid(Path('targets/pic18f56q35/q35_hal.c'), [
    ('no arbitrary timeout spin multiplier', r'10000u'),
    ('no false unconditional WDT success', r'mcu_hal_wdt_kick\s*\([^)]*\)\s*\{\s*CLRWDT\(\);\s*return\s+MCU_HAL_OK'),
])
require(Path('targets/pic18f56q35/q35_config_bits.c'), [
    ('64 MHz reset oscillator configured', r'RSTOSC\s*=\s*HFINTOSC_64MHZ'),
    ('PPS one-way lock configured', r'PPS1WAY\s*=\s*ON'),
    ('WWDT disabled in reference image', r'WDTE\s*=\s*OFF'),
])
require(Path('include/mcu_hal/i2c.h'), [
    ('7-bit unshifted address contract', r'Unshifted 7-bit address'),
    ('repeated START contract', r'repeated START'),
])
require(Path('include/mcu_hal/time.h'), [
    ('wrap-safe subtraction', r'now\s*-\s*then'),
    ('half-range timeout bound', r'MCU_HAL_TIME_MAX_TIMEOUT_TICKS'),
    ('bindable monotonic source', r'mcu_hal_time_bind'),
])
require(Path('tests/q35_mock/test_q35.c'), [
    ('target behavior harness exists', r'Q35 mock behavioral tests: PASS'),
    ('SPI timeout restores CS', r'MCU_HAL_ETIMEOUT'),
    ('I2C collision recovery is tested', r'MCU_HAL_ECOLLISION'),
    ('WDT disabled behavior is tested', r'mcu_hal_wdt_kick\(\)\s*==\s*MCU_HAL_ESTATE'),
])

failed = [entry for entry in checks if not entry[2]]
for path, description, ok in checks:
    print(('PASS' if ok else 'FAIL'), path, '-', description)
if failed:
    print(f'Q35 semantic verifier: FAIL ({len(failed)} failures / {len(checks)} checks)')
    sys.exit(1)
print(f'Q35 semantic verifier: PASS ({len(checks)} checks)')
