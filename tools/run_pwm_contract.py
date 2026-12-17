#!/usr/bin/env python3
"""Build and run the portable PWM contract with the host C compiler."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import pathlib
import shlex
import subprocess
from datetime import datetime, timezone

ROOT = pathlib.Path(__file__).resolve().parents[1]


def run(command: list[str]) -> subprocess.CompletedProcess[str]:
    print("+", shlex.join(command))
    return subprocess.run(
        command,
        cwd=ROOT,
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        check=False,
    )


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=pathlib.Path,
                        default=ROOT / "build" / "host" / "pwm-contract-evidence.json")
    args = parser.parse_args()
    compiler = os.environ.get("CC", "cc")
    output_dir = ROOT / "build" / "host"
    output_dir.mkdir(parents=True, exist_ok=True)
    executable = output_dir / ("test_pwm_contract.exe" if os.name == "nt" else "test_pwm_contract")
    command = [
        compiler,
        "-std=c11",
        "-Wall",
        "-Wextra",
        "-Werror",
        "-pedantic",
        "-Iinclude",
        "src/core/pwm_math.c",
        "src/core/pwm_unsupported.c",
        "tests/host/test_pwm.c",
        "-o",
        str(executable),
    ]
    built = run(command)
    print(built.stdout, end="")
    if built.returncode != 0:
        return built.returncode
    tested = run([str(executable)])
    print(tested.stdout, end="")
    evidence = {
        "schema_version": 1,
        "generated_utc": datetime.now(timezone.utc).isoformat(),
        "compiler": compiler,
        "compile_command": command,
        "compile_returncode": built.returncode,
        "test_returncode": tested.returncode,
        "test_output_sha256": hashlib.sha256(tested.stdout.encode()).hexdigest(),
        "executable_sha256": hashlib.sha256(executable.read_bytes()).hexdigest(),
        "status": "PASS" if tested.returncode == 0 else "FAIL",
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(evidence, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    return tested.returncode


if __name__ == "__main__":
    raise SystemExit(main())
