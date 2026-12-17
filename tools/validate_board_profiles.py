#!/usr/bin/env python3
"""Fail-closed validator for MCU HAL evaluation-board profiles."""

from __future__ import annotations

import argparse
import hashlib
import json
import pathlib
from dataclasses import dataclass
from typing import Any

ROOT = pathlib.Path(__file__).resolve().parents[1]
PROFILE_ROOT = ROOT / "boards" / "profiles"
INDEX_PATH = ROOT / "boards" / "index.json"
EXPECTED_TARGETS = {
    "PIC18F56Q35",
    "dsPIC33CK256MP508",
    "dsPIC33AK128MC105",
    "PIC32CM2532JH01048",
    "PIC32CM1216MC00048",
    "PIC32CM5112GC00064",
}


@dataclass(frozen=True)
class Failure:
    path: str
    message: str


def load_json(path: pathlib.Path) -> Any:
    with path.open("r", encoding="utf-8") as stream:
        return json.load(stream)


def nonempty_string(value: Any) -> bool:
    return isinstance(value, str) and bool(value.strip())


def validate_profile(path: pathlib.Path, profile: dict[str, Any]) -> list[Failure]:
    failures: list[Failure] = []
    required = (
        "schema_version", "profile_id", "target_device", "qualification",
        "profile_status", "board", "hil", "debugger", "power", "signals",
        "authority", "surrogate_delta",
    )
    for key in required:
        if key not in profile:
            failures.append(Failure(path.name, f"missing key: {key}"))
    if failures:
        return failures

    if profile["schema_version"] != 1:
        failures.append(Failure(path.name, "schema_version must be 1"))
    if not nonempty_string(profile["profile_id"]) or path.stem != profile["profile_id"]:
        failures.append(Failure(path.name, "profile_id must match filename"))
    if profile["target_device"] not in EXPECTED_TARGETS:
        failures.append(Failure(path.name, "unexpected target_device"))

    if profile["profile_status"] not in {"PINMAP_PARTIAL", "STATIC_READY", "PINMAP_VERIFIED_PREHIL"}:
        failures.append(Failure(path.name, "invalid or unsupported hardware promotion state"))

    qualification = profile["qualification"]
    if qualification not in {"exact_device", "official_family_surrogate"}:
        failures.append(Failure(path.name, "invalid qualification"))

    board = profile["board"]
    hil = profile["hil"]
    if not isinstance(board, dict) or not isinstance(hil, dict):
        failures.append(Failure(path.name, "board and hil must be objects"))
        return failures
    mounted = board.get("mounted_device")
    target = profile["target_device"]
    eligible = hil.get("exact_device_eligible")
    gate = hil.get("gate")
    blocked = hil.get("blocked_reasons")
    if not isinstance(blocked, list) or not blocked or not all(nonempty_string(x) for x in blocked):
        failures.append(Failure(path.name, "blocked_reasons must be nonempty strings"))

    if qualification == "exact_device":
        if mounted != target:
            failures.append(Failure(path.name, "exact profile mounted_device must equal target_device"))
        if eligible is not True:
            failures.append(Failure(path.name, "exact profile must be exact-device eligible"))
        if gate != "HIL_NOT_RUN":
            failures.append(Failure(path.name, "static manifest cannot promote HIL without a reviewed evidence importer"))
        if profile["surrogate_delta"] is not None:
            failures.append(Failure(path.name, "exact profile surrogate_delta must be null"))
    else:
        if mounted == target:
            failures.append(Failure(path.name, "surrogate must mount a different device"))
        if eligible is not False or gate != "EXACT_HIL_BLOCKED":
            failures.append(Failure(path.name, "surrogate must fail-close exact HIL"))
        delta = profile["surrogate_delta"]
        if not isinstance(delta, dict) or not delta.get("required_proofs"):
            failures.append(Failure(path.name, "surrogate_delta.required_proofs is mandatory"))

    signals = profile["signals"]
    pwm = signals.get("pwm") if isinstance(signals, dict) else None
    if target == "PIC18F56Q35":
        # Native reference board has no PWM binding. Never infer one from silicon.
        if pwm != [] or profile["profile_status"] != "PINMAP_PARTIAL":
            failures.append(Failure(path.name, "native Q35 requires a partial pin map and no PWM probes"))
        expected_spi = [{"instance": 0, "role": "master", "sdi": "RC5", "sdo": "RC2",
                         "sck": "RC6", "cs": "RA5"}]
        if signals != {"spi": expected_spi, "pwm": []} or "firmware_binding" in profile:
            failures.append(Failure(path.name, "unexpected native Q35 routing"))
    elif not isinstance(pwm, list) or not pwm:
        failures.append(Failure(path.name, "at least one PWM probe signal is required"))
    else:
        for entry in pwm:
            if not isinstance(entry, dict):
                failures.append(Failure(path.name, "PWM signal entry must be an object"))
                continue
            for key in ("instance", "channel", "peripheral", "mcu_pin", "board_locator", "probe_state"):
                if key not in entry:
                    failures.append(Failure(path.name, f"PWM signal missing {key}"))
            if entry.get("probe_state") not in {"planned", "verified"}:
                failures.append(Failure(path.name, "PWM probe_state must be planned or verified"))

    authority = profile["authority"]
    if not isinstance(authority, list) or not authority:
        failures.append(Failure(path.name, "authority list is required"))
    else:
        for item in authority:
            if not isinstance(item, dict) or not str(item.get("url", "")).startswith("https://www.microchip.com/"):
                failures.append(Failure(path.name, "authority URL must be an official Microchip URL"))
    return failures


def sha256(path: pathlib.Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def validate() -> tuple[list[Failure], dict[str, Any]]:
    failures: list[Failure] = []
    if not INDEX_PATH.is_file():
        return [Failure("boards/index.json", "missing index")], {}
    index = load_json(INDEX_PATH)
    entries = index.get("profiles", []) if isinstance(index, dict) else []
    files = sorted(PROFILE_ROOT.glob("*.json"))
    profiles: list[dict[str, Any]] = []
    ids: set[str] = set()
    targets: set[str] = set()

    for path in files:
        profile = load_json(path)
        if not isinstance(profile, dict):
            failures.append(Failure(path.name, "profile must be an object"))
            continue
        failures.extend(validate_profile(path, profile))
        profile_id = profile.get("profile_id")
        target = profile.get("target_device")
        if profile_id in ids:
            failures.append(Failure(path.name, f"duplicate profile_id: {profile_id}"))
        if target in targets:
            failures.append(Failure(path.name, f"duplicate target_device: {target}"))
        ids.add(profile_id)
        targets.add(target)
        profiles.append(profile)

    if targets != EXPECTED_TARGETS:
        failures.append(Failure("boards/profiles", f"target set mismatch: {sorted(targets)}"))
    indexed_ids = {entry.get("profile_id") for entry in entries if isinstance(entry, dict)}
    if len(entries) != len(indexed_ids):
        failures.append(Failure("boards/index.json", "duplicate or malformed index entry"))
    by_id = {p["profile_id"]: p for p in profiles}
    for entry in entries:
        if not isinstance(entry, dict) or entry.get("profile_id") not in by_id:
            failures.append(Failure("boards/index.json", "unknown or malformed index entry"))
            continue
        profile = by_id[entry["profile_id"]]
        expected = {
            "target_device": profile["target_device"],
            "path": f"profiles/{profile['profile_id']}.json",
            "qualification": profile["qualification"],
            "hil_gate": profile["hil"]["gate"],
        }
        for key, value in expected.items():
            if entry.get(key) != value:
                failures.append(Failure("boards/index.json", f"{entry['profile_id']}: inconsistent {key}"))
    if indexed_ids != ids:
        failures.append(Failure("boards/index.json", "index/profile ID set mismatch"))

    summary = {
        "schema_version": 1,
        "profile_count": len(profiles),
        "targets": sorted(targets),
        "exact_device_profiles": sorted(
            p["profile_id"] for p in profiles if p.get("qualification") == "exact_device"
        ),
        "surrogate_profiles": sorted(
            p["profile_id"] for p in profiles if p.get("qualification") == "official_family_surrogate"
        ),
        "files": [
            {"path": path.relative_to(ROOT).as_posix(), "sha256": sha256(path)}
            for path in [INDEX_PATH, *files]
        ],
        "failure_count": len(failures),
        "failures": [failure.__dict__ for failure in failures],
    }
    return failures, summary


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=pathlib.Path)
    args = parser.parse_args()
    failures, summary = validate()
    rendered = json.dumps(summary, indent=2, sort_keys=True) + "\n"
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(rendered, encoding="utf-8")
    print(rendered, end="")
    return 1 if failures else 0


if __name__ == "__main__":
    raise SystemExit(main())
