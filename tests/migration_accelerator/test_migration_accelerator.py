#!/usr/bin/env python3
from __future__ import annotations

import importlib.util
import contextlib
import hashlib
import io
import json
import pathlib
import subprocess
import sys
import tempfile
import unittest
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
SPEC = importlib.util.spec_from_file_location("migration_accelerator", ROOT / "tools/migration_accelerator.py")
assert SPEC is not None and SPEC.loader is not None
MA = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = MA
SPEC.loader.exec_module(MA)


class MigrationAcceleratorTests(unittest.TestCase):
    def test_corpus(self) -> None:
        result = MA.self_test(ROOT)
        self.assertTrue(all(item["pass"] for item in result["cases"]))
        self.assertEqual(result["customer_privacy"], "PASS")

    def test_customer_report_contains_no_paths_or_sales(self) -> None:
        assessment = MA.assess_project(ROOT / "migration/corpus/blocking-auto", include_paths=True)
        safe = MA.customer_safe(assessment)
        output = MA.render_customer_html(safe)
        self.assertNotIn("Core/Src/main.c", output)
        self.assertNotIn("opportunity_score", output)
        self.assertFalse(safe["privacy"]["source_paths_included"])
        for api in safe["migration"]["api_uses"]:
            self.assertNotIn("evidence_paths", api)

    def test_hil_pass_requires_evidence(self) -> None:
        assessment = MA.assess_project(ROOT / "migration/corpus/blocking-auto")
        with tempfile.TemporaryDirectory() as temp_name:
            with self.assertRaises(ValueError):
                MA.build_evidence_pack(
                    assessment,
                    pathlib.Path(temp_name) / "bad.zip",
                    None,
                    [],
                    [],
                    "PASS",
                )

    def test_customer_package_crc_and_privacy(self) -> None:
        assessment = MA.assess_project(ROOT / "migration/corpus/blocking-auto")
        with tempfile.TemporaryDirectory() as temp_name:
            temp = pathlib.Path(temp_name)
            MA.package_customer_report(assessment, temp, temp / "customer.zip")
            with zipfile.ZipFile(temp / "customer.zip") as archive:
                self.assertIsNone(archive.testzip())
                names = set(archive.namelist())
                self.assertIn("customer-readiness.html", names)
                customer = archive.read("assessment.customer.json").decode("utf-8")
                self.assertNotIn("evidence_paths", customer)
                self.assertNotIn("\"sales\":", customer)
                self.assertNotIn("opportunity_score", customer)

    def test_report_bytes_are_lf_and_source_hash_is_exact(self) -> None:
        with tempfile.TemporaryDirectory() as temp_name:
            temp = pathlib.Path(temp_name)
            project = temp / "input"
            project.mkdir()
            raw = b"void app(void) { HAL_GPIO_WritePin(GPIOA, 1, 1); }\r\n"
            (project / "main.c").write_bytes(raw)
            assessment = MA.assess_project(project, include_paths=True)
            inventory = assessment["internal"]["file_inventory"]
            self.assertEqual(inventory[0]["sha256"], hashlib.sha256(raw).hexdigest())
            self.assertEqual(inventory[0]["size"], len(raw))
            output = temp / "assessment.json"
            MA.json_dump(assessment, output)
            reports = MA.write_reports(assessment, temp / "reports", "all")
            for path in [output, *reports]:
                self.assertNotIn(b"\r\n", path.read_bytes(), path.name)
            self.assertEqual((project / "main.c").read_bytes(), raw)

    def test_only_technical_report_commands_are_accepted(self) -> None:
        parser = MA.build_parser()
        with contextlib.redirect_stderr(io.StringIO()):
            for args in (["opportunity", "assessment.json"],
                         ["report", "assessment.json", "--audience", "sales"],
                         ["report", "assessment.json", "--opportunity", "overlay.json"]):
                with self.subTest(args=args), self.assertRaises(SystemExit) as caught:
                    parser.parse_args(args)
                self.assertEqual(caught.exception.code, 2)
        assessment = MA.assess_project(ROOT / "migration/corpus/blocking-auto")
        with tempfile.TemporaryDirectory() as temp_name:
            files = MA.write_reports(assessment, pathlib.Path(temp_name), "all")
            self.assertEqual({p.name for p in files}, {
                "customer-readiness.html", "assessment.customer.json",
                "customer-readiness.md", "technical-report.html", "technical-report.md",
            })

    def test_sanitized_output_removes_project_identity_and_unknown_overlay(self) -> None:
        assessment = MA.assess_project(ROOT / "migration/corpus/blocking-auto", include_paths=True)
        assessment["project"]["name"] = "IDENTIFYING_PROJECT_NAME"
        assessment["project"]["cubemx"]["metadata"]["ProjectManager.ProjectName"] = "IDENTIFYING_PROJECT_NAME"
        assessment["unreviewed_overlay"] = {"account": "IDENTIFYING_PROJECT_NAME"}
        safe = MA.customer_safe(assessment)
        self.assertNotIn("IDENTIFYING_PROJECT_NAME", json.dumps(safe))
        self.assertNotIn("internal", safe)
        self.assertTrue(safe["privacy"]["customer_safe_by_default"])

    def test_tool_bundle_contains_distribution_notices(self) -> None:
        with tempfile.TemporaryDirectory() as temp_name:
            output = pathlib.Path(temp_name) / "tool.zip"
            MA.bundle_customer_tool(output)
            with zipfile.ZipFile(output) as archive:
                self.assertIsNone(archive.testzip())
                names = set(archive.namelist())
                self.assertTrue({"LICENSE", "NOTICE", "SHA256SUMS"}.issubset(names))
                self.assertFalse(any("sales-input" in name for name in names))
                checksums = {}
                for line in archive.read("SHA256SUMS").decode("utf-8").splitlines():
                    digest, name = line.split("  ", 1)
                    checksums[name] = digest
                self.assertEqual(set(checksums), names - {"SHA256SUMS"})
                for name, digest in checksums.items():
                    self.assertEqual(hashlib.sha256(archive.read(name)).hexdigest(), digest)
                extracted = pathlib.Path(temp_name) / "standalone"
                archive.extractall(extracted)
            result = subprocess.run([
                sys.executable, "tools/migration_accelerator.py", "customer-report",
                str(ROOT / "migration/corpus/blocking-auto"), "--out", "report",
            ], cwd=extracted, capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertTrue((extracted / "report/customer-report-package.zip").is_file())

    def test_watchdog_policy_is_not_auto(self) -> None:
        assessment = MA.assess_project(ROOT / "migration/corpus/watchdog-policy")
        self.assertEqual(assessment["migration"]["overall_classification"], "NEEDS_ADAPTATION")
        reasons = {item["reason_code"] for item in assessment["migration"]["api_uses"]}
        self.assertIn("WATCHDOG_POLICY_NOT_PORTABLE", reasons)

    def test_real_firmware_predictions_and_targets(self) -> None:
        base = ROOT / "examples/migration/stm32-representative"
        cases = (
            ("stm32f446ret6-blocking-control", "mc"),
            ("stm32l476rgt6-interrupt-sensor", "mc"),
            ("stm32g474ret6-motor-control", "ck"),
        )
        for folder, target in cases:
            case = base / folder
            assessment = MA.assess_project(
                case / "firmware", requirements_path=case / "requirements.json"
            )
            self.assertEqual(assessment["migration"]["overall_classification"], "NEEDS_ADAPTATION")
            self.assertEqual(assessment["migration"]["target_rankings"][0]["target"], target)

    def test_feedback_rejects_customer_identity(self) -> None:
        with tempfile.TemporaryDirectory() as temp_name:
            temp = pathlib.Path(temp_name)
            record = temp / "record.json"
            record.write_text(json.dumps({"customer_name": "secret"}), encoding="utf-8")
            with self.assertRaises(ValueError):
                MA.add_feedback(temp / "db.json", record)

    def test_feedback_is_technical_only(self) -> None:
        with tempfile.TemporaryDirectory() as temp_name:
            temp = pathlib.Path(temp_name)
            record = temp / "record.json"
            record.write_text(json.dumps({"design_win": True}), encoding="utf-8")
            with self.assertRaises(ValueError):
                MA.add_feedback(temp / "db.json", record)
            MA.add_feedback(temp / "db.json", ROOT / "migration/examples/anonymized-outcome.json")
            summary = MA.summarize_feedback(temp / "db.json")
            self.assertEqual(summary["record_count"], 1)
            self.assertEqual(summary["hil_results"], {"NOT_RUN": 1})
            self.assertNotIn("design_wins", summary)


if __name__ == "__main__":
    unittest.main()
