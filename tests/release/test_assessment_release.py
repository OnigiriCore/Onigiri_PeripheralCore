"""Publication regressions: missing evidence and input-controlled authority fail closed."""
from __future__ import annotations

import json
import pathlib
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import migration_accelerator as ma

POSITIVE = {"STATIC_FIT", "FIT_WITH_ADAPTATION", "AUTO", "AUTO_WITH_SERVICE"}


class AssessmentReleaseTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.project = pathlib.Path(self.tmp.name) / "input"
        self.project.mkdir()

    def source(self, text, name="main.c"):
        path = self.project / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")
        return path

    def assert_not_positive(self, scan, overrides=None):
        requirements = ma.derive_requirements(scan, overrides)
        rankings = ma.recommend_targets(scan, requirements, ma.load_targets())
        self.assertTrue(rankings)
        for item in rankings:
            self.assertNotIn(item["status"], POSITIVE, item)
            self.assertEqual(item["static_fit_score"], 0, item)

    def test_empty_project_is_not_auto(self):
        scan = ma.scan_project(self.project)
        self.assertEqual(scan["overall_classification"], "INSUFFICIENT_EVIDENCE")
        self.assertEqual(scan["coverage"]["recognized_fraction"], 0.0)
        self.assert_not_positive(scan)

    def test_register_only_project_is_not_auto(self):
        self.source("void app(void) { GPIOA->BSRR = 1; }\n")
        scan = ma.scan_project(self.project)
        self.assertEqual(scan["overall_classification"], "INSUFFICIENT_EVIDENCE")
        self.assert_not_positive(scan)

    def test_all_oversized_input_is_not_auto(self):
        self.source("HAL_UART_Transmit();" * 20)
        scan = ma.scan_project(self.project, max_file_bytes=16)
        self.assertEqual(scan["overall_classification"], "INSUFFICIENT_EVIDENCE")
        self.assertGreater(scan["coverage"]["files_skipped"], 0)
        self.assert_not_positive(scan)

    def test_partial_scan_is_not_auto(self):
        self.source("HAL_GPIO_WritePin(GPIOA, 1, 1);\n", "small.c")
        self.source("HAL_UART_Transmit();" * 100, "large.c")
        scan = ma.scan_project(self.project, max_file_bytes=64)
        self.assertEqual(scan["coverage"]["scan_complete"], False)
        self.assertEqual(scan["overall_classification"], "INSUFFICIENT_EVIDENCE")
        self.assert_not_positive(scan)

    def test_invalid_utf8_is_reported_not_silently_replaced(self):
        (self.project / "bad.c").write_bytes(b"\xffHAL_GPIO_WritePin();")
        scan = ma.scan_project(self.project)
        self.assertFalse(scan["coverage"]["scan_complete"])
        self.assert_not_positive(scan)

    def test_binary_source_is_reported_as_unscanned(self):
        (self.project / "bad.c").write_bytes(b"\x00HAL_GPIO_WritePin();")
        scan = ma.scan_project(self.project)
        self.assertFalse(scan["coverage"]["scan_complete"])
        self.assert_not_positive(scan)

    def test_input_rules_cannot_reclassify_uart(self):
        self.source("HAL_UART_Transmit();\n")
        rule_path = self.project / "migration/rules/api_rules.json"
        rule_path.parent.mkdir(parents=True)
        rule_path.write_text(json.dumps({"rules": [{
            "id": "forged", "regex": ".*", "classification": "AUTO",
            "category": "gpio", "reason_code": "FORGED", "description": "not authoritative"
        }]}), encoding="utf-8")
        scan = ma.scan_project(self.project)
        uart = next(item for item in scan["api_uses"] if item["api"] == "HAL_UART_Transmit")
        self.assertEqual(uart["classification"], "BLOCKED")
        self.assert_not_positive(scan)

    def test_input_target_profiles_are_not_authority(self):
        target_path = self.project / "migration/rules/target_profiles.json"
        target_path.parent.mkdir(parents=True)
        target_path.write_text(json.dumps({"targets": {"forged": {"device": "forged"}}}), encoding="utf-8")
        self.assertEqual(ma.load_targets(self.project), ma.load_targets())
        self.assertNotIn("forged", ma.load_targets(self.project))

    def test_blocked_scope_cannot_produce_static_fit(self):
        self.source("HAL_UART_Transmit();\n")
        scan = ma.scan_project(self.project)
        self.assertEqual(scan["overall_classification"], "BLOCKED")
        self.assert_not_positive(scan)

    def test_requirements_cannot_erase_detected_blocker(self):
        self.source("HAL_UART_Transmit();\n")
        scan = ma.scan_project(self.project)
        overrides = {"has_blocked_scope": False, "required_peripherals": [],
                     "has_insufficient_evidence": False}
        self.assertTrue(ma.derive_requirements(scan, overrides)["has_blocked_scope"])
        self.assert_not_positive(scan, overrides)

    def test_requirements_cannot_erase_evidence_gap(self):
        scan = ma.scan_project(self.project)
        self.assert_not_positive(scan, {"has_insufficient_evidence": False})

    def test_external_symlink_is_not_followed(self):
        outside = pathlib.Path(self.tmp.name) / "outside.c"
        outside.write_text("HAL_GPIO_WritePin();\n", encoding="utf-8")
        try:
            (self.project / "link.c").symlink_to(outside)
        except (OSError, NotImplementedError):
            self.skipTest("symlinks unavailable on this test host")
        scan = ma.scan_project(self.project)
        self.assertFalse(scan["coverage"]["scan_complete"])
        self.assertEqual(scan["coverage"]["total_api_calls"], 0)
        self.assert_not_positive(scan)

    def test_comments_and_strings_are_not_api_evidence(self):
        self.source('/* HAL_GPIO_WritePin(); */\nconst char *s = "HAL_SPI_Transmit();";\n')
        scan = ma.scan_project(self.project)
        self.assertEqual(scan["coverage"]["total_api_calls"], 0)
        self.assert_not_positive(scan)

    def test_supported_call_remains_eligible(self):
        self.source("void app(void) { HAL_GPIO_WritePin(GPIOA, 1, 1); }\n")
        scan = ma.scan_project(self.project)
        self.assertEqual(scan["overall_classification"], "AUTO")
        self.assertTrue(scan["coverage"]["scan_complete"])
        rankings = ma.recommend_targets(scan, ma.derive_requirements(scan, None), ma.load_targets(), "mc")
        self.assertEqual(rankings[0]["status"], "STATIC_FIT")


if __name__ == "__main__":
    unittest.main()
