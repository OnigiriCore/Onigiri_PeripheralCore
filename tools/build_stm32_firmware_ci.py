#!/usr/bin/env python3
"""CI entry point for representative STM32 firmware builds.

The reviewed build module owns target and STM32Cube authority. This wrapper only
corrects deterministic object naming before delegating to the module. Keeping the
workaround here avoids weakening generated firmware evidence or hiding the exact
source, startup, and linker authority used by each build.
"""

from __future__ import annotations

import hashlib
import importlib.util
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
BUILD_MODULE = ROOT / "examples/migration/stm32-representative/build_firmware.py"


def main() -> None:
    spec = importlib.util.spec_from_file_location("stm32_representative_build", BUILD_MODULE)
    if spec is None or spec.loader is None:
        raise SystemExit(f"cannot load build module: {BUILD_MODULE}")
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)

    def deterministic_object_name(source: pathlib.Path) -> str:
        digest = hashlib.sha1(
            str(source).encode("utf-8"), usedforsecurity=False
        ).hexdigest()[:10]
        return f"{source.stem}-{digest}.o"

    module.object_name = deterministic_object_name
    module.main()


if __name__ == "__main__":
    main()
