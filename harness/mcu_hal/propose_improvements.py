#!/usr/bin/env python3
"""Generate review-only improvement proposals from MCU HAL failure records."""

from __future__ import annotations

import argparse
import json
import pathlib
import tempfile
from collections import defaultdict
from datetime import datetime, timezone
from typing import Any

ROOT = pathlib.Path(__file__).resolve().parents[2]
DEFAULT_FAILURE_DIR = ROOT / "harness" / "failures"
DEFAULT_OUTPUT = ROOT / "harness" / "reports" / "improvement-proposals.json"


def classify(text: str) -> tuple[str, list[str]]:
    lowered = text.lower()
    if "board" in lowered and ("profile" in lowered or "authority" in lowered):
        return "board-authority", [
            "check exact mounted-device identity before changing code",
            "attach the official product page and downloaded design-file hash",
            "keep surrogate profiles blocked from exact-device HIL promotion",
        ]
    if "timeout" in lowered:
        return "timeout", [
            "reproduce with a deterministic fake clock before increasing limits",
            "record the exact poll state and cleanup path",
            "add a regression that proves peripheral ownership is released",
        ]
    if "not found" in lowered or "no such file" in lowered:
        return "toolchain-or-input", [
            "add a fail-fast preflight for the missing tool or authority input",
            "pin compiler and DFP identity in evidence",
            "do not substitute a neighboring device pack",
        ]
    if "assert" in lowered or "expected" in lowered:
        return "behavior-regression", [
            "minimize to one semantic invariant",
            "add the minimized case to the host or register-mock suite",
            "separate contract failure from target-register failure",
        ]
    return "unclassified", [
        "preserve the failure record and output hash",
        "obtain a second independent reproduction",
        "require human review before changing harness or promotion rules",
    ]


def generate(failure_dir: pathlib.Path) -> dict[str, Any]:
    groups: dict[str, list[dict[str, Any]]] = defaultdict(list)
    for path in sorted(failure_dir.glob("*.json")) if failure_dir.exists() else []:
        try:
            payload = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            continue
        failure_id = str(payload.get("failure_id", "invalid"))
        groups[failure_id].append({"path": path.as_posix(), "payload": payload})

    proposals = []
    for failure_id, records in sorted(groups.items()):
        combined = "\n".join(
            "\n".join(record["payload"].get("output_tail", [])) for record in records
        )
        category, actions = classify(combined)
        proposals.append({
            "failure_id": failure_id,
            "occurrences": len(records),
            "category": category,
            "suggested_actions": actions,
            "automatic_source_change_authorized": False,
            "automatic_harness_change_authorized": False,
            "promotion_requires_human_review": True,
        })

    return {
        "schema_version": 1,
        "generated_utc": datetime.now(timezone.utc).isoformat(),
        "source_failure_count": sum(len(records) for records in groups.values()),
        "cluster_count": len(groups),
        "proposals": proposals,
        "policy": {
            "network_used": False,
            "source_modified": False,
            "harness_modified": False,
            "review_only": True,
        },
    }


def self_test() -> int:
    with tempfile.TemporaryDirectory() as temp:
        root = pathlib.Path(temp)
        record = {
            "failure_id": "abc",
            "output_tail": ["board profile authority mismatch"],
        }
        (root / "one.json").write_text(json.dumps(record), encoding="utf-8")
        result = generate(root)
        assert result["cluster_count"] == 1
        assert result["proposals"][0]["category"] == "board-authority"
        assert result["proposals"][0]["automatic_source_change_authorized"] is False
    print("improvement proposal self-test: PASS")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--failure-dir", type=pathlib.Path, default=DEFAULT_FAILURE_DIR)
    parser.add_argument("--output", type=pathlib.Path, default=DEFAULT_OUTPUT)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        return self_test()
    result = generate(args.failure_dir)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(args.output)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
