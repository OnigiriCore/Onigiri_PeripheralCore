"""Keep the maintained navigation and evaluation entry points usable offline.

This deliberately checks Markdown inline links in a bounded set of entry-point
pages. It is not an external URL checker or a full Markdown parser.
"""
from pathlib import Path
import re
import unittest
from urllib.parse import unquote, urlsplit


ROOT = Path(__file__).resolve().parents[2]
ENTRY_POINTS = (
    "README.md",
    "CONTRIBUTING.md",
    "docs/README.md",
    "docs/REPOSITORY_MAP.md",
    "README.ja.md",
    "SUPPORT_MATRIX.md",
    "docs/DEVELOPMENT.md",
)
INLINE_LINK = re.compile(r"!?\[[^\]\n]+\]\(([^)\s]+)\)")
CODE_FENCE = re.compile(r"^```[^\n]*\n.*?^```[^\n]*$", re.MULTILINE | re.DOTALL)


class RepositoryNavigationTests(unittest.TestCase):
    def test_entry_point_links_stay_inside_repository_and_exist(self):
        checked = 0
        for relative in ENTRY_POINTS:
            page = ROOT / relative
            self.assertTrue(page.is_file(), relative)
            body = CODE_FENCE.sub("", page.read_text(encoding="utf-8"))
            for match in INLINE_LINK.finditer(body):
                target = urlsplit(match.group(1))
                if target.scheme or target.netloc or not target.path:
                    continue
                with self.subTest(page=relative, link=match.group(1)):
                    resolved = (page.parent / unquote(target.path)).resolve()
                    self.assertTrue(resolved.is_relative_to(ROOT), "link escapes repository")
                    self.assertTrue(resolved.exists(), "missing local link target")
                checked += 1
        self.assertGreater(checked, 20, "public entry points must remain connected")

    def test_preview_entry_points_are_present(self):
        body = (ROOT / "README.md").read_text(encoding="utf-8")
        self.assertIn("Onigiri PeripheralCore", body)
        self.assertIn("SUPPORT_MATRIX.md", body)
        self.assertIn("docs/contracts/HAL_CONTRACT.md", body)
        self.assertIn("tools/mcu.py smoke", body)


if __name__ == "__main__":
    unittest.main()
