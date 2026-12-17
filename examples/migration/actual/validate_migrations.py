#!/usr/bin/env python3
"""Validate Migration Accelerator predictions against real STM32-to-Microchip ports.

This validator separates three authorities:
1. the original API-surface fixture prediction,
2. the corrected full-firmware assessment,
3. exact Microchip vendor compile/link evidence.

Physical HIL and performance equivalence remain separate and open.
"""
from __future__ import annotations

import argparse
import hashlib
import importlib.util
import json
import os
import pathlib
import sys
from typing import Any

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parents[2]
TOOL = REPO / "tools" / "migration_accelerator.py"
FIXED_EPOCH = "1787356800"

CASES: tuple[dict[str, str], ...] = (
    {
        "id": "f446-mc",
        "source_device": "STM32F446RET6",
        "source_fixture": "stm32f446ret6-blocking-control",
        "target": "mc",
        "target_device": "PIC32CM1216MC00048",
        "actual_port": "stm32f446ret6-to-pic32cm1216mc00048",
        "original_surface_prediction": "AUTO",
        "corrected_full_project_prediction": "NEEDS_ADAPTATION",
        "original_prediction_verdict": "UNDERSTATED_PLATFORM_AND_WATCHDOG_ADAPTATION",
    },
    {
        "id": "l476-mc",
        "source_device": "STM32L476RGT6",
        "source_fixture": "stm32l476rgt6-interrupt-sensor",
        "target": "mc",
        "target_device": "PIC32CM1216MC00048",
        "actual_port": "stm32l476rgt6-to-pic32cm1216mc00048",
        "original_surface_prediction": "AUTO_WITH_SERVICE",
        "corrected_full_project_prediction": "NEEDS_ADAPTATION",
        "original_prediction_verdict": "UNDERSTATED_CLOCK_IRQ_FILTER_CALIBRATION_AND_WATCHDOG_WORK",
    },
    {
        "id": "g474-ck",
        "source_device": "STM32G474RET6",
        "source_fixture": "stm32g474ret6-motor-control",
        "target": "ck",
        "target_device": "33CK256MP508",
        "actual_port": "stm32g474ret6-to-dspic33ck256mp508",
        "original_surface_prediction": "NEEDS_ADAPTATION",
        "corrected_full_project_prediction": "NEEDS_ADAPTATION",
        "original_prediction_verdict": "CLASSIFICATION_CORRECT_DMA_AND_COMPLEMENTARY_PWM_GAPS_CONFIRMED",
    },
)


def load_tool():
    spec = importlib.util.spec_from_file_location("migration_accelerator_actual", TOOL)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"cannot load {TOOL}")
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    return module


def dump(value: Any, path: pathlib.Path) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(value, indent=2, sort_keys=True) + "\n", encoding="utf-8", newline="\n")


def validate_build(case: dict[str, str], require_build: bool) -> dict[str, Any]:
    evidence_path = REPO / "build" / "actual-migrations" / case["actual_port"] / "migration-evidence.json"
    if not evidence_path.is_file():
        if require_build:
            raise AssertionError(f"missing vendor migration evidence: {evidence_path}")
        return {"state": "NOT_RUN", "evidence": None}
    evidence = json.loads(evidence_path.read_text(encoding="utf-8"))
    migration = evidence.get("migration", {})
    if not (evidence.get("gate") == "ACTUAL_MIGRATION_VENDOR_STATIC"):
        raise AssertionError('authority condition failed: evidence.get("gate") == "ACTUAL_MIGRATION_VENDOR_STATIC"')
    if not (migration.get("source_device") == case["source_device"]):
        raise AssertionError('authority condition failed: migration.get("source_device") == case["source_device"]')
    if not (migration.get("target_device") == case["target_device"]):
        raise AssertionError('authority condition failed: migration.get("target_device") == case["target_device"]')
    if not (migration.get("application_compile_link") == "passed"):
        raise AssertionError('authority condition failed: migration.get("application_compile_link") == "passed"')
    if not (migration.get("board_hil") == "not_run"):
        raise AssertionError('authority condition failed: migration.get("board_hil") == "not_run"')
    if not (migration.get("performance_equivalence") == "not_assessed_requires_fae"):
        raise AssertionError('authority condition failed: migration.get("performance_equivalence") == "not_assessed_requires_fae"')
    if evidence.get("target") != case["target_device"]:
        raise AssertionError("build target identity mismatch")
    for section in ("artifacts", "source_inventory"):
        entries = evidence.get(section)
        if not isinstance(entries, list) or not entries:
            raise AssertionError(f"missing {section} evidence")
        seen = set()
        for entry in entries:
            relative = pathlib.PurePosixPath(entry["path"])
            path = (REPO / relative).resolve()
            if relative.is_absolute() or ".." in relative.parts or not path.is_relative_to(REPO.resolve()):
                raise AssertionError("evidence path escapes repository")
            if str(relative) in seen:
                raise AssertionError("duplicate evidence path")
            seen.add(str(relative))
            if not path.is_file() or path.stat().st_size != entry["size"]:
                raise AssertionError(f"missing/changed {section}: {relative}")
            if hashlib.sha256(path.read_bytes()).hexdigest() != entry["sha256"]:
                raise AssertionError(f"stale {section}: {relative}")
        if section == "artifacts" and not {".elf", ".hex"}.issubset({pathlib.Path(e["path"]).suffix for e in entries}):
            raise AssertionError("ELF and HEX must both be evidenced")
        if section == "source_inventory":
            app = f"examples/migration/actual/{case['actual_port']}/main.c"
            if app not in seen:
                raise AssertionError("actual application absent from source evidence")
    return {"state": "PASS", "evidence": evidence_path.relative_to(REPO).as_posix()}


def validate(require_build: bool) -> dict[str, Any]:
    os.environ["SOURCE_DATE_EPOCH"] = FIXED_EPOCH
    tool = load_tool()
    results: list[dict[str, Any]] = []
    for case in CASES:
        fixture = REPO / "examples" / "migration" / "stm32-representative" / case["source_fixture"]
        assessment = tool.assess_project(
            fixture / "firmware",
            requirements_path=fixture / "requirements.json",
            include_paths=False,
        )
        observed = assessment["migration"]["overall_classification"]
        top = assessment["migration"]["target_rankings"][0]
        if not (observed == case["corrected_full_project_prediction"]):
            raise AssertionError((case["id"], observed))
        if not (top["target"] == case["target"]):
            raise AssertionError((case["id"], top["target"]))
        build = validate_build(case, require_build)
        port_result_path = HERE / case["actual_port"] / "migration-result.json"
        port_result = json.loads(port_result_path.read_text(encoding="utf-8"))
        if not (port_result["source_device"] == case["source_device"]):
            raise AssertionError('authority condition failed: port_result["source_device"] == case["source_device"]')
        if not (port_result["target_device"] in ({case["target_device"], "dsPIC33CK256MP508"} if case["id"] == "g474-ck" else {case["target_device"]})):
            raise AssertionError('authority condition failed: port_result["target_device"] in {case["target_device"], "dsPIC33CK256MP508"}')
        if not (port_result["board_hil"] == "NOT_RUN"):
            raise AssertionError('authority condition failed: port_result["board_hil"] == "NOT_RUN"')
        results.append({
            **case,
            "accelerator_version": assessment["tool"]["version"],
            "observed_full_project_prediction": observed,
            "top_target": top["target"],
            "top_target_device": top["device"],
            "top_target_status": top["status"],
            "top_target_static_fit_score": top["static_fit_score"],
            "classification_counts": assessment["migration"]["classification_counts"],
            "actual_vendor_compile_link": build["state"],
            "vendor_evidence": build["evidence"],
            "board_hil": "NOT_RUN",
            "performance_equivalence": "NOT_ASSESSED_REQUIRES_FAE",
        })
    return {
        "schema_version": 1,
        "accelerator_version": tool.TOOL_VERSION,
        "validation_scope": "ACTUAL_STM32_TO_MICROCHIP_VENDOR_STATIC_MIGRATION",
        "cases": results,
        "overall": "PASS" if all(item["actual_vendor_compile_link"] == "PASS" for item in results) else "PREDICTION_PASS_VENDOR_BUILD_NOT_RUN",
        "board_hil": "NOT_RUN",
        "performance_equivalence": "NOT_ASSESSED_REQUIRES_FAE",
    }


def markdown(value: dict[str, Any]) -> str:
    lines = [
        "# Actual Migration Accelerator Validation",
        "",
        "| Source | Original surface prediction | Corrected full-project prediction | Top target | Vendor build | Verdict |",
        "|---|---|---|---|---|---|",
    ]
    for item in value["cases"]:
        lines.append(
            f"| {item['source_device']} | `{item['original_surface_prediction']}` | "
            f"`{item['observed_full_project_prediction']}` | {item['top_target_device']} | "
            f"`{item['actual_vendor_compile_link']}` | `{item['original_prediction_verdict']}` |"
        )
    lines.extend([
        "",
        "The original representative fixtures were API-surface trials, not complete-project",
        "migration predictions. The current accelerator scans clock/MSP/NVIC/IRQ/DMA glue and",
        "treats STM32 watchdog policy as target adaptation.",
        "",
        "Board HIL remains `NOT_RUN`; performance equivalence remains",
        "`NOT_ASSESSED_REQUIRES_FAE`.",
        "",
    ])
    return "\n".join(lines)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--require-build", action="store_true")
    parser.add_argument("--write", action="store_true")
    args = parser.parse_args()
    value = validate(args.require_build)
    if args.write:
        dump(value, HERE / "validation-summary.json")
        (HERE / "validation-summary.md").write_text(markdown(value), encoding="utf-8", newline="\n")
    print(json.dumps(value, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
