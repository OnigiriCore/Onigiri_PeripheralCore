#!/usr/bin/env python3
"""Regenerate or verify the four representative STM32 migration trials."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parents[2]
TOOL = REPO / "tools" / "migration_accelerator.py"
FIXED_EPOCH = "1787356800"
GENERATED = (
    "assessment.fae.json",
    "nativeization-plan.json",
    "poc-plan.json",
    "poc-plan.md",
    "trial-result.json",
    "reports/assessment.customer.json",
    "reports/customer-readiness.html",
    "reports/customer-readiness.md",
    "reports/fae-technical.md",
)


def run(command: list[str], env: dict[str, str]) -> None:
    print("+", " ".join(command), flush=True)
    subprocess.run(command, check=True, env=env)


def load(path: pathlib.Path):
    return json.loads(path.read_text(encoding="utf-8"))


def dump(value, path: pathlib.Path) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(value, indent=2, sort_keys=True) + "\n", encoding="utf-8", newline="\n")


def generate_fixture(fixture: pathlib.Path, output: pathlib.Path, expected: str) -> dict:
    output.mkdir(parents=True, exist_ok=True)
    reports = output / "reports"
    reports.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ)
    env["SOURCE_DATE_EPOCH"] = FIXED_EPOCH
    project = fixture / "project"
    requirements = fixture / "requirements.json"
    assessment = output / "assessment.fae.json"

    run([sys.executable, str(TOOL), "assess", str(project), "--requirements", str(requirements),
         "--include-paths", "--output", str(assessment)], env)
    run([sys.executable, str(TOOL), "report", str(assessment), "--audience", "customer",
         "--out", str(reports)], env)
    run([sys.executable, str(TOOL), "report", str(assessment), "--audience", "fae",
         "--out", str(reports)], env)
    run([sys.executable, str(TOOL), "poc-plan", str(assessment), "--output",
         str(output / "poc-plan.json")], env)
    run([sys.executable, str(TOOL), "nativeize", str(assessment), "--output",
         str(output / "nativeization-plan.json")], env)
    (reports / "fae-technical.html").unlink(missing_ok=True)

    result = load(assessment)
    got = result["migration"]["overall_classification"]
    if got != expected:
        raise AssertionError(f"{fixture.name}: expected {expected}, got {got}")
    if result["boundaries"]["board_hil"] != "NOT_RUN":
        raise AssertionError(f"{fixture.name}: board HIL was promoted")
    if result["boundaries"]["performance_equivalence"] != "NOT_ASSESSED_REQUIRES_FAE":
        raise AssertionError(f"{fixture.name}: performance boundary changed")

    customer = load(reports / "assessment.customer.json")
    if customer["privacy"]["source_paths_included"]:
        raise AssertionError(f"{fixture.name}: customer JSON exposes source paths")
    html = (reports / "customer-readiness.html").read_text(encoding="utf-8")
    for forbidden in ("Core/Src", "opportunity_score", "gross_margin", "salesforce"):
        if forbidden in html:
            raise AssertionError(f"{fixture.name}: customer HTML contains {forbidden}")

    top = result["migration"]["target_rankings"][0]
    trial = {
        "schema_version": 1,
        "fixture": fixture.name,
        "source_device": result["project"]["cubemx"]["metadata"].get("Mcu.Name"),
        "source_family": result["project"]["cubemx"]["metadata"].get("Mcu.Family"),
        "classification": got,
        "classification_counts": result["migration"]["classification_counts"],
        "effort_band": result["migration"]["effort"]["band"],
        "recognized_fraction": result["migration"]["coverage"]["recognized_fraction"],
        "top_target": top["target"],
        "top_target_device": top["device"],
        "top_target_static_fit_score": top["static_fit_score"],
        "top_target_status": top["status"],
        "performance_equivalence": top["performance_equivalence"],
        "board_hil": result["boundaries"]["board_hil"],
    }
    dump(trial, output / "trial-result.json")
    return trial


def summary(trials: list[dict]) -> dict:
    return {
        "schema_version": 1,
        "source_date_epoch": int(FIXED_EPOCH),
        "hil_state": "NOT_RUN",
        "performance_equivalence": "NOT_ASSESSED_REQUIRES_FAE",
        "trials": sorted(trials, key=lambda item: item["fixture"]),
    }


def summary_markdown(value: dict) -> str:
    lines = [
        "# Representative STM32 trial results",
        "",
        "| STM32 part | Result | Top static target | Effort | Static fit |",
        "|---|---|---|---:|---:|",
    ]
    for item in value["trials"]:
        lines.append(
            f"| {item['source_device']} | `{item['classification']}` | "
            f"{item['top_target_device']} | {item['effort_band']} | "
            f"{item['top_target_static_fit_score']}/100 |"
        )
    lines.extend([
        "",
        "All results are source/static assessments. Performance equivalence remains",
        "`NOT_ASSESSED_REQUIRES_FAE`; evaluation-board HIL remains `NOT_RUN`.",
        "",
    ])
    return "\n".join(lines)


def compare_files(expected_dir: pathlib.Path, actual_dir: pathlib.Path) -> None:
    for rel in GENERATED:
        left = expected_dir / rel
        right = actual_dir / rel
        if not left.is_file() or not right.is_file():
            raise AssertionError(f"missing generated file: {rel}")
        if left.read_bytes() != right.read_bytes():
            raise AssertionError(f"generated output drift: {expected_dir.parent.name}/{rel}")


def sha256(path: pathlib.Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def tracked_files() -> list[pathlib.Path]:
    return sorted(
        path for path in HERE.rglob("*")
        if path.is_file() and path.name != "SHA256SUMS" and "__pycache__" not in path.parts
    )


def write_checksums() -> None:
    lines = [f"{sha256(path)}  {path.relative_to(HERE).as_posix()}" for path in tracked_files()]
    (HERE / "SHA256SUMS").write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")


def verify_checksums() -> None:
    expected = {}
    for line in (HERE / "SHA256SUMS").read_text(encoding="utf-8").splitlines():
        digest, rel = line.split("  ", 1)
        expected[rel] = digest
    actual = {path.relative_to(HERE).as_posix(): sha256(path) for path in tracked_files()}
    if expected != actual:
        missing = sorted(set(expected) - set(actual))
        extra = sorted(set(actual) - set(expected))
        changed = sorted(key for key in expected.keys() & actual.keys() if expected[key] != actual[key])
        raise AssertionError(f"checksum drift: missing={missing}, extra={extra}, changed={changed}")


def main() -> None:
    parser = argparse.ArgumentParser()
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--write", action="store_true", help="regenerate checked-in trial outputs")
    mode.add_argument("--check", action="store_true", help="regenerate in a temporary directory and compare")
    args = parser.parse_args()

    expected = load(HERE / "expected.json")
    if args.write:
        trials = []
        for name, classification in sorted(expected.items()):
            fixture = HERE / name
            shutil.rmtree(fixture / "trial", ignore_errors=True)
            trials.append(generate_fixture(fixture, fixture / "trial", classification))
        value = summary(trials)
        dump(value, HERE / "trial-summary.json")
        (HERE / "trial-summary.md").write_text(summary_markdown(value), encoding="utf-8", newline="\n")
        write_checksums()
        print("representative STM32 trial outputs regenerated: PASS")
        return

    with tempfile.TemporaryDirectory(prefix="stm32-representative-") as temp_name:
        temp = pathlib.Path(temp_name)
        trials = []
        for name, classification in sorted(expected.items()):
            fixture = HERE / name
            out = temp / name / "trial"
            trials.append(generate_fixture(fixture, out, classification))
            compare_files(fixture / "trial", out)
        value = summary(trials)
        if (HERE / "trial-summary.json").read_bytes() != (json.dumps(value, indent=2, sort_keys=True) + "\n").encode():
            raise AssertionError("trial-summary.json drift")
        if (HERE / "trial-summary.md").read_text() != summary_markdown(value):
            raise AssertionError("trial-summary.md drift")
    verify_checksums()
    print("representative STM32 trial matrix: PASS")


if __name__ == "__main__":
    main()
