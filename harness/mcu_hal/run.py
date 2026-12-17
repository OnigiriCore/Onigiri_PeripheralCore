#!/usr/bin/env python3
"""Deterministic, read-mostly MCU HAL verification harness.

The harness may write only under harness/reports and harness/failures. It never
edits source files, changes Git state, installs tools, or performs network I/O.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import pathlib
import re
import subprocess
import sys
import time
from dataclasses import asdict, dataclass
from datetime import datetime, timezone
from typing import Sequence

ROOT = pathlib.Path(__file__).resolve().parents[2]
REPORT_DIR = ROOT / "harness" / "reports"
FAILURE_DIR = ROOT / "harness" / "failures"
TARGETS = ("q35", "ck", "ak", "jh", "mc", "gc")


@dataclass(frozen=True)
class StepResult:
    name: str
    command: list[str]
    returncode: int
    duration_ms: int
    output_sha256: str
    output_tail: list[str]


def utc_stamp() -> str:
    return datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")


def normalize(text: str) -> str:
    rendered = text.replace(str(ROOT), "<ROOT>").replace("\\", "/")
    rendered = re.sub(r"\b0x[0-9a-fA-F]+\b", "<HEX>", rendered)
    rendered = re.sub(r"\b\d{4}-\d{2}-\d{2}[T ][0-9:.+\-Z]+\b", "<TIME>", rendered)
    rendered = re.sub(r"\bpid[=: ]+\d+\b", "pid=<PID>", rendered, flags=re.IGNORECASE)
    return rendered


def fingerprint(step: StepResult) -> str:
    material = {
        "command": step.command,
        "returncode": step.returncode,
        "tail": [normalize(line) for line in step.output_tail[-40:]],
    }
    encoded = json.dumps(material, sort_keys=True, separators=(",", ":")).encode()
    return hashlib.sha256(encoded).hexdigest()[:24]


def run_step(name: str, command: Sequence[str]) -> StepResult:
    env = os.environ.copy()
    env.update({
        "PYTHONDONTWRITEBYTECODE": "1",
        "PYTHONHASHSEED": "0",
        "LC_ALL": env.get("LC_ALL", "C.UTF-8"),
    })
    started = time.monotonic_ns()
    completed = subprocess.run(
        list(command),
        cwd=ROOT,
        env=env,
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        check=False,
    )
    elapsed_ms = (time.monotonic_ns() - started) // 1_000_000
    output = completed.stdout or ""
    return StepResult(
        name=name,
        command=list(command),
        returncode=completed.returncode,
        duration_ms=int(elapsed_ms),
        output_sha256=hashlib.sha256(output.encode("utf-8", "replace")).hexdigest(),
        output_tail=output.splitlines()[-120:],
    )


def build_steps(mode: str, target: str | None) -> list[tuple[str, list[str]]]:
    python = sys.executable
    if mode == "quick":
        return [
            ("host-contracts", [python, "tools/mcu.py", "host"]),
            ("arm-compat", [python, "tools/mcu.py", "arm-compat"]),
            ("arm-profile", [python, "tools/validate_arm_migration.py"]),
            ("pwm-contract", [python, "tools/run_pwm_contract.py"]),
            ("board-profiles", [python, "tools/validate_board_profiles.py"]),
        ]
    if mode == "migration":
        return [
            ("arm-compat", [python, "tools/mcu.py", "arm-compat"]),
            ("arm-profile", [python, "tools/validate_arm_migration.py"]),
            ("all-static-smoke", [python, "tools/mcu.py", "smoke"]),
        ]
    if mode == "smoke":
        return [
            ("all-static-smoke", [python, "tools/mcu.py", "smoke"]),
            ("pwm-contract", [python, "tools/run_pwm_contract.py"]),
            ("board-profiles", [python, "tools/validate_board_profiles.py"]),
        ]
    if mode == "gate":
        if target not in TARGETS:
            raise ValueError("gate mode requires one exact target label")
        return [
            (f"static-gate-{target}", [python, "tools/mcu.py", "gate", target]),
            ("pwm-contract", [python, "tools/run_pwm_contract.py"]),
            ("board-profiles", [python, "tools/validate_board_profiles.py"]),
        ]
    raise ValueError(f"unknown mode: {mode}")


def emit_failure(run_id: str, step: StepResult) -> pathlib.Path:
    FAILURE_DIR.mkdir(parents=True, exist_ok=True)
    failure_id = fingerprint(step)
    path = FAILURE_DIR / f"{failure_id}-{run_id}.json"
    payload = {
        "schema_version": 1,
        "failure_id": failure_id,
        "run_id": run_id,
        "actor": "harness/mcu_hal/run.py",
        "object": step.name,
        "action": "verify",
        "mutation_permitted": False,
        "command": step.command,
        "returncode": step.returncode,
        "output_sha256": step.output_sha256,
        "output_tail": [normalize(line) for line in step.output_tail],
        "promotion_requires_human_review": True,
    }
    path.write_text(json.dumps(payload, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    return path


def execute(mode: str, target: str | None) -> int:
    run_id = utc_stamp()
    results: list[StepResult] = []
    failure_paths: list[str] = []
    for name, command in build_steps(mode, target):
        result = run_step(name, command)
        results.append(result)
        if result.returncode != 0:
            failure_paths.append(emit_failure(run_id, result).relative_to(ROOT).as_posix())
            break

    REPORT_DIR.mkdir(parents=True, exist_ok=True)
    report = {
        "schema_version": 1,
        "run_id": run_id,
        "mode": mode,
        "target": target,
        "root": str(ROOT),
        "source_mutation_permitted": False,
        "network_permitted": False,
        "git_mutation_permitted": False,
        "status": "PASS" if all(result.returncode == 0 for result in results) else "FAIL",
        "steps": [asdict(result) for result in results],
        "failure_records": failure_paths,
    }
    report_path = REPORT_DIR / f"mcu-hal-{mode}-{run_id}.json"
    report_path.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(report_path.relative_to(ROOT).as_posix())
    return 0 if report["status"] == "PASS" else 1


def self_test() -> int:
    first = StepResult("x", ["cc", "x.c"], 1, 1, "a", [str(ROOT) + "/x.c:7: error 0x1234"])
    second = StepResult("x", ["cc", "x.c"], 1, 999, "b", [str(ROOT) + "\\x.c:7: error 0xFFFF"])
    assert fingerprint(first) == fingerprint(second)
    assert [name for name, _ in build_steps("quick", None)] == [
        "host-contracts", "arm-compat", "arm-profile",
        "pwm-contract", "board-profiles",
    ]
    assert [name for name, _ in build_steps("migration", None)] == [
        "arm-compat", "arm-profile", "all-static-smoke",
    ]
    try:
        build_steps("gate", None)
    except ValueError:
        pass
    else:
        raise AssertionError("gate without target must fail")
    print("mcu-hal harness self-test: PASS")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--mode",
        choices=("quick", "migration", "smoke", "gate"),
        default="quick",
    )
    parser.add_argument("--target", choices=TARGETS)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        return self_test()
    return execute(args.mode, args.target)


if __name__ == "__main__":
    raise SystemExit(main())
