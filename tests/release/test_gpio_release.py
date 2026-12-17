"""Link the full compatibility source with explicit native mocks in two modes."""
from __future__ import annotations
import os
import pathlib
import shlex
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]

class GpioReleaseTests(unittest.TestCase):
    def test_strict_and_explicit_sequential_modes(self):
        compiler = shlex.split(os.environ.get("CC", "cc"))
        if not compiler or not shutil.which(compiler[0]):
            self.fail("A C compiler is required for release regression validation")
        with tempfile.TemporaryDirectory() as directory:
            for sequential in (0, 1):
                with self.subTest(sequential=sequential):
                    suffix = ".exe" if os.name == "nt" else ""
                    output = pathlib.Path(directory) / f"gpio-{sequential}{suffix}"
                    args = [*compiler, "-std=c11", "-Wall", "-Wextra", "-Werror",
                            "-DMCU_HAL_TEST_EXTERNAL_GPIO",
                            f"-DMCU_HAL_STM32_ALLOW_SEQUENTIAL_GPIO_MASKS={sequential}",
                            "-Iinclude", "-Icompat/stm32-hal/include", "-Itests/compat",
                            "compat/stm32-hal/src/stm32_hal_compat.c",
                            "tests/compat/mock_native.c", "src/core/time.c",
                            "tests/release/test_gpio_release.c", "-o", str(output)]
                    subprocess.run(args, cwd=ROOT, check=True, timeout=90)
                    subprocess.run([str(output)], cwd=ROOT, check=True, timeout=15)

if __name__ == "__main__":
    unittest.main()
