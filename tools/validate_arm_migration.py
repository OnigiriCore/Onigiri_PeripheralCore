#!/usr/bin/env python3
"""Validate the machine-readable ARM migration profile and source surface."""

from __future__ import annotations

import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
PROFILE = ROOT / "authority/arm-migration-profile.json"


def require_file(path: str) -> str:
    source = ROOT / path
    if not source.is_file():
        raise AssertionError(f"missing required file: {path}")
    return source.read_text(encoding="utf-8")


def require_symbol(text: str, symbol: str, path: str) -> None:
    if re.search(rf"\b{re.escape(symbol)}\b", text) is None:
        raise AssertionError(f"{symbol} missing from {path}")


def main() -> int:
    profile = json.loads(PROFILE.read_text(encoding="utf-8"))
    if not (profile["schema_version"] == 1):
        raise AssertionError('authority condition failed: profile["schema_version"] == 1')
    if not (profile["status"] == "static-ready-hil-not-run"):
        raise AssertionError('authority condition failed: profile["status"] == "static-ready-hil-not-run"')
    if not (profile["target_labels"] == ["q35", "ck", "ak", "jh", "mc", "gc"]):
        raise AssertionError('authority condition failed: profile["target_labels"] == ["q35", "ck", "ak", "jh", "mc", "gc"]')
    if not (profile["verification"]["evaluation_board_hil"] == "not-run"):
        raise AssertionError('authority condition failed: profile["verification"]["evaluation_board_hil"] == "not-run"')

    cmsis_header = require_file("compat/cmsis-driver/include/mcu_hal_cmsis_driver.h")
    cmsis_source = require_file("compat/cmsis-driver/src/mcu_hal_cmsis_driver.c")
    stm32_header = require_file("compat/stm32-hal/include/stm32_hal_compat.h")
    stm32_source = require_file("compat/stm32-hal/src/stm32_hal_compat.c")

    for symbol in profile["cmsis_driver"]["instances"]:
        require_symbol(cmsis_source, symbol, "mcu_hal_cmsis_driver.c")
    require_symbol(cmsis_header, "MCU_HAL_CMSIS_SYNCHRONOUS_PROFILE", "mcu_hal_cmsis_driver.h")

    for symbol in profile["stm32_hal"]["supported_functions"]:
        require_symbol(stm32_header, symbol, "stm32_hal_compat.h")
    require_symbol(stm32_source, "MCU_HAL_SPI_CS_EXTERNAL", "stm32_hal_compat.c")
    require_symbol(stm32_source, "mcu_hal_stm32_i2c_bind", "stm32_hal_compat.c")

    for source_name, source_text in (
        ("mcu_hal_cmsis_driver.c", cmsis_source),
        ("stm32_hal_compat.c", stm32_source),
    ):
        for forbidden in ("<xc.h>", "SERCOM_REGS", "SPI1CON", "I2C1CON"):
            if forbidden in source_text:
                raise AssertionError(
                    f"compatibility layer bypasses native HAL in {source_name}: {forbidden}"
                )
        require_symbol(source_text, "mcu_hal_spi_transfer", source_name)
        require_symbol(source_text, "mcu_hal_i2c_transfer", source_name)

    for header in profile["stm32_hal"]["umbrella_headers"]:
        require_file(f"compat/stm32-hal/include/{header}")

    for family in ("f4", "g4", "h7", "l4"):
        for module in ("def", "gpio", "spi", "i2c", "adc", "tim", "iwdg"):
            require_file(
                f"compat/stm32-hal/include/stm32{family}xx_hal_{module}.h"
            )

    for path in (
        "tests/compat/test_cmsis_driver.c",
        "tests/compat/test_stm32_hal.c",
        "tests/compat/test_cmsis_header_aliases.c",
        "tests/compat/test_stm32_header_aliases.c",
        "examples/migration/cmsis_driver_example.c",
        "examples/migration/stm32_blocking_example.c",
        "docs/migration/ARM_MIGRATION.md",
        "docs/migration/CMSIS_DRIVER_PROFILE.md",
        "docs/migration/STM32_HAL_PROFILE.md",
        "docs/migration/ARM_MIGRATION_HIL_PLAN.md",
        "compat/cmsis-driver/NOTICE.md",
        "compat/stm32-hal/NOTICE.md",
    ):
        require_file(path)

    print("ARM migration profile: PASS")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (AssertionError, KeyError, json.JSONDecodeError) as exc:
        print(f"ARM migration profile: FAIL: {exc}", file=sys.stderr)
        raise SystemExit(1)
