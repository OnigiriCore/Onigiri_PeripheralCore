#!/usr/bin/env python3
"""Build real STM32 firmware for the representative migration trials.

The build uses the official STM32Cube repositories at fixed commits and the
Arm GNU bare-metal toolchain. It creates ELF, HEX, BIN, MAP and JSON evidence.
No board is flashed by this script.
"""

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

ROOT = pathlib.Path(__file__).resolve().parent
DEFAULT_OUT = ROOT / "build" / "firmware"
DEFAULT_CACHE = ROOT / "build" / "vendor"


@dataclass(frozen=True)
class Target:
    key: str
    example_dir: str
    device: str
    board: str
    repo: str
    commit: str
    board_path: str
    device_family: str
    hal_driver: str
    prefix: str
    device_macro: str
    startup_name: str
    system_name: str
    linker_name: str
    linker_path: str
    modules: tuple[str, ...]
    hal_units: tuple[str, ...]


TARGETS: dict[str, Target] = {
    "f446": Target(
        key="f446",
        example_dir="stm32f446ret6-blocking-control",
        device="STM32F446RET6",
        board="NUCLEO-F446RE",
        repo="https://github.com/STMicroelectronics/STM32CubeF4.git",
        commit="89e6d4466578bc9eab83de8fcd1e397ceb5e5cc9",
        board_path="Projects/STM32446E-Nucleo",
        device_family="STM32F4xx",
        hal_driver="STM32F4xx_HAL_Driver",
        prefix="stm32f4xx",
        device_macro="STM32F446xx",
        startup_name="startup_stm32f446xx.s",
        system_name="system_stm32f4xx.c",
        linker_name="STM32F446RETX_FLASH.ld",
        linker_path="Projects/STM32446E-Nucleo/Examples/GPIO/GPIO_IOToggle/STM32CubeIDE/STM32F446RETX_FLASH.ld",
        modules=(
            "HAL_ADC_MODULE_ENABLED",
            "HAL_CORTEX_MODULE_ENABLED",
            "HAL_DMA_MODULE_ENABLED",
            "HAL_FLASH_MODULE_ENABLED",
            "HAL_GPIO_MODULE_ENABLED",
            "HAL_I2C_MODULE_ENABLED",
            "HAL_IWDG_MODULE_ENABLED",
            "HAL_PWR_MODULE_ENABLED",
            "HAL_RCC_MODULE_ENABLED",
            "HAL_SPI_MODULE_ENABLED",
            "HAL_TIM_MODULE_ENABLED",
        ),
        hal_units=(
            "hal", "hal_adc", "hal_adc_ex", "hal_cortex", "hal_dma",
            "hal_dma_ex", "hal_flash", "hal_flash_ex", "hal_gpio",
            "hal_i2c", "hal_iwdg", "hal_pwr", "hal_pwr_ex", "hal_rcc",
            "hal_rcc_ex", "hal_spi", "hal_tim", "hal_tim_ex",
        ),
    ),
    "l476": Target(
        key="l476",
        example_dir="stm32l476rgt6-interrupt-sensor",
        device="STM32L476RGT6",
        board="NUCLEO-L476RG",
        repo="https://github.com/STMicroelectronics/STM32CubeL4.git",
        commit="71b07053b8550d74d413c86820bffc3e4b844c5f",
        board_path="Projects/NUCLEO-L476RG",
        device_family="STM32L4xx",
        hal_driver="STM32L4xx_HAL_Driver",
        prefix="stm32l4xx",
        device_macro="STM32L476xx",
        startup_name="startup_stm32l476xx.s",
        system_name="system_stm32l4xx.c",
        linker_name="STM32L476RGTX_FLASH.ld",
        linker_path="Projects/NUCLEO-L476RG/Examples/GPIO/GPIO_Demo/STM32CubeIDE/STM32L476RGTX_FLASH.ld",
        modules=(
            "HAL_ADC_MODULE_ENABLED",
            "HAL_CORTEX_MODULE_ENABLED",
            "HAL_DMA_MODULE_ENABLED",
            "HAL_FLASH_MODULE_ENABLED",
            "HAL_GPIO_MODULE_ENABLED",
            "HAL_I2C_MODULE_ENABLED",
            "HAL_IWDG_MODULE_ENABLED",
            "HAL_PWR_MODULE_ENABLED",
            "HAL_RCC_MODULE_ENABLED",
            "HAL_SPI_MODULE_ENABLED",
        ),
        hal_units=(
            "hal", "hal_adc", "hal_adc_ex", "hal_cortex", "hal_dma",
            "hal_dma_ex", "hal_flash", "hal_flash_ex", "hal_flash_ramfunc",
            "hal_gpio", "hal_i2c", "hal_i2c_ex", "hal_iwdg", "hal_pwr",
            "hal_pwr_ex", "hal_rcc", "hal_rcc_ex", "hal_spi", "hal_spi_ex",
        ),
    ),
    "g474": Target(
        key="g474",
        example_dir="stm32g474ret6-motor-control",
        device="STM32G474RET6",
        board="NUCLEO-G474RE",
        repo="https://github.com/STMicroelectronics/STM32CubeG4.git",
        commit="140db648b016ba49b05ca790b5b66e3477807839",
        board_path="Projects/NUCLEO-G474RE",
        device_family="STM32G4xx",
        hal_driver="STM32G4xx_HAL_Driver",
        prefix="stm32g4xx",
        device_macro="STM32G474xx",
        startup_name="startup_stm32g474xx.s",
        system_name="system_stm32g4xx.c",
        linker_name="STM32G474RETX_FLASH.ld",
        linker_path="Projects/NUCLEO-G474RE/Examples/GPIO/GPIO_IOToggle/STM32CubeIDE/STM32G474RETX_FLASH.ld",
        modules=(
            "HAL_ADC_MODULE_ENABLED",
            "HAL_CORTEX_MODULE_ENABLED",
            "HAL_DMA_MODULE_ENABLED",
            "HAL_FLASH_MODULE_ENABLED",
            "HAL_GPIO_MODULE_ENABLED",
            "HAL_PWR_MODULE_ENABLED",
            "HAL_RCC_MODULE_ENABLED",
            "HAL_SPI_MODULE_ENABLED",
            "HAL_TIM_MODULE_ENABLED",
        ),
        hal_units=(
            "hal", "hal_adc", "hal_adc_ex", "hal_cortex", "hal_dma",
            "hal_dma_ex", "hal_flash", "hal_flash_ex", "hal_flash_ramfunc",
            "hal_gpio", "hal_pwr", "hal_pwr_ex", "hal_rcc", "hal_rcc_ex",
            "hal_spi", "hal_spi_ex", "hal_tim", "hal_tim_ex",
        ),
    ),
}


def run(command: Sequence[object], *, cwd: pathlib.Path | None = None) -> None:
    rendered = [str(item) for item in command]
    print("+", " ".join(rendered), flush=True)
    subprocess.run(rendered, cwd=cwd, check=True)


def capture(command: Sequence[object], *, cwd: pathlib.Path | None = None) -> str:
    rendered = [str(item) for item in command]
    print("+", " ".join(rendered), flush=True)
    result = subprocess.run(
        rendered,
        cwd=cwd,
        check=True,
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
    )
    return result.stdout.strip()


def sha256(path: pathlib.Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()

def require_tool(name: str) -> str:
    path = shutil.which(name)
    if path is None:
        raise SystemExit(f"required tool not found: {name}")
    return path


def ensure_cube(target: Target, cache_root: pathlib.Path) -> pathlib.Path:
    repo_root = cache_root / target.key / "cube"
    marker = repo_root / ".mcu-hal-cube-commit"
    if marker.is_file() and marker.read_text(encoding="utf-8").strip() == target.commit:
        return repo_root

    shutil.rmtree(repo_root, ignore_errors=True)
    repo_root.parent.mkdir(parents=True, exist_ok=True)
    run(["git", "init", str(repo_root)])
    run(["git", "-C", repo_root, "remote", "add", "origin", target.repo])
    run(["git", "-C", repo_root, "sparse-checkout", "init", "--cone"])
    sparse_paths = (
        "Drivers/CMSIS/Include",
        f"Drivers/CMSIS/Device/ST/{target.device_family}",
        f"Drivers/{target.hal_driver}",
        target.board_path,
    )
    run(["git", "-C", repo_root, "sparse-checkout", "set", *sparse_paths])
    run([
        "git", "-C", repo_root, "fetch", "--depth", "1", "--filter=blob:none",
        "origin", target.commit,
    ])
    run(["git", "-C", repo_root, "checkout", "--detach", "FETCH_HEAD"])
    run([
        "git", "-C", repo_root, "submodule", "update", "--init", "--depth", "1",
        "--", f"Drivers/CMSIS/Device/ST/{target.device_family}",
        f"Drivers/{target.hal_driver}",
    ])
    marker.write_text(target.commit + "\n", encoding="utf-8")
    return repo_root


def unique_path(
    root: pathlib.Path,
    name: str,
    label: str,
    preferred_fragment: str | None = None,
) -> pathlib.Path:
    matches = sorted(path for path in root.rglob(name) if path.is_file())
    if not matches:
        raise SystemExit(f"{Label} not found: {name} under {root}")
    preferred = (
        [path for path in matches if preferred_fragment in path.as_posix()]
        if preferred_fragment is not None
        else []
    )
    candidates = preferred or matches
    if len(candidates) > 1:
        # Identical board projects commonly carry identical linker scripts.
        hashes = {sha256(path) for path in candidates}
        if len(hashes) != 1:
            listing = "\n".join(str(path) for path in candidates[:20])
            raise SystemExit(f"ambiguous {label} {name}:\n{listing}")
    return candidates[0]


def hal_source_paths(target: Target, cube: pathlib.Path) -> list[pathlib.Path]:
    source_root = cube / "Drivers" / target.hal_driver / "Src"
    sources: list[pathlib.Path] = []
    missing: list[str] = []
    for unit in target.hal_units:
        path = source_root / f"{target.prefix}_{unit}.c"
        if path.is_file():
            sources.append(path)
        elif unit in {"hal_dma_ex", "hal_flash_ramfunc", "hal_i2c_ex", "hal_spi_ex"}:
            continue
        else:
            missing.append(path.name)
    if missing:
        raise SystemExit(f"missing required HAL source(s): {', '.join(missing)}")
    return sources


def object_name(source: pathlib.Path) -> str:
    digest = hashlib.sha1(str(source).encode("utf-8"), usedforsecurity=False).hexdigest()[:10]
    return f"{source.stem}-{digest}.o"


def build(target: Target, out_root: pathlib.Path, cache_root: pathlib.Path) -> pathlib.Path:
    gcc = pathlib.Path(require_tool("arm-none-eabi-gcc"))
    objcopy = pathlib.Path(require_tool("arm-none-eabi-objcopy"))
    size_tool = pathlib.Path(require_tool("arm-none-eabi-size"))
    cube = ensure_cube(target, cache_root)

    firmware_dir = ROOT / target.example_dir / "firmware"
    application = firmware_dir / "main.c"
    if not application.is_file():
        raise SystemExit(f"firmware source missing: {application}")

    device_root = cube / "Drivers" / "CMSIS" / "Device" / "ST" / target.device_family
    hal_root = cube / "Drivers" / target.hal_driver
    system_source = unique_path(device_root, target.system_name, "system source")
    startup_source = unique_path(
        device_root, target.startup_name, "startup source", "/Source/Templates/gcc/"
    )
    linker_script = cube / target.linker_path
    if not linker_script.is_file():
        raise SystemExit(f"exact linker script not found: {target.linker_path}")

    out = out_root / target.key
    objects = out / "obj"
    generated = out / "generated"
    shutil.rmtree(out, ignore_errors=True)
    objects.mkdir(parents=True)
    generated.mkdir(parents=True)

    config_template = hal_root / "Inc" / f"{target.prefix}_hal_conf_template.h"
    config_header = generated / f"{target.prefix}_hal_conf.h"
    shutil.copyfile(config_template, config_header)

    cpu_flags = (
        "-mcpu=cortex-m4",
        "-mthumb",
        "-mfpu=fpv4-sp-d16",
        "-mfloat-abi=hard",
    )
    defines = ("USE_HAL_DRIVER", target.device_macro, *target.modules)
    includes = (
        generated,
        firmware_dir,
        cube / "Drivers" / "CMSIS" / "Include",
        device_root / "Include",
        hal_root / "Inc",
        hal_root / "Inc" / "Legacy",
    )
    common = (
        *cpu_flags,
        "-Os",
        "-g3",
        "-ffunction-sections",
        "-fdata-sections",
        "-fno-common",
        "-fstack-usage",
        "-Wall",
        "-Wextra",
        "-Wno-unused-parameter",
        "-Wno-missing-field-initializers",
    )
    define_args = tuple(f"-D{item}" for item in defines)
    include_args = tuple(f"-I{path}" for path in includes)

    sources: list[pathlib.Path] = [application, system_source, startup_source]
    sources.extend(hal_source_paths(target, cube))
    object_paths: list[pathlib.Path] = []
    for source in sources:
        obj = objects / object_name(source)
        command: list[object] = [gcc, *common, *define_args, *include_args]
        if source.suffix.lower() == ".s":
            command.extend(("-x", "assembler-with-cpp"))
        else:
            command.extend(("-std=gnu11", "-Wno-cast-align"))
        command.extend(("-c", source, "-o", obj))
        run(command)
        object_paths.append(obj)

    elf = out / f"{target.device}.elf"
    map_file = out / f"{target.device}.map"
    run([
        gcc,
        *cpu_flags,
        *object_paths,
        f"-T{linker_script}",
        "--specs=nano.specs",
        "--specs=nosys.specs",
        "-Wl,--gc-sections",
        f"-Wl,-Map={map_file}",
        "-Wl,--cref",
        "-Wl,--print-memory-usage",
        "-Wl,--start-group",
        "-lc",
        "-lm",
        "-Wl,--end-group",
        "-o",
        elf,
    ])

    hex_file = out / f"{target.device}.hex"
    bin_file = out / f"{target.device}.bin"
    run([objcopy, "-O", "ihex", elf, hex_file])
    run([objcopy, "-O", "binary", "-S", elf, bin_file])
    size_output = capture([size_tool, "-A", "-d", elf])
    compiler_identity = capture([gcc, "--version"])
    (out / "size.txt").write_text(size_output + "\n", encoding="utf-8")

    artifact_paths = (elf, hex_file, bin_file, map_file, out / "size.txt")
    evidence = {
        "schema_version": 1,
        "generated_utc": datetime.now(timezone.utc).isoformat(),
        "target_key": target.key,
        "device": target.device,
        "board": target.board,
        "source_fixture": target.example_dir,
        "build_result": "PASS",
        "toolchain": {
            "compiler": compiler_identity.splitlines()[0],
            "compiler_path": str(gcc),
        },
        "stm32cube": {
            "repository": target.repo,
            "commit": target.commit,
            "linker_script": linker_script.relative_to(cube).as_posix(),
            "startup_source": startup_source.relative_to(cube).as_posix(),
            "system_source": system_source.relative_to(cube).as_posix(),
        },
        "application_source": {
            "path": application.relative_to(ROOT).as_posix(),
            "size": application.stat().st_size,
            "sha256": sha256(application),
        },
        "artifacts": [
            {
                "path": path.name,
                "size": path.stat().st_size,
                "sha256": sha256(path),
            }
            for path in artifact_paths
        ],
        "performance_equivalence": "NOT_ASSESSED_REQUIRES_FAE",
        "board_hil": "NOT_RUN",
        "flash_programming": "NOT_RUN",
    }
    evidence_path = out / "build-evidence.json"
    evidence_path.write_text(json.dumps(evidence, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(f"STM32 firmware build [{target.key}]: PASS -> {elf}")
    return evidence_path


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("target", choices=(*TARGETS, "all"))
    parser.add_argument("--out", type=pathlib.Path, default=DEFAULT_OUT)
    parser.add_argument("--vendor-cache", type=pathlib.Path, default=DEFAULT_CACHE)
    args = parser.parse_args()

    selected: Iterable[Target]
    if args.target == "all":
        selected = TARGETS.values()
    else:
        selected = (TARGETS[args.target],)
    for target in selected:
        build(target, args.out.resolve(), args.vendor_cache.resolve())


if __name__ == "__main__":
    main()
