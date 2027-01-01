#!/usr/bin/env python3
"""Local builds and checks for Onigiri PeripheralCore."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import pathlib
import shutil
import subprocess
import sys
from dataclasses import dataclass
from datetime import datetime, timezone
from typing import Iterable, Sequence

ROOT = pathlib.Path(__file__).resolve().parents[1]
TARGETS = ("q35", "ck", "ak", "jh", "mc", "gc")
ACTUAL_MIGRATIONS = ("f446-mc", "l476-mc", "g474-ck")
# Only successful tests in this process can authorize a static gate.
_SMOKE_INVENTORY: list[dict[str, object]] | None = None


@dataclass(frozen=True)
class Pic32cmTarget:
    key: str
    device: str
    target_dir: str
    prefix: str
    dfp_env: str
    pack_name: str
    pack_version_env: str
    pack_version_default: str


PIC32CM_TARGETS = {
    "jh": Pic32cmTarget(
        "jh", "PIC32CM2532JH01048", "pic32cm2532jh01048", "jh",
        "PIC32CM_JH_DFP_ROOT", "Microchip.PIC32CM-JH_DFP",
        "PIC32CM_JH_DFP_VERSION", "1.7.296",
    ),
    "mc": Pic32cmTarget(
        "mc", "PIC32CM1216MC00048", "pic32cm1216mc00048", "mc",
        "PIC32CM_MC_DFP_ROOT", "Microchip.PIC32CM-MC_DFP",
        "PIC32CM_MC_DFP_VERSION", "1.5.244",
    ),
    "gc": Pic32cmTarget(
        "gc", "PIC32CM5112GC00064", "pic32cm5112gc00064", "gc",
        "PIC32CM_GC00_DFP_ROOT", "Microchip.PIC32CM-GC00_DFP",
        "PIC32CM_GC00_DFP_VERSION", "1.0.27",
    ),
}


def run(cmd: Sequence[object], **kwargs: object) -> None:
    rendered = [str(item) for item in cmd]
    print("+", " ".join(rendered), flush=True)
    subprocess.run(rendered, check=True, **kwargs)


def capture(cmd: Sequence[object]) -> str:
    rendered = [str(item) for item in cmd]
    print("+", " ".join(rendered), flush=True)
    completed = subprocess.run(
        rendered,
        check=True,
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
    )
    return completed.stdout.strip()


def host_compiler() -> str:
    compiler = (
        os.environ.get("CC")
        or shutil.which("cc")
        or shutil.which("gcc")
        or shutil.which("clang")
    )
    if not compiler:
        raise SystemExit("no host C compiler")
    return compiler


def sha256(path: pathlib.Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def source_inventory() -> list[dict[str, object]]:
    # Use the reviewed paths in both Git checkouts and standalone archives.
    manifest = ROOT / "SOURCE.sha256"
    files = [manifest]
    for row in manifest.read_text(encoding="utf-8").splitlines():
        _, name = row.split("  ", 1)
        path = ROOT / name
        if not path.resolve().is_relative_to(ROOT) or path.is_symlink() or not path.is_file():
            raise ValueError("Invalid source inventory path")
        files.append(path)

    entries: list[dict[str, object]] = []
    for path in sorted(set(files)):
        if "__pycache__" in path.parts or path.suffix == ".pyc":
            continue
        entries.append({
            "path": path.relative_to(ROOT).as_posix(),
            "size": path.stat().st_size,
            "sha256": sha256(path),
        })
    return entries


def host() -> None:
    out = ROOT / "build" / "host"
    out.mkdir(parents=True, exist_ok=True)
    exe = out / "test_core"
    run([
        host_compiler(), "-std=c11", "-Wall", "-Wextra", "-Werror", "-pedantic",
        "-I", ROOT / "include",
        ROOT / "src/core/adc_math.c",
        ROOT / "src/core/time.c",
        ROOT / "tests/host/test_core.c",
        "-o", exe,
    ])
    run([exe])
    for name, extra in (("foc_numeric", ["-lm"]),
                        ("foc_lan9253", [ROOT / "src/core/lan9253_esc.c", ROOT / "src/core/time.c"])):
        exe = out / ("test_" + name)
        run([host_compiler(), "-std=c11", "-Wall", "-Wextra", "-Werror", "-pedantic",
             "-I", ROOT / "include", ROOT / "src/core/foc_core.c",
             ROOT / "tests/host" / ("test_" + name + ".c"), *extra, "-o", exe])
        run([exe])
    for case, sources in (("test_touch_buffers", ["touch.c", "time.c"]),
                          ("test_signed_pdo", ["time.c"])):
        exe = out / case
        run([host_compiler(), "-std=c11", "-Wall", "-Wextra", "-Werror", "-pedantic",
             "-I", ROOT / "include", ROOT / "tests/host" / (case + ".c"),
             *(ROOT / "src/core" / filename for filename in sources), "-o", exe])
        run([exe])


def verify_q35() -> None:
    run([sys.executable, ROOT / "tools/verify_q35.py"])


def verify_ck() -> None:
    run([sys.executable, ROOT / "tools/verify_ck.py"])


def verify_ak() -> None:
    run([sys.executable, ROOT / "tools/verify_ak.py"])


def verify_pic32cm() -> None:
    run([sys.executable, ROOT / "tools/verify_pic32cm.py"])


def compile_host_mock(
    name: str,
    include_dirs: Sequence[pathlib.Path],
    sources: Sequence[pathlib.Path],
) -> None:
    out = ROOT / "build" / f"{name}-mock"
    out.mkdir(parents=True, exist_ok=True)
    exe = out / f"test_{name}"
    command: list[object] = [
        host_compiler(), "-std=c11", "-Wall", "-Wextra", "-Werror", "-pedantic",
    ]
    for include_dir in include_dirs:
        command.extend(("-I", include_dir))
    command.extend((*sources, "-o", exe))
    run(command)
    run([exe])


def q35_mock() -> None:
    compile_host_mock(
        "q35",
        (ROOT / "tests/q35_mock", ROOT / "include", ROOT / "targets/pic18f56q35"),
        (
            ROOT / "src/core/adc_math.c",
            ROOT / "src/core/time.c",
            ROOT / "targets/pic18f56q35/q35_platform.c",
            ROOT / "targets/pic18f56q35/q35_hal.c",
            ROOT / "tests/q35_mock/mock_regs.c",
            ROOT / "tests/q35_mock/test_q35.c",
        ),
    )


def ck_mock() -> None:
    compile_host_mock(
        "ck",
        (ROOT / "tests/ck_mock", ROOT / "include", ROOT / "targets/dspic33ck256mp508"),
        (
            ROOT / "src/core/adc_math.c",
            ROOT / "src/core/time.c",
            ROOT / "targets/dspic33ck256mp508/ck_platform.c",
            ROOT / "targets/dspic33ck256mp508/ck_hal.c",
            ROOT / "tests/ck_mock/mock_regs.c",
            ROOT / "tests/ck_mock/test_ck.c",
        ),
    )


def ak_mock() -> None:
    compile_host_mock(
        "ak",
        (ROOT / "tests/ak_mock", ROOT / "include", ROOT / "targets/dspic33ak128mc105"),
        (
            ROOT / "src/core/adc_math.c",
            ROOT / "src/core/time.c",
            ROOT / "targets/dspic33ak128mc105/ak_platform.c",
            ROOT / "targets/dspic33ak128mc105/ak_hal.c",
            ROOT / "tests/ak_mock/mock_regs.c",
            ROOT / "tests/ak_mock/test_ak.c",
        ),
    )


def pic32cm_mock() -> None:
    compile_host_mock(
        "pic32cm",
        (ROOT / "tests/pic32cm_mock", ROOT / "include"),
        (
            ROOT / "src/core/adc_math.c",
            ROOT / "src/core/time.c",
            ROOT / "tests/pic32cm_mock/mock_adapter.c",
            ROOT / "tests/pic32cm_mock/mock_regs.c",
            ROOT / "tests/pic32cm_mock/test_pic32cm.c",
        ),
    )


def arm_compat() -> None:
    common_includes = (
        ROOT / "include",
        ROOT / "tests/compat",
    )
    common_sources = (
        ROOT / "src/core/time.c",
        ROOT / "tests/compat/mock_native.c",
    )
    compile_host_mock(
        "cmsis_driver_compat",
        (*common_includes, ROOT / "compat/cmsis-driver/include"),
        (
            *common_sources,
            ROOT / "compat/cmsis-driver/src/mcu_hal_cmsis_driver.c",
            ROOT / "tests/compat/test_cmsis_driver.c",
        ),
    )
    compile_host_mock(
        "stm32_hal_compat",
        (*common_includes, ROOT / "compat/stm32-hal/include"),
        (
            *common_sources,
            ROOT / "compat/stm32-hal/src/stm32_hal_compat.c",
            ROOT / "tests/compat/test_stm32_hal.c",
        ),
    )
    compile_host_mock(
        "stm32_hal_async_compat",
        (*common_includes, ROOT / "compat/stm32-hal/include"),
        (
            *common_sources,
            ROOT / "compat/stm32-hal/src/stm32_hal_compat.c",
            ROOT / "tests/compat/test_stm32_hal_async.c",
        ),
    )

    syntax_out = ROOT / "build" / "arm-compat-syntax"
    syntax_out.mkdir(parents=True, exist_ok=True)
    compiler = host_compiler()
    syntax_units = (
        (
            "cmsis_header_aliases",
            (ROOT / "include", ROOT / "compat/cmsis-driver/include"),
            ROOT / "tests/compat/test_cmsis_header_aliases.c",
        ),
        (
            "stm32_header_aliases",
            (ROOT / "include", ROOT / "compat/stm32-hal/include"),
            ROOT / "tests/compat/test_stm32_header_aliases.c",
        ),
        (
            "cmsis_migration_example",
            (ROOT / "include", ROOT / "compat/cmsis-driver/include"),
            ROOT / "examples/migration/cmsis_driver_example.c",
        ),
        (
            "stm32_migration_example",
            (ROOT / "include", ROOT / "compat/stm32-hal/include"),
            ROOT / "examples/migration/stm32_blocking_example.c",
        ),
    )
    for name, includes, source in syntax_units:
        run([
            compiler, "-std=c11", "-Wall", "-Wextra", "-Werror", "-pedantic",
            *("-I" + str(path) for path in includes),
            "-c", source,
            "-o", syntax_out / f"{name}.o",
        ])


def compat_include_args() -> tuple[str, ...]:
    return (
        "-I" + str(ROOT / "compat/cmsis-driver/include"),
        "-I" + str(ROOT / "compat/stm32-hal/include"),
    )


def compat_sources(*, pwm_supported: bool = False) -> tuple[pathlib.Path, ...]:
    sources: list[pathlib.Path] = []
    if not pwm_supported:
        sources.append(ROOT / "src/core/pwm_unsupported.c")
    sources.extend((
        ROOT / "compat/cmsis-driver/src/mcu_hal_cmsis_driver.c",
        ROOT / "compat/stm32-hal/src/stm32_hal_compat.c",
    ))
    return tuple(sources)


def doctor() -> None:
    print("root:", ROOT)
    for executable in ("cc", "gcc", "clang", "python3", "make"):
        print(f"{executable}:", shutil.which(executable) or "NOT FOUND")
    for variable in (
        "XC8_ROOT", "PIC18F_Q_DFP_ROOT",
        "XCDSC_ROOT", "DSPIC33CK_MP_DFP_ROOT", "DSPIC33AK_MC_DFP_ROOT",
        "XC32_ROOT", "PIC32CM_JH_DFP_ROOT", "PIC32CM_MC_DFP_ROOT",
        "PIC32CM_GC00_DFP_ROOT",
    ):
        print(f"{variable}:", os.getenv(variable, "NOT SET"))


def find_tool(root: pathlib.Path, names: Sequence[str]) -> pathlib.Path:
    candidates = [root / "bin" / name for name in names]
    for pattern in ("*bin2hex*", "*objcopy*"):
        candidates.extend(sorted((root / "bin").glob(pattern)))
    tool = next((path for path in candidates if path.is_file()), None)
    if tool is None:
        raise SystemExit(f"tool {names} not found under: {root / 'bin'}")
    return tool


def find_compiler_pack_dir(pack_root: pathlib.Path, names: Sequence[str]) -> pathlib.Path:
    direct = [pack_root / name for name in names]
    for path in direct:
        if path.is_dir():
            return path
    for name in names:
        found = next((path for path in pack_root.rglob(name) if path.is_dir()), None)
        if found is not None:
            return found
    raise SystemExit(f"compiler support directory {names} not found under: {pack_root}")


def resolve_q35_toolchain() -> tuple[pathlib.Path, pathlib.Path]:
    xcroot = os.getenv("XC8_ROOT")
    dfp_root = os.getenv("PIC18F_Q_DFP_ROOT")
    if not xcroot or not dfp_root:
        raise SystemExit("set XC8_ROOT and PIC18F_Q_DFP_ROOT")
    compiler = pathlib.Path(xcroot) / "bin" / "xc8-cc"
    if not compiler.is_file():
        raise SystemExit(f"xc8-cc not found: {compiler}")
    pack_dir = pathlib.Path(dfp_root) / "xc8"
    if not pack_dir.is_dir():
        raise SystemExit(f"DFP xc8 directory not found: {pack_dir}")
    return compiler, pack_dir


def resolve_dsc_toolchain(
    dfp_env: str,
    linker_name: str,
) -> tuple[pathlib.Path, pathlib.Path, pathlib.Path, pathlib.Path]:
    compiler_root = os.getenv("XCDSC_ROOT")
    dfp_root = os.getenv(dfp_env)
    if not compiler_root or not dfp_root:
        raise SystemExit(f"set XCDSC_ROOT and {dfp_env}")

    root = pathlib.Path(compiler_root)
    compiler = next((root / "bin" / name for name in ("xc-dsc-gcc", "xc-dsc-gcc.exe")
                     if (root / "bin" / name).is_file()), None)
    if compiler is None:
        raise SystemExit(f"xc-dsc-gcc[.exe] not found under: {root / 'bin'}")
    pack_root = pathlib.Path(dfp_root)
    pack_dir = find_compiler_pack_dir(pack_root, ("xc-dsc", "xc16"))
    bin2hex = find_tool(root, ("xc-dsc-bin2hex", "xc16-bin2hex"))
    linker_script = next(pack_dir.rglob(linker_name), None)
    if linker_script is None or not linker_script.is_file():
        raise SystemExit(f"{linker_name} not found under: {pack_dir}")
    return compiler, pack_dir, bin2hex, linker_script


def resolve_xc32_toolchain(
    target: Pic32cmTarget,
) -> tuple[pathlib.Path, pathlib.Path, pathlib.Path, pathlib.Path, pathlib.Path, pathlib.Path]:
    compiler_root = os.getenv("XC32_ROOT")
    dfp_root = os.getenv(target.dfp_env)
    if not compiler_root or not dfp_root:
        raise SystemExit(f"set XC32_ROOT and {target.dfp_env}")

    root = pathlib.Path(compiler_root)
    compiler = root / "bin" / "xc32-gcc"
    if not compiler.is_file():
        raise SystemExit(f"xc32-gcc not found: {compiler}")
    bin2hex = find_tool(root, ("xc32-bin2hex",))
    pack_root = pathlib.Path(dfp_root)
    xc32_dir = pack_root / "xc32"
    if not xc32_dir.is_dir():
        raise SystemExit(f"DFP xc32 directory not found: {xc32_dir}")

    linker_script = next(pack_root.rglob(f"{target.device}.ld"), None)
    startup = next(
        (path for path in pack_root.rglob(f"startup_{target.device.lower()}.c")
         if "xc32" in path.parts),
        None,
    )
    system_source = next(
        (path for path in pack_root.rglob(f"system_{target.device.lower()}.c")
         if "gcc" in path.parts and "armcc" not in path.parts and "iar" not in path.parts),
        None,
    )
    for label, path in (
        ("linker script", linker_script),
        ("startup source", startup),
        ("system source", system_source),
    ):
        if path is None or not path.is_file():
            raise SystemExit(f"{label} for {target.device} not found under: {pack_root}")
    return compiler, pack_root, bin2hex, linker_script, startup, system_source


def write_build_evidence(
    out: pathlib.Path,
    *,
    target: str,
    compiler: pathlib.Path,
    expected_compiler_version: str,
    pack_dir: pathlib.Path,
    expected_pack_name: str,
    expected_pack_version: str,
    artifacts: Iterable[pathlib.Path],
    target_mock_scope: str,
    target_compile_scope: str,
    authority_inputs: Iterable[pathlib.Path] = (),
) -> pathlib.Path:
    inventory = source_inventory()
    smoke_passed = _SMOKE_INVENTORY is not None and _SMOKE_INVENTORY == inventory
    test_state = "passed" if smoke_passed else "not_run"
    require_artifacts(artifacts := tuple(artifacts))
    compiler_identity = capture([compiler, "--version"])
    artifact_entries = [
        {
            "path": path.relative_to(ROOT).as_posix(),
            "size": path.stat().st_size,
            "sha256": sha256(path),
        }
        for path in artifacts
    ]
    authority_entries = [
        {
            "path": str(path),
            "size": path.stat().st_size,
            "sha256": sha256(path),
        }
        for path in authority_inputs
    ]

    evidence = {
        "schema_version": 3,
        "generated_utc": datetime.now(timezone.utc).isoformat(),
        "repository": os.getenv("GITHUB_REPOSITORY"),
        "commit": os.getenv("GITHUB_SHA"),
        "target": target,
        "gate": ("PREHIL_STATIC_READY_FOR_HARDWARE" if smoke_passed
                 else "EXACT_DEVICE_COMPILE_LINK_ONLY"),
        "compiler": {
            "path": str(compiler),
            "identity": compiler_identity,
            "expected_version": expected_compiler_version,
        },
        "device_family_pack": {
            "compiler_path": str(pack_dir),
            "expected_name": expected_pack_name,
            "expected_version": expected_pack_version,
        },
        "authority_inputs": authority_entries,
        "artifacts": artifact_entries,
        "source_inventory": inventory,
        "scope": {
            "host_semantics": test_state,
            target_mock_scope: test_state,
            target_compile_scope: "passed",
            "arm_migration_compatibility": test_state,
            "target_pwm_register_mock": "not_run",
            "flash_hil_electrical_timing": "not_run",
        },
    }
    evidence_path = out / "build-evidence.json"
    evidence_path.write_text(
        json.dumps(evidence, indent=2, sort_keys=True) + "\n",
        encoding="utf-8",
    )
    return evidence_path


def require_artifacts(paths: Iterable[pathlib.Path]) -> None:
    paths = tuple(paths)
    if not paths:
        raise SystemExit("artifact list must not be empty")
    for path in paths:
        if not path.is_file() or path.stat().st_size == 0:
            raise SystemExit(f"{path.name} missing or empty")


def build_q35() -> pathlib.Path:
    compiler, pack_dir = resolve_q35_toolchain()
    out = ROOT / "build" / "q35"
    out.mkdir(parents=True, exist_ok=True)
    elf = out / "q35_hal.elf"
    sources = (
        ROOT / "targets/pic18f56q35/q35_config_bits.c",
        ROOT / "targets/pic18f56q35/q35_platform.c",
        ROOT / "targets/pic18f56q35/q35_hal.c",
        ROOT / "src/core/adc_math.c",
        ROOT / "src/core/time.c",
        *compat_sources(),
        ROOT / "targets/pic18f56q35/q35_smoke_main.c",
    )
    run([
        compiler, "-mcpu=18F56Q35", f"-mdfp={pack_dir}",
        "-I" + str(ROOT / "include"),
        "-I" + str(ROOT / "targets/pic18f56q35"),
        *compat_include_args(),
        *sources, "-o", elf,
    ])
    hex_file = out / "q35_hal.hex"
    require_artifacts((elf, hex_file))
    return write_build_evidence(
        out,
        target="PIC18F56Q35",
        compiler=compiler,
        expected_compiler_version=os.getenv("XC8_VERSION", "4.00"),
        pack_dir=pack_dir,
        expected_pack_name="Microchip.PIC18F-Q_DFP",
        expected_pack_version=os.getenv("PIC18F_Q_DFP_VERSION", "1.30.487"),
        artifacts=(elf, hex_file),
        target_mock_scope="q35_register_mock",
        target_compile_scope="xc8_compile_link",
    )


def build_dsc_target(
    *,
    key: str,
    device: str,
    target_dir: str,
    prefix: str,
    dfp_env: str,
    linker_name: str,
    pack_name: str,
    pack_version_env: str,
    pack_version_default: str,
) -> pathlib.Path:
    compiler, pack_dir, bin2hex, linker_script = resolve_dsc_toolchain(
        dfp_env, linker_name,
    )
    out = ROOT / "build" / key
    out.mkdir(parents=True, exist_ok=True)
    elf = out / f"{key}_hal.elf"
    hex_file = out / f"{key}_hal.hex"
    elf.unlink(missing_ok=True)
    hex_file.unlink(missing_ok=True)
    target = ROOT / "targets" / target_dir
    pwm_supported = key == "ck"
    sources = (
        target / f"{prefix}_config_bits.c",
        target / f"{prefix}_platform.c",
        target / f"{prefix}_hal.c",
        *((target / f"{prefix}_pwm.c",) if pwm_supported else ()),
        ROOT / "src/core/adc_math.c",
        *((ROOT / "src/core/pwm_math.c",) if pwm_supported else ()),
        ROOT / "src/core/time.c",
        *compat_sources(pwm_supported=pwm_supported),
        target / f"{prefix}_smoke_main.c",
    )
    run([
        compiler, f"-mcpu={device}", f"-mdfp={pack_dir}",
        "-T", linker_script,
        "-I" + str(ROOT / "include"),
        "-I" + str(target),
        *compat_include_args(),
        *sources, "-o", elf,
    ])
    run([bin2hex, f"-mdfp={pack_dir}", elf])
    require_artifacts((elf, hex_file))
    return write_build_evidence(
        out,
        target=device,
        compiler=compiler,
        expected_compiler_version=os.getenv("XCDSC_VERSION", "4.00"),
        pack_dir=pack_dir,
        expected_pack_name=pack_name,
        expected_pack_version=os.getenv(pack_version_env, pack_version_default),
        artifacts=(elf, hex_file),
        target_mock_scope=f"{key}_register_mock",
        target_compile_scope="xc_dsc_compile_link",
        authority_inputs=(linker_script,),
    )


def build_ck() -> pathlib.Path:
    return build_dsc_target(
        key="ck", device="33CK256MP508",
        target_dir="dspic33ck256mp508", prefix="ck",
        dfp_env="DSPIC33CK_MP_DFP_ROOT",
        linker_name="p33CK256MP508.gld",
        pack_name="Microchip.dsPIC33CK-MP_DFP",
        pack_version_env="DSPIC33CK_MP_DFP_VERSION",
        pack_version_default="1.16.521",
    )


def build_ak() -> pathlib.Path:
    return build_dsc_target(
        key="ak", device="33AK128MC105",
        target_dir="dspic33ak128mc105", prefix="ak",
        dfp_env="DSPIC33AK_MC_DFP_ROOT",
        linker_name="p33AK128MC105.gld",
        pack_name="Microchip.dsPIC33AK-MC_DFP",
        pack_version_env="DSPIC33AK_MC_DFP_VERSION",
        pack_version_default="1.6.272",
    )


def build_pic32cm(key: str) -> pathlib.Path:
    target = PIC32CM_TARGETS[key]
    compiler, pack_root, bin2hex, linker, startup, system_source = \
        resolve_xc32_toolchain(target)
    out = ROOT / "build" / key
    out.mkdir(parents=True, exist_ok=True)
    elf = out / f"{key}_hal.elf"
    hex_file = out / f"{key}_hal.hex"
    elf.unlink(missing_ok=True)
    hex_file.unlink(missing_ok=True)
    target_path = ROOT / "targets" / target.target_dir
    pwm_supported = key == "mc"
    sources = (
        system_source,
        target_path / f"{target.prefix}_platform.c",
        target_path / f"{target.prefix}_hal.c",
        ROOT / "src/core/adc_math.c",
        *((ROOT / "src/core/pwm_math.c",) if pwm_supported else ()),
        ROOT / "src/core/time.c",
        *compat_sources(pwm_supported=pwm_supported),
        target_path / f"{target.prefix}_smoke_main.c",
    )
    run([
        compiler,
        f"-mprocessor={target.device}",
        f"-mdfp={pack_root}",
        "-I" + str(ROOT / "include"),
        "-I" + str(target_path),
        *compat_include_args(),
        *sources,
        "-o", elf,
    ])
    run([bin2hex, elf])
    require_artifacts((elf, hex_file))
    return write_build_evidence(
        out,
        target=target.device,
        compiler=compiler,
        expected_compiler_version=os.getenv("XC32_VERSION", "6.00"),
        pack_dir=pack_root,
        expected_pack_name=target.pack_name,
        expected_pack_version=os.getenv(
            target.pack_version_env, target.pack_version_default,
        ),
        artifacts=(elf, hex_file),
        target_mock_scope="pic32cm_register_mock",
        target_compile_scope="xc32_compile_link",
        authority_inputs=(linker, startup, system_source),
    )


def write_actual_migration_evidence(
    path: pathlib.Path,
    *,
    migration: str,
    source_device: str,
    target_device: str,
    base_evidence: pathlib.Path,
    declared_gaps: Sequence[str],
) -> pathlib.Path:
    evidence = json.loads(base_evidence.read_text(encoding="utf-8"))
    evidence["gate"] = "ACTUAL_MIGRATION_VENDOR_STATIC"
    evidence["migration"] = {
        "id": migration,
        "source_device": source_device,
        "target_device": target_device,
        "application_compile_link": "passed",
        "declared_gaps": list(declared_gaps),
        "board_hil": "not_run",
        "performance_equivalence": "not_assessed_requires_fae",
    }
    path.write_text(json.dumps(evidence, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    return path


def build_pic32cm_actual_migration(key: str, source_device: str) -> pathlib.Path:
    target = PIC32CM_TARGETS["mc"]
    compiler, pack_root, bin2hex, linker, startup, system_source = resolve_xc32_toolchain(target)
    app = ROOT / "examples/migration/actual" / key
    out = ROOT / "build/actual-migrations" / key
    out.mkdir(parents=True, exist_ok=True)
    elf = out / f"{key}.elf"
    hex_file = out / f"{key}.hex"
    elf.unlink(missing_ok=True)
    hex_file.unlink(missing_ok=True)
    target_path = ROOT / "targets" / target.target_dir
    sources = (
        system_source,
        target_path / "mc_platform.c",
        target_path / "mc_hal.c",
        ROOT / "src/core/adc_math.c",
        ROOT / "src/core/pwm_math.c",
        ROOT / "src/core/time.c",
        *compat_sources(pwm_supported=True),
        app / "migration_platform.c",
        app / "main.c",
    )
    run([
        compiler, f"-mprocessor={target.device}", f"-mdfp={pack_root}",
        "-I" + str(ROOT / "include"),
        "-I" + str(target_path),
        "-I" + str(app),
        *compat_include_args(),
        *sources, "-o", elf,
    ])
    run([bin2hex, elf])
    require_artifacts((elf, hex_file))
    base = write_build_evidence(
        out,
        target=target.device,
        compiler=compiler,
        expected_compiler_version=os.getenv("XC32_VERSION", "6.00"),
        pack_dir=pack_root,
        expected_pack_name=target.pack_name,
        expected_pack_version=os.getenv(target.pack_version_env, target.pack_version_default),
        artifacts=(elf, hex_file),
        target_mock_scope="pic32cm_register_mock",
        target_compile_scope="xc32_actual_migration_compile_link",
        authority_inputs=(linker, startup, system_source),
    )
    gaps = (
        "STM32 clock/MSP/pin/instance glue replaced by explicit Microchip bindings",
        "STM32 IWDG prescaler/reload semantics are not portable",
        "board HIL and performance equivalence remain open",
    ) if source_device == "STM32F446RET6" else (
        "service-driven IT is not hardware interrupt latency equivalence",
        "STM32 ADC calibration/I2C filter/IWDG policy require adaptation",
        "board HIL and performance equivalence remain open",
    )
    return write_actual_migration_evidence(
        out / "migration-evidence.json",
        migration=key,
        source_device=source_device,
        target_device=target.device,
        base_evidence=base,
        declared_gaps=gaps,
    )


def build_ck_actual_migration() -> pathlib.Path:
    key = "stm32g474ret6-to-dspic33ck256mp508"
    source_device = "STM32G474RET6"
    device = "33CK256MP508"
    compiler, pack_dir, bin2hex, linker_script = resolve_dsc_toolchain(
        "DSPIC33CK_MP_DFP_ROOT", "p33CK256MP508.gld",
    )
    target = ROOT / "targets/dspic33ck256mp508"
    app = ROOT / "examples/migration/actual" / key
    out = ROOT / "build/actual-migrations" / key
    out.mkdir(parents=True, exist_ok=True)
    elf = out / f"{key}.elf"
    hex_file = out / f"{key}.hex"
    elf.unlink(missing_ok=True)
    hex_file.unlink(missing_ok=True)
    sources = (
        target / "ck_config_bits.c",
        target / "ck_platform.c",
        target / "ck_hal.c",
        target / "ck_pwm.c",
        ROOT / "src/core/adc_math.c",
        ROOT / "src/core/pwm_math.c",
        ROOT / "src/core/time.c",
        *compat_sources(pwm_supported=True),
        app / "migration_platform.c",
        app / "main.c",
    )
    run([
        compiler, f"-mcpu={device}", f"-mdfp={pack_dir}", "-T", linker_script,
        "-I" + str(ROOT / "include"),
        "-I" + str(target),
        "-I" + str(app),
        *compat_include_args(),
        *sources, "-o", elf,
    ])
    run([bin2hex, f"-mdfp={pack_dir}", elf])
    require_artifacts((elf, hex_file))
    base = write_build_evidence(
        out,
        target=device,
        compiler=compiler,
        expected_compiler_version=os.getenv("XCDSC_VERSION", "4.00"),
        pack_dir=pack_dir,
        expected_pack_name="Microchip.dsPIC33CK-MP_DFP",
        expected_pack_version=os.getenv("DSPIC33CK_MP_DFP_VERSION", "1.16.521"),
        artifacts=(elf, hex_file),
        target_mock_scope="ck_register_mock",
        target_compile_scope="xc_dsc_actual_migration_compile_link",
        authority_inputs=(linker_script,),
    )
    return write_actual_migration_evidence(
        out / "migration-evidence.json",
        migration=key,
        source_device=source_device,
        target_device=device,
        base_evidence=base,
        declared_gaps=(
            "ADC circular DMA was adapted to service-driven single samples",
            "complementary PWM, dead time and fault input remain unresolved",
            "board HIL, motor stability and performance equivalence remain open",
        ),
    )


def build_actual_migration(key: str) -> pathlib.Path:
    names = {
        "f446-mc": "stm32f446ret6-to-pic32cm1216mc00048",
        "l476-mc": "stm32l476rgt6-to-pic32cm1216mc00048",
        "g474-ck": "stm32g474ret6-to-dspic33ck256mp508",
    }
    if key not in names:
        raise ValueError(key)
    invalidate_build_outputs(ROOT / "build/actual-migrations" / names[key], names[key])
    if key == "f446-mc":
        return build_pic32cm_actual_migration(
            "stm32f446ret6-to-pic32cm1216mc00048", "STM32F446RET6")
    if key == "l476-mc":
        return build_pic32cm_actual_migration(
            "stm32l476rgt6-to-pic32cm1216mc00048", "STM32L476RGT6")
    if key == "g474-ck":
        return build_ck_actual_migration()
    raise ValueError(key)


def verify_all() -> None:
    verify_q35()
    verify_ck()
    verify_ak()
    verify_pic32cm()


def smoke() -> None:
    global _SMOKE_INVENTORY
    _SMOKE_INVENTORY = None
    host()
    arm_compat()
    verify_all()
    q35_mock()
    ck_mock()
    ak_mock()
    pic32cm_mock()
    run([sys.executable, "-m", "unittest", "discover", "-s",
         ROOT / "tests/authority", "-v"])
    _SMOKE_INVENTORY = source_inventory()


def invalidate_build_outputs(out: pathlib.Path, stem: str) -> None:
    """Invalidate old success before even resolving a compiler or DFP."""
    for name in (f"{stem}.elf", f"{stem}.hex", "build-evidence.json",
                 "migration-evidence.json"):
        (out / name).unlink(missing_ok=True)


def build_target(target: str) -> pathlib.Path:
    invalidate_build_outputs(ROOT / "build" / target, f"{target}_hal")
    if target == "q35":
        return build_q35()
    if target == "ck":
        return build_ck()
    if target == "ak":
        return build_ak()
    return build_pic32cm(target)


def gate(target: str) -> None:
    invalidate_build_outputs(ROOT / "build" / target, f"{target}_hal")
    smoke()
    evidence = build_target(target)
    recorded = json.loads(evidence.read_text(encoding="utf-8"))
    if recorded.get("gate") != "PREHIL_STATIC_READY_FOR_HARDWARE":
        raise SystemExit("source changed after smoke; static gate not authorized")
    print(f"PREHIL_STATIC_READY_FOR_HARDWARE[{target}]: PASS")
    print("evidence:", evidence)


def main() -> None:
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest="cmd", required=True)
    sub.add_parser("doctor")
    sub.add_parser("host")
    sub.add_parser("arm-compat")
    sub.add_parser("verify")
    for target in TARGETS:
        sub.add_parser(f"verify-{target}")
    sub.add_parser("q35-mock")
    sub.add_parser("ck-mock")
    sub.add_parser("ak-mock")
    sub.add_parser("pic32cm-mock")
    sub.add_parser("smoke")
    build = sub.add_parser("build")
    build.add_argument("target", choices=TARGETS)
    gate_parser = sub.add_parser("gate")
    gate_parser.add_argument("target", choices=TARGETS)
    migration_build = sub.add_parser("build-actual-migration")
    migration_build.add_argument("migration", choices=ACTUAL_MIGRATIONS)
    args = parser.parse_args()

    commands = {
        "doctor": doctor,
        "host": host,
        "arm-compat": arm_compat,
        "verify": verify_all,
        "verify-q35": verify_q35,
        "verify-ck": verify_ck,
        "verify-ak": verify_ak,
        "verify-jh": verify_pic32cm,
        "verify-mc": verify_pic32cm,
        "verify-gc": verify_pic32cm,
        "q35-mock": q35_mock,
        "ck-mock": ck_mock,
        "ak-mock": ak_mock,
        "pic32cm-mock": pic32cm_mock,
        "smoke": smoke,
    }
    if args.cmd in commands:
        commands[args.cmd]()
    elif args.cmd == "build":
        build_target(args.target)
    elif args.cmd == "gate":
        gate(args.target)
    elif args.cmd == "build-actual-migration":
        evidence = build_actual_migration(args.migration)
        print("actual migration evidence:", evidence)


if __name__ == "__main__":
    main()
