"""Negative tests for evidence claims, manifest authority and optimized Python.

All synthetic compiler/artifact fixtures live in TemporaryDirectory. They are
never vendor-build evidence and never authorize a hardware image.
"""
from __future__ import annotations

import copy
import importlib.util
import json
import pathlib
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = pathlib.Path(__file__).resolve().parents[2]


def load(name: str, relative: str):
    spec = importlib.util.spec_from_file_location(name, ROOT / relative)
    if spec is None or spec.loader is None:
        raise RuntimeError(relative)
    module = importlib.util.module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


mcu = load("mcu_audit_tests", "tools/mcu.py")
boards = load("board_audit_tests", "tools/validate_board_profiles.py")


class BoardAuthorityTests(unittest.TestCase):
    def test_repository_profiles(self):
        failures, _ = boards.validate()
        self.assertEqual(failures, [])

    def test_no_hil_promotion_by_label(self):
        path = ROOT / "boards/profiles/pic18f56q35-cnano-ev55p36a.json"
        original = json.loads(path.read_text())
        for gate in ("HIL_ACCEPTED", "HIL_READY", "PASS", "arbitrary"):
            profile = copy.deepcopy(original)
            profile["hil"]["gate"] = gate
            with self.subTest(gate=gate):
                self.assertTrue(boards.validate_profile(path, profile))
        profile = copy.deepcopy(original)
        profile["profile_status"] = "HIL_ACCEPTED"
        self.assertTrue(boards.validate_profile(path, profile))

    def test_q35_native_pins_only(self):
        path = ROOT / "boards/profiles/pic18f56q35-cnano-ev55p36a.json"
        original = boards.load_json(path)
        for key, value in (("pwm", [{"instance": 0}]), ("spi", []), ("unknown", [])):
            profile = copy.deepcopy(original)
            profile["signals"][key] = value
            self.assertTrue(boards.validate_profile(path, profile))
        profile = copy.deepcopy(original)
        profile["signals"]["spi"][0]["sck"] = "wrong"
        self.assertTrue(boards.validate_profile(path, profile))
        profile = copy.deepcopy(original)
        profile["profile_status"] = "PINMAP_VERIFIED_PREHIL"
        self.assertTrue(boards.validate_profile(path, profile))

    def test_index_cannot_override_profiles(self):
        original = boards.load_json(boards.INDEX_PATH)
        read = boards.load_json
        for field, bad in (("target_device", "OTHER"), ("path", "../x.json"),
                           ("qualification", "official_family_surrogate"),
                           ("hil_gate", "HIL_ACCEPTED")):
            index = copy.deepcopy(original)
            index["profiles"][0][field] = bad
            with self.subTest(field=field), patch.object(
                boards, "load_json", side_effect=lambda p: index if p == boards.INDEX_PATH else read(p)
            ):
                self.assertTrue(boards.validate()[0])
        index = copy.deepcopy(original)
        index["profiles"].append(copy.deepcopy(index["profiles"][0]))
        with patch.object(boards, "load_json", side_effect=lambda p: index if p == boards.INDEX_PATH else read(p)):
            self.assertTrue(boards.validate()[0])


class EvidenceTests(unittest.TestCase):
    def test_compile_only_cannot_claim_unrun_tests(self):
        with tempfile.TemporaryDirectory() as name:
            root = pathlib.Path(name)
            artifact = root / "fixture.elf"
            artifact.write_bytes(b"NOT A VENDOR ELF: TEST FIXTURE")
            inventory = [{"path": "source.c", "size": 1, "sha256": "test-only"}]
            with patch.object(mcu, "ROOT", root), patch.object(mcu, "source_inventory", return_value=inventory), patch.object(mcu, "capture", return_value="SYNTHETIC TEST ONLY"):
                for stamp, expected in ((None, "not_run"), (inventory, "passed"), ([], "not_run")):
                    with self.subTest(stamp=stamp), patch.object(mcu, "_SMOKE_INVENTORY", stamp):
                        result = mcu.write_build_evidence(
                            root, target="TEST_ONLY", compiler=root / "no-compiler",
                            expected_compiler_version="none", pack_dir=root,
                            expected_pack_name="none", expected_pack_version="none",
                            artifacts=[artifact], target_mock_scope="test_mock",
                            target_compile_scope="test_compile",
                        )
                        value = json.loads(result.read_text())
                        self.assertEqual(value["scope"]["host_semantics"], expected)
                        self.assertEqual(value["scope"]["test_mock"], expected)
                        self.assertEqual(value["scope"]["flash_hil_electrical_timing"], "not_run")
                        self.assertEqual(value["scope"]["target_pwm_register_mock"], "not_run")
                        if expected == "not_run":
                            self.assertEqual(value["gate"], "EXACT_DEVICE_COMPILE_LINK_ONLY")

    def test_failed_build_removes_stale_success(self):
        with tempfile.TemporaryDirectory() as name, patch.object(mcu, "ROOT", pathlib.Path(name)):
            for key in mcu.TARGETS:
                out = mcu.ROOT / "build" / key
                out.mkdir(parents=True)
                paths = [out / f"{key}_hal.elf", out / f"{key}_hal.hex", out / "build-evidence.json"]
                for p in paths:
                    p.write_text("stale success")
                with patch.object(mcu, "build_q35", side_effect=RuntimeError("no compiler")), patch.object(mcu, "build_ck", side_effect=RuntimeError("no compiler")), patch.object(mcu, "build_ak", side_effect=RuntimeError("no compiler")), patch.object(mcu, "build_pic32cm", side_effect=RuntimeError("no compiler")):
                    with self.assertRaises(RuntimeError):
                        mcu.build_target(key)
                self.assertFalse(any(p.exists() for p in paths))

    def test_optimized_validators_fail_closed(self):
        for option in ([], ["-O"], ["-OO"]):
            with tempfile.TemporaryDirectory() as name:
                root = pathlib.Path(name)
                profile = root / "bad-profile.json"
                profile.write_text(json.dumps({"schema_version": 99, "status": "static-ready-hil-not-run", "target_labels": ["q35", "ck", "ak", "jh", "mc", "gc"], "verification": {"evaluation_board_hil": "not-run"}}))
                code = (
                    "import runpy,pathlib; "
                    f"m=runpy.run_path({str(ROOT / 'tools/validate_arm_migration.py')!r}); "
                    f"m['main'].__globals__['PROFILE']=pathlib.Path({str(profile)!r}); "
                    "m['main']()"
                )
                result = subprocess.run([sys.executable, *option, "-c", code], capture_output=True, text=True)
                self.assertNotEqual(result.returncode, 0, option)
                self.assertIn("schema_version", result.stderr)
                # Wrong-device evidence must not pass with assertions optimized away.
                out = root / "build/actual-migrations/example"
                out.mkdir(parents=True)
                (out / "migration-evidence.json").write_text(json.dumps({"gate": "ACTUAL_MIGRATION_VENDOR_STATIC", "migration": {"source_device": "WRONG", "target_device": "TARGET", "application_compile_link": "passed", "board_hil": "not_run", "performance_equivalence": "not_assessed_requires_fae"}}))
                code = (
                    "import runpy,pathlib; "
                    f"m=runpy.run_path({str(ROOT / 'examples/migration/actual/validate_migrations.py')!r}); "
                    f"m['validate_build'].__globals__['REPO']=pathlib.Path({str(root)!r}); "
                    "m['validate_build']({'actual_port':'example','source_device':'SOURCE','target_device':'TARGET'},True)"
                )
                result = subprocess.run([sys.executable, *option, "-c", code], capture_output=True, text=True)
                self.assertNotEqual(result.returncode, 0, option)
                self.assertIn("source_device", result.stderr)


if __name__ == "__main__":
    unittest.main()
