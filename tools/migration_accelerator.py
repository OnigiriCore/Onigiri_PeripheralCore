#!/usr/bin/env python3
"""Offline Migration Accelerator for STM32/CMSIS-to-Microchip assessments.

The tool deliberately uses only Python's standard library. It never uploads source,
never performs network access, and reports only technical migration evidence.
Source paths are included in technical reports only when explicitly requested.
"""
from __future__ import annotations

import argparse
import dataclasses
import datetime as dt
import fnmatch
import hashlib
import html
import json
import os
import pathlib
import re
import shutil
import sys
import tempfile
import textwrap
import zipfile
from collections import Counter, defaultdict
from typing import Any, Iterable, Mapping, Sequence

TOOL_NAME = "Onigiri PeripheralCore Migration Accelerator"
TOOL_VERSION = "0.1.0"
SCHEMA_VERSION = "1.2"
CLASS_ORDER = {
    "AUTO": 0,
    "AUTO_WITH_SERVICE": 1,
    "NEEDS_DMA_BACKEND": 2,
    "NEEDS_ADAPTATION": 3,
    "INSUFFICIENT_EVIDENCE": 4,
    "BLOCKED": 5,
}
CLASS_LABEL = {
    "AUTO": "Automatically portable",
    "AUTO_WITH_SERVICE": "Portable with async service",
    "NEEDS_DMA_BACKEND": "Requires a proven target DMA backend",
    "NEEDS_ADAPTATION": "Requires target adaptation",
    "BLOCKED": "Blocked by the current accelerator scope",
    "INSUFFICIENT_EVIDENCE": "Insufficient source evidence; not a portability result",
}
SEVERITY = {
    "AUTO": "info",
    "AUTO_WITH_SERVICE": "low",
    "NEEDS_DMA_BACKEND": "high",
    "NEEDS_ADAPTATION": "medium",
    "BLOCKED": "critical",
    "INSUFFICIENT_EVIDENCE": "high",
}
TEXT_EXTENSIONS = {
    ".c", ".h", ".cc", ".cpp", ".cxx", ".hpp", ".hh", ".s", ".S",
    ".ioc", ".ld", ".mk", ".cmake", ".txt", ".json", ".yaml", ".yml",
}
SKIP_DIRS = {
    ".git", ".svn", ".hg", "build", "Build", "Debug", "Release", "out",
    "node_modules", "Middlewares/Third_Party", "Drivers/CMSIS/Documentation",
    "__pycache__", ".venv", "venv", ".idea", ".vscode",
}

DEFAULT_RULES: list[dict[str, Any]] = [{'id': 'stm32-core-auto',
  'regex': '^HAL_(GPIO_(Init|DeInit|ReadPin|WritePin|TogglePin)|SPI_(Init|DeInit|Transmit|Receive|TransmitReceive|GetState|GetError)|I2C_(Init|DeInit|Master_Transmit|Master_Receive|Mem_Read|Mem_Write|GetState|GetError)|ADC_(Init|DeInit|ConfigChannel|Start|PollForConversion|GetValue|Stop)|TIM_PWM_(Init|ConfigChannel|Start|Stop|DeInit)|Init|GetTick|Delay)$',
  'classification': 'AUTO',
  'category': 'core_hal',
  'reason_code': 'SUPPORTED_BLOCKING_SOURCE_PROFILE',
  'description': 'Supported by the blocking STM32 source-migration profile.'},
 {'id': 'stm32-it-service',
  'regex': '^HAL_(SPI_(Transmit|Receive|TransmitReceive)_IT|I2C_(Master_Transmit|Master_Receive|Mem_Read|Mem_Write)_IT|ADC_(Start|Stop)_IT)$',
  'classification': 'AUTO_WITH_SERVICE',
  'category': 'async_it',
  'reason_code': 'ASYNC_SERVICE_REQUIRED',
  'description': 'Source API can be retained when the portable service-driven async executor is '
                 'integrated; hardware IRQ latency equivalence is not claimed.'},
 {'id': 'stm32-service-callbacks',
  'regex': '^HAL_(SPI_(TxCplt|RxCplt|TxRxCplt|Error)Callback|I2C_(MasterTxCplt|MasterRxCplt|MemRxCplt|MemTxCplt|Error)Callback|ADC_(ConvCplt|Error)Callback)$',
  'classification': 'AUTO_WITH_SERVICE',
  'category': 'async_callback',
  'reason_code': 'CALLBACK_RETAINED_WITH_SERVICE',
  'description': 'The callback name can be retained by the service-driven compatibility profile.'},
 {'id': 'stm32-dma-backend',
  'regex': '^(HAL_(SPI_(Transmit|Receive|TransmitReceive)_DMA|I2C_(Master_Transmit|Master_Receive|Mem_Read|Mem_Write)_DMA|ADC_(Start|Stop)_DMA|TIM_PWM_Start_DMA|DMA_(Init|IRQHandler))|__HAL_LINKDMA)$',
  'classification': 'NEEDS_DMA_BACKEND',
  'category': 'dma',
  'reason_code': 'PROVEN_DMA_EXECUTOR_REQUIRED',
  'description': 'The call shape is recognized, but a real target DMA executor must be implemented '
                 'and proven; polling is not accepted as DMA.'},
 {'id': 'stm32-compat-macro-auto',
  'regex': '^__HAL_TIM_SET_COMPARE$',
  'classification': 'AUTO',
  'category': 'pwm',
  'reason_code': 'SUPPORTED_COMPARE_COMPAT_MACRO',
  'description': 'The compare-update macro is supported by the STM32 compatibility profile.'},
 {'id': 'stm32-watchdog-policy',
  'regex': '^HAL_IWDG_(Init|Refresh)$',
  'classification': 'NEEDS_ADAPTATION',
  'category': 'wdt',
  'reason_code': 'WATCHDOG_POLICY_NOT_PORTABLE',
  'description': 'STM32 prescaler/reload and enable policy are not portable; target watchdog '
                 'configuration and reset evidence require explicit adaptation.'},
 {'id': 'stm32-platform-glue',
  'regex': '^(HAL_(MspInit|[A-Za-z0-9_]+_Msp(Init|DeInit)|RCC[A-Za-z0-9_]*|PWR[A-Za-z0-9_]*|NVIC[A-Za-z0-9_]*|IncTick|[A-Za-z0-9_]+_IRQHandler)|__HAL_(RCC|PWR)_[A-Za-z0-9_]+|STM32_(SYSTEM_CLOCK_CONFIG|MSP_GLUE|RCC_GLUE|NVIC_GLUE|IRQ_GLUE))$',
  'classification': 'NEEDS_ADAPTATION',
  'category': 'platform_glue',
  'reason_code': 'STM32_PLATFORM_GLUE_REQUIRES_TARGET_BINDING',
  'description': 'Clock, MSP, NVIC, or hardware IRQ glue must be replaced by explicit target '
                 'clock, pin, and interrupt bindings.'},
 {'id': 'stm32-dma-glue',
  'regex': '^STM32_DMA_LINK_GLUE$',
  'classification': 'NEEDS_DMA_BACKEND',
  'category': 'dma',
  'reason_code': 'STM32_DMA_LINK_REQUIRES_TARGET_EXECUTOR',
  'description': 'CubeMX DMA-link glue requires a proven target DMA executor and target-specific '
                 'channel/request mapping.'},
 {'id': 'stm32-common-adapt',
  'regex': '^HAL_(I2C(IsDeviceReady|_Master_Seq_.*)|I2CEx_Config(Analog|Digital)Filter|ADCEx_Calibration_Start|GPIO_EXTI_.*|TIM_PWM_(Start|Stop)_IT|TIM_Encoder_.*|TIMEx_.*)$',
  'classification': 'NEEDS_ADAPTATION',
  'category': 'advanced_hal',
  'reason_code': 'ADVANCED_SEMANTICS_NOT_IN_PORTABLE_PROFILE',
  'description': 'The accelerator recognizes the API but does not guarantee equivalent target '
                 'semantics.'},
 {'id': 'unsupported-peripheral',
  'regex': '^HAL_(UART|USART|LPUART|CAN|FDCAN|ETH|PCD|HCD|SD|MMC|SAI|I2S|HRTIM|LTDC|DCMI|FMC|QSPI|OSPI|RNG|CRYP|HASH|JPEG|DFSDM|CORDIC|FMAC)_.*$',
  'classification': 'BLOCKED',
  'category': 'out_of_scope_peripheral',
  'reason_code': 'NO_CURRENT_ACCELERATOR_BACKEND',
  'description': 'The current Migration Accelerator has no portable backend for this peripheral '
                 'family.'},
 {'id': 'stm32-unknown',
  'regex': '^HAL_.*$',
  'classification': 'NEEDS_ADAPTATION',
  'category': 'unknown_stm32_hal',
  'reason_code': 'UNRECOGNIZED_STM32_HAL_API',
  'description': 'The STM32 HAL call is not covered by the current rule set.'},
 {'id': 'stm32-private-macro-unknown',
  'regex': '^__HAL_.*$',
  'classification': 'NEEDS_ADAPTATION',
  'category': 'stm32_private_macro',
  'reason_code': 'UNRECOGNIZED_STM32_PRIVATE_MACRO',
  'description': 'The STM32 private HAL macro requires target-specific review.'},
 {'id': 'stm32-ll',
  'regex': '^LL_.*$',
  'classification': 'NEEDS_ADAPTATION',
  'category': 'stm32_ll',
  'reason_code': 'DIRECT_STM32_LL_DEPENDENCY',
  'description': 'STM32 LL code is register-oriented and requires a target-specific conversion.'},
 {'id': 'cmsis-driver',
  'regex': '^Driver_(GPIO|SPI|I2C)[0-9]+\\.(Initialize|Uninitialize|PowerControl|Setup|SetDirection|SetOutputMode|SetPullResistor|SetEventTrigger|SetOutput|GetInput|Send|Receive|Transfer|GetDataCount|Control|GetStatus|MasterTransmit|MasterReceive)$',
  'classification': 'AUTO',
  'category': 'cmsis_driver',
  'reason_code': 'SUPPORTED_CMSIS_DRIVER_PROFILE',
  'description': 'Supported by the CMSIS-Driver migration front end.'}]

DEFAULT_RULES.insert(0, {'id': 'stm32-gpio-mask-review', 'regex': '^STM32_GPIO_MASK_REVIEW$', 'classification': 'NEEDS_ADAPTATION', 'category': 'platform_glue', 'reason_code': 'GPIO_MASK_SEMANTICS_REQUIRE_REVIEW', 'description': 'Multi-pin or unresolved GPIO masks require reviewed target bindings. Atomic STM32 port updates are not implied by sequential native pin writes.'})

DEFAULT_TARGETS: dict[str, dict[str, Any]] = {'q35': {'device': 'PIC18F56Q35',
         'architecture': 'PIC18 8-bit',
         'proven_hal': ['gpio', 'spi', 'i2c', 'adc', 'time'],
         'proven_async_service': True,
         'proven_dma_backend': False,
         'watchdog_policy': 'BOOT_POLICY_ONLY_NO_STM32_RELOAD',
         'pwm_profile': 'NONE',
         'pwm_complementary': False,
         'pwm_dead_time': False,
         'pwm_fault_input': False,
         'evaluation_hardware': 'EV55P36A',
         'board_authority': 'EXACT_NOT_RUN',
         'strength_tags': ['simple-control', '8-bit', 'small-application'],
         'native_landing': ['native_mcu_hal', 'MCC/native selection by FAE']},
 'ck': {'device': 'dsPIC33CK256MP508',
        'architecture': 'dsPIC33C',
        'proven_hal': ['gpio', 'spi', 'i2c', 'adc', 'pwm', 'time'],
        'proven_async_service': True,
        'proven_dma_backend': False,
        'watchdog_policy': 'REFRESH_ONLY_WHEN_TARGET_ENABLED',
        'pwm_profile': 'SINGLE_HIGH_SIDE',
        'pwm_complementary': False,
        'pwm_dead_time': False,
        'pwm_fault_input': False,
        'evaluation_hardware': 'DM330030',
        'board_authority': 'EXACT_NOT_RUN',
        'strength_tags': ['dsp', 'motor-control', 'high-speed-pwm'],
        'native_landing': ['native_mcu_hal', 'MCC/native selection by FAE']},
 'ak': {'device': 'dsPIC33AK128MC105',
        'architecture': 'dsPIC33A',
        'proven_hal': ['spi', 'i2c', 'adc', 'time'],
        'proven_async_service': True,
        'proven_dma_backend': False,
        'watchdog_policy': 'REFRESH_ONLY_WHEN_TARGET_ENABLED',
        'pwm_profile': 'NONE_IN_CURRENT_AUTHORITY',
        'pwm_complementary': False,
        'pwm_dead_time': False,
        'pwm_fault_input': False,
        'evaluation_hardware': 'EV74H48A + EV02G02A',
        'board_authority': 'SURROGATE_EXPLORATORY',
        'strength_tags': ['dsp', 'motor-control'],
        'native_landing': ['native_mcu_hal', 'MCC/native selection by FAE']},
 'jh': {'device': 'PIC32CM2532JH01048',
        'architecture': 'PIC32CM Cortex-M',
        'proven_hal': ['spi', 'i2c', 'adc', 'time'],
        'proven_async_service': True,
        'proven_dma_backend': False,
        'watchdog_policy': 'DISABLED_REFERENCE_IMAGE',
        'pwm_profile': 'NONE_IN_CURRENT_AUTHORITY',
        'pwm_complementary': False,
        'pwm_dead_time': False,
        'pwm_fault_input': False,
        'evaluation_hardware': 'EV29G58A',
        'board_authority': 'SURROGATE_EXPLORATORY',
        'strength_tags': ['arm-native', '32-bit', 'general-control'],
        'native_landing': ['native_mcu_hal', 'Harmony/native selection by FAE']},
 'mc': {'device': 'PIC32CM1216MC00048',
        'architecture': 'PIC32CM Cortex-M',
        'proven_hal': ['gpio', 'spi', 'i2c', 'adc', 'pwm', 'time'],
        'proven_async_service': True,
        'proven_dma_backend': False,
        'watchdog_policy': 'DISABLED_REFERENCE_IMAGE',
        'pwm_profile': 'SINGLE_OUTPUT_TCC0_WO0',
        'pwm_complementary': False,
        'pwm_dead_time': False,
        'pwm_fault_input': False,
        'evaluation_hardware': 'EV15N46A',
        'board_authority': 'EXACT_NOT_RUN',
        'strength_tags': ['arm-native', '32-bit', 'general-control'],
        'native_landing': ['native_mcu_hal', 'Harmony/native selection by FAE']},
 'gc': {'device': 'PIC32CM5112GC00064',
        'architecture': 'PIC32CM Cortex-M',
        'proven_hal': ['spi', 'i2c', 'adc', 'time'],
        'proven_async_service': True,
        'proven_dma_backend': False,
        'watchdog_policy': 'DISABLED_REFERENCE_IMAGE',
        'pwm_profile': 'NONE_IN_CURRENT_AUTHORITY',
        'pwm_complementary': False,
        'pwm_dead_time': False,
        'pwm_fault_input': False,
        'evaluation_hardware': 'EV17V75A',
        'board_authority': 'SURROGATE_EXPLORATORY',
        'strength_tags': ['arm-native', '32-bit', 'general-control'],
        'native_landing': ['native_mcu_hal', 'Harmony/native selection by FAE']}}


def utc_now() -> str:
    epoch = os.environ.get("SOURCE_DATE_EPOCH")
    if epoch is not None:
        value = dt.datetime.fromtimestamp(int(epoch), tz=dt.timezone.utc)
    else:
        value = dt.datetime.now(dt.timezone.utc)
    return value.isoformat().replace("+00:00", "Z")


def json_dump(value: Any, path: pathlib.Path) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(value, indent=2, sort_keys=True) + "\n", encoding="utf-8", newline="\n")


def json_load(path: pathlib.Path) -> Any:
    return json.loads(path.read_text(encoding="utf-8"))


def sha256_bytes(value: bytes) -> str:
    return hashlib.sha256(value).hexdigest()


def sha256_file(path: pathlib.Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def canonical_hash(value: Any) -> str:
    encoded = json.dumps(value, sort_keys=True, separators=(",", ":")).encode("utf-8")
    return sha256_bytes(encoded)


def safe_relative(path: pathlib.Path, root: pathlib.Path) -> str:
    return path.resolve().relative_to(root.resolve()).as_posix()


def path_is_skipped(path: pathlib.Path, root: pathlib.Path) -> bool:
    rel = path.relative_to(root)
    parts = rel.parts
    for idx in range(len(parts)):
        fragment = "/".join(parts[: idx + 1])
        if parts[idx] in SKIP_DIRS or fragment in SKIP_DIRS:
            return True
    return False


def iter_source_files(root: pathlib.Path, max_bytes: int, skipped: list[dict[str, Any]] | None = None) -> Iterable[pathlib.Path]:
    """Enumerate declared scope without following source symlinks.

    Excluded build/VCS directories are explicit scope policy. Relevant files that
    cannot be read are evidence gaps, not successful empty scans.
    """
    if isinstance(max_bytes, bool) or not isinstance(max_bytes, int) or max_bytes <= 0:
        raise ValueError("max_file_bytes must be a positive integer")
    skipped = skipped if skipped is not None else []
    def record(path: pathlib.Path, reason: str, kind: str = "file") -> None:
        try:
            rel = path.relative_to(root).as_posix()
        except ValueError:
            rel = "unavailable"
        skipped.append({"relative_path": rel, "reason": reason, "kind": kind})
    def walk_error(error: OSError) -> None:
        record(pathlib.Path(error.filename) if error.filename else root, "DIRECTORY_UNREADABLE", "directory")
    for directory, dirs, files in os.walk(root, topdown=True, followlinks=False, onerror=walk_error):
        parent = pathlib.Path(directory)
        kept = []
        for name in sorted(dirs):
            child = parent / name
            if path_is_skipped(child, root):
                continue
            if child.is_symlink():
                record(child, "SYMLINK_DIRECTORY", "directory")
                continue
            kept.append(name)
        dirs[:] = kept
        for name in sorted(files):
            path = parent / name
            if path_is_skipped(path, root):
                continue
            if path.suffix not in TEXT_EXTENSIONS and name not in {"CMakeLists.txt", "Makefile"}:
                continue
            if path.is_symlink():
                record(path, "SYMLINK_SOURCE")
                continue
            try:
                if not path.is_file():
                    record(path, "NOT_A_REGULAR_FILE")
                    continue
                if path.stat().st_size > max_bytes:
                    record(path, "FILE_TOO_LARGE")
                    continue
                path.resolve().relative_to(root.resolve())
            except (OSError, ValueError):
                record(path, "SOURCE_UNAVAILABLE")
                continue
            yield path


def read_text(path: pathlib.Path) -> str:
    data = path.read_bytes()
    if b"\x00" in data:
        return ""
    return data.decode("utf-8", errors="replace")


def load_rules(root: pathlib.Path | None = None) -> list[dict[str, Any]]:
    """Distribution authority only; root is a legacy ignored argument.

    An assessed project must never supply the policy by which it is assessed.
    """
    path = pathlib.Path(__file__).resolve().parents[1] / "migration/rules/api_rules.json"
    rules = json_load(path)["rules"] if path.is_file() else DEFAULT_RULES
    if not isinstance(rules, list) or not rules:
        raise ValueError("distribution rules must be a nonempty list")
    for rule in rules:
        if not isinstance(rule, dict) or not all(isinstance(rule.get(key), str) for key in ("id", "regex", "classification", "category", "reason_code", "description")):
            raise ValueError("invalid distribution API rule")
        if rule["classification"] not in CLASS_ORDER:
            raise ValueError("unknown distribution rule classification")
        re.compile(rule["regex"])
    return json.loads(json.dumps(rules))


def load_targets(root: pathlib.Path | None = None) -> dict[str, dict[str, Any]]:
    """Target facts come from the tool distribution, never the input project."""
    path = pathlib.Path(__file__).resolve().parents[1] / "migration/rules/target_profiles.json"
    targets = json_load(path)["targets"] if path.is_file() else DEFAULT_TARGETS
    if not isinstance(targets, dict) or not targets:
        raise ValueError("distribution target profiles must be a nonempty mapping")
    for key, profile in targets.items():
        if not isinstance(key, str) or not isinstance(profile, dict) or not isinstance(profile.get("device"), str):
            raise ValueError("invalid distribution target profile")
    return json.loads(json.dumps(targets))


@dataclasses.dataclass(frozen=True)
class ApiUse:
    api: str
    category: str
    classification: str
    reason_code: str
    description: str
    count: int
    path_ids: tuple[str, ...] = ()
    paths: tuple[str, ...] = ()

    def as_dict(self, include_paths: bool) -> dict[str, Any]:
        result: dict[str, Any] = {
            "api": self.api,
            "category": self.category,
            "classification": self.classification,
            "reason_code": self.reason_code,
            "description": self.description,
            "count": self.count,
            "evidence_path_ids": list(self.path_ids),
        }
        if include_paths:
            result["evidence_paths"] = list(self.paths)
        return result


def classify_api(api: str, rules: Sequence[Mapping[str, Any]]) -> dict[str, str]:
    for rule in rules:
        if re.match(str(rule["regex"]), api):
            return {
                "category": str(rule["category"]),
                "classification": str(rule["classification"]),
                "reason_code": str(rule["reason_code"]),
                "description": str(rule["description"]),
            }
    return {
        "category": "unclassified",
        "classification": "NEEDS_ADAPTATION",
        "reason_code": "UNCLASSIFIED_API",
        "description": "The API was detected but has no authoritative migration rule.",
    }


def api_category(api: str, classified: Mapping[str, str]) -> str:
    authoritative = classified.get("category", "")
    if authoritative in {
        "dma", "platform_glue", "irq_glue", "clock", "advanced_hal",
        "wdt", "async_callback", "stm32_private_macro", "out_of_scope_peripheral",
    }:
        return authoritative
    upper = api.upper()
    for token, category in (
        ("GPIO", "gpio"), ("SPI", "spi"), ("I2C", "i2c"), ("ADC", "adc"),
        ("TIM", "pwm"), ("PWM", "pwm"), ("IWDG", "wdt"), ("WWDG", "wdt"),
        ("UART", "uart"), ("USART", "uart"), ("CAN", "can"), ("FDCAN", "can"),
        ("ETH", "ethernet"), ("USB", "usb"), ("PCD", "usb"), ("HCD", "usb"),
        ("SYSTEM_CLOCK", "clock"), ("RCC", "clock"), ("MSP", "platform_glue"),
        ("NVIC", "irq_glue"), ("IRQ", "irq_glue"), ("DMA", "dma"),
    ):
        if token in upper:
            return category
    return classified.get("category", "other")


def code_only(text: str) -> str:
    """Remove C comments/literals before the lexical (not preprocessed) scan."""
    text = re.sub(r"\\\r?\n", "", text)
    pattern = r"//[^\n]*|/\*.*?\*/|\"(?:\\.|[^\"\\])*\"|'(?:\\.|[^'\\])*'"
    return re.sub(pattern, lambda match: "\n" * match.group(0).count("\n") + " ", text, flags=re.DOTALL)


def extract_apis(text: str) -> list[str]:
    text = code_only(text)
    results: list[str] = []
    results.extend(re.findall(r"\b(HAL_[A-Za-z0-9_]+)\s*\(", text))
    results.extend(re.findall(r"\b(__HAL_[A-Za-z0-9_]+)\s*\(", text))
    results.extend(re.findall(r"\b(LL_[A-Za-z0-9_]+)\s*\(", text))
    results.extend(re.findall(r"\b(Driver_(?:GPIO|SPI|I2C)[0-9]+\.[A-Za-z0-9_]+)\s*\(", text))
    return results


def extract_integration_markers(text: str) -> list[str]:
    text = code_only(text)
    markers: list[str] = []
    for match in re.finditer(r"\bHAL_GPIO_(?:ReadPin|WritePin|TogglePin)\s*\([^,]*,\s*([^,\n)]+)", text):
        mask = match.group(1).strip().strip("() ")
        single = bool(re.fullmatch(r"GPIO_PIN_(?:[0-9]|1[0-5])", mask))
        if not single:
            literal = re.fullmatch(r"(0[xX][0-9a-fA-F]+|[0-9]+)[uUlL]*", mask)
            if literal:
                digits = literal.group(1)
                value = int(digits, 16 if digits.lower().startswith("0x") else 10)
                single = 0 < value <= 0x8000 and (value & (value - 1)) == 0
        if not single:
            markers.append("STM32_GPIO_MASK_REVIEW")
    if re.search(r"\bSystemClock_Config\s*\(", text):
        markers.append("STM32_SYSTEM_CLOCK_CONFIG")
    if re.search(r"\bHAL_(?:[A-Za-z0-9]+_)?Msp(?:Init|DeInit)\s*\(", text):
        markers.append("STM32_MSP_GLUE")
    if re.search(r"\b__HAL_RCC_[A-Za-z0-9_]+\s*\(", text):
        markers.append("STM32_RCC_GLUE")
    if re.search(r"\bHAL_NVIC_[A-Za-z0-9_]+\s*\(", text):
        markers.append("STM32_NVIC_GLUE")
    if re.search(r"\b__HAL_LINKDMA\s*\(", text):
        markers.append("STM32_DMA_LINK_GLUE")
    if re.search(r"\b(?!SysTick_Handler\b)[A-Za-z0-9]+_IRQHandler\s*\(", text):
        markers.append("STM32_IRQ_GLUE")
    return markers


def parse_ioc(text: str) -> dict[str, Any]:
    values: dict[str, str] = {}
    dma = 0
    irq = 0
    instances: set[str] = set()
    for line in text.splitlines():
        if "=" not in line or line.lstrip().startswith("#"):
            continue
        key, value = line.split("=", 1)
        key, value = key.strip(), value.strip()
        if key in {"Mcu.Family", "Mcu.Name", "ProjectManager.ProjectName", "Mcu.Package"}:
            values[key] = value
        if key.startswith("Dma.") or ".DMA" in key.upper():
            dma += 1
        if key.startswith("NVIC.") and value.lower() not in {"false", "disabled", "0"}:
            irq += 1
        prefix = key.split(".", 1)[0]
        if re.match(r"^(SPI|I2C|ADC|TIM|USART|UART|FDCAN|CAN|ETH|USB|SAI|HRTIM)[0-9]+$", prefix):
            instances.add(prefix)
    return {
        "metadata": values,
        "dma_entries": dma,
        "irq_entries": irq,
        "instances": sorted(instances),
    }


def scan_project(
    project: pathlib.Path,
    *,
    include_paths: bool = False,
    max_file_bytes: int = 2_000_000,
) -> dict[str, Any]:
    project = project.resolve()
    if not project.is_dir():
        raise ValueError(f"project directory not found: {project}")
    rules = load_rules(project)
    api_counts: Counter[str] = Counter()
    api_path_ids: dict[str, set[str]] = defaultdict(set)
    api_paths: dict[str, set[str]] = defaultdict(set)
    file_inventory: list[dict[str, Any]] = []
    source_vendor_markers: Counter[str] = Counter()
    framework_markers: Counter[str] = Counter()
    ioc_results: list[dict[str, Any]] = []
    total_bytes = 0
    extension_counts: Counter[str] = Counter()
    path_salt = hashlib.sha256(project.name.encode("utf-8")).hexdigest()[:16]

    skipped: list[dict[str, Any]] = []
    for path in iter_source_files(project, max_file_bytes, skipped):
        rel = path.relative_to(project).as_posix()
        try:
            if path.is_symlink():
                raise ValueError("source became a symlink")
            path.resolve().relative_to(project)
            data = path.read_bytes()
            if len(data) > max_file_bytes:
                skipped.append({"relative_path": rel, "reason": "FILE_TOO_LARGE", "kind": "file"})
                continue
            if b"\x00" in data:
                skipped.append({"relative_path": rel, "reason": "BINARY_SOURCE", "kind": "file"})
                continue
            content = data.decode("utf-8-sig", errors="strict")
        except UnicodeError:
            skipped.append({"relative_path": rel, "reason": "UNDECODABLE_SOURCE", "kind": "file"})
            continue
        except (OSError, ValueError):
            skipped.append({"relative_path": rel, "reason": "SOURCE_UNAVAILABLE", "kind": "file"})
            continue
        total_bytes += len(data)
        extension_counts[path.suffix or path.name] += 1
        path_id = hashlib.sha256((path_salt + "\0" + rel).encode("utf-8")).hexdigest()[:12]
        file_inventory.append({
            "path_id": path_id,
            "size": len(data),
            "sha256": sha256_bytes(data),
            **({"path": rel} if include_paths else {}),
        })
        code = content if path.suffix.lower() in {".c", ".h", ".cc", ".cpp", ".cxx", ".hpp", ".hh", ".s"} else ""
        for api in [*extract_apis(code), *extract_integration_markers(code)]:
            api_counts[api] += 1
            api_path_ids[api].add(path_id)
            if include_paths:
                api_paths[api].add(rel)
        lower = content.lower()
        markers = {
            "STM32_HAL": ["stm32", "hal_gpio_", "hal_spi_", "hal_i2c_"],
            "CMSIS_DRIVER": ["driver_spi", "driver_i2c", "driver_gpio"],
            "NXP_MCUXPRESSO": ["fsl_", "mcuxpresso"],
            "RENESAS_FSP": ["hal_data.h", "fsp_err_t", "r_icu_"],
            "MICROCHIP": ["xc.h", "plib_", "mcc_generated_files"],
        }
        for vendor, needles in markers.items():
            if any(needle in lower for needle in needles):
                source_vendor_markers[vendor] += 1
        frameworks = {
            "FreeRTOS": ["freertos.h", "xtaskcreate", "xqueuecreate"],
            "CMSIS_RTOS2": ["cmsis_os2.h", "osthreadnew"],
            "AzureRTOS": ["tx_api.h", "tx_thread_create"],
            "ThreadX": ["tx_thread"],
        }
        for framework, needles in frameworks.items():
            if any(needle in lower for needle in needles):
                framework_markers[framework] += 1
        if path.suffix == ".ioc":
            parsed = parse_ioc(content)
            parsed["path_id"] = path_id
            if include_paths:
                parsed["path"] = rel
            ioc_results.append(parsed)

    uses: list[ApiUse] = []
    peripheral_counts: Counter[str] = Counter()
    class_counts: Counter[str] = Counter()
    for api in sorted(api_counts):
        classified = classify_api(api, rules)
        category = api_category(api, classified)
        peripheral_counts[category] += api_counts[api]
        class_counts[classified["classification"]] += api_counts[api]
        uses.append(ApiUse(
            api=api,
            category=category,
            classification=classified["classification"],
            reason_code=classified["reason_code"],
            description=classified["description"],
            count=api_counts[api],
            path_ids=tuple(sorted(api_path_ids[api])),
            paths=tuple(sorted(api_paths[api])),
        ))

    overall = "AUTO"
    if uses:
        overall = max((item.classification for item in uses), key=lambda value: CLASS_ORDER[value])
    evidence_gaps: list[str] = []
    if not file_inventory:
        evidence_gaps.append("NO_READABLE_SOURCE")
    if not api_counts:
        evidence_gaps.append("NO_API_EVIDENCE")
    if skipped:
        evidence_gaps.append("INCOMPLETE_SCAN")
    if evidence_gaps and overall != "BLOCKED":
        overall = "INSUFFICIENT_EVIDENCE"
    skipped_items = []
    for item in skipped:
        rel = item["relative_path"]
        path_id = hashlib.sha256((path_salt + "\0" + rel).encode("utf-8")).hexdigest()[:12]
        skipped_items.append({"path_id": path_id, "reason": item["reason"], "kind": item["kind"], **({"path": rel} if include_paths else {})})
    unknown_coverage = sum(item.count for item in uses if item.reason_code in {"UNCLASSIFIED_API", "UNRECOGNIZED_STM32_HAL_API"})
    source_vendor = "UNKNOWN"
    if source_vendor_markers:
        source_vendor = source_vendor_markers.most_common(1)[0][0]
    ioc_summary = {
        "count": len(ioc_results),
        "metadata": {},
        "dma_entries": sum(item["dma_entries"] for item in ioc_results),
        "irq_entries": sum(item["irq_entries"] for item in ioc_results),
        "instances": sorted({value for item in ioc_results for value in item["instances"]}),
        "files": ioc_results,
    }
    for item in ioc_results:
        ioc_summary["metadata"].update(item["metadata"])

    fingerprint_payload = [
        {"path_id": item["path_id"], "size": item["size"], "sha256": item["sha256"]}
        for item in file_inventory
    ]
    return {
        "project_name": ioc_summary["metadata"].get("ProjectManager.ProjectName", project.name),
        "project_fingerprint": canonical_hash(fingerprint_payload),
        "source_vendor": source_vendor,
        "source_vendor_markers": dict(source_vendor_markers),
        "frameworks": dict(framework_markers),
        "files_scanned": len(file_inventory),
        "bytes_scanned": total_bytes,
        "extension_counts": dict(extension_counts),
        "api_uses": [item.as_dict(include_paths) for item in uses],
        "classification_counts": {key: class_counts.get(key, 0) for key in CLASS_ORDER},
        "overall_classification": overall,
        "peripheral_usage": dict(peripheral_counts),
        "cubemx": ioc_summary,
        "authority": {"api_rules_sha256": canonical_hash(rules), "source": "TOOL_DISTRIBUTION"},
        "coverage": {
            "scan_complete": not skipped,
            "files_skipped": sum(item["kind"] == "file" for item in skipped_items),
            "directories_skipped": sum(item["kind"] == "directory" for item in skipped_items),
            "skipped_items": skipped_items,
            "evidence_gaps": evidence_gaps,
            "analysis_scope": "Lexical API/integration scan within declared extensions and exclusions; not preprocessor or argument-semantic proof",
            "max_file_bytes": max_file_bytes,
            "total_api_calls": sum(api_counts.values()),
            "unknown_api_calls": unknown_coverage,
            "recognized_fraction": 0.0 if not api_counts else round(1.0 - unknown_coverage / sum(api_counts.values()), 4),
        },
        "internal": {"file_inventory": file_inventory} if include_paths else {},
    }


def derive_requirements(scan: Mapping[str, Any], user_requirements: Mapping[str, Any] | None) -> dict[str, Any]:
    uses = scan.get("api_uses", [])
    hard_classes = {"AUTO", "AUTO_WITH_SERVICE", "NEEDS_DMA_BACKEND"}
    hardware_categories = {
        "gpio", "spi", "i2c", "adc", "pwm", "wdt", "time", "uart",
        "can", "ethernet", "usb", "sai", "i2s", "qspi", "ospi", "sdmmc",
    }
    required_peripherals = {
        item.get("category") for item in uses
        if item.get("classification") in hard_classes
        and item.get("category") in hardware_categories
    }
    adaptation_peripherals = {
        item.get("category") for item in uses
        if item.get("classification") == "NEEDS_ADAPTATION" and item.get("category")
    }
    classes = scan.get("classification_counts", {})
    apis = {str(item.get("api", "")) for item in uses}
    requirements: dict[str, Any] = {
        "required_peripherals": sorted(required_peripherals),
        "adaptation_peripherals": sorted(adaptation_peripherals),
        "requires_async_service": classes.get("AUTO_WITH_SERVICE", 0) > 0,
        "requires_proven_dma_backend": classes.get("NEEDS_DMA_BACKEND", 0) > 0,
        "requires_target_adaptation": classes.get("NEEDS_ADAPTATION", 0) > 0,
        "has_blocked_scope": classes.get("BLOCKED", 0) > 0 or scan.get("overall_classification") == "BLOCKED",
        "has_insufficient_evidence": bool(scan.get("coverage", {}).get("evidence_gaps")) or scan.get("overall_classification") == "INSUFFICIENT_EVIDENCE",
        "requires_dsp": False,
        "requires_high_speed_pwm": any(api.startswith("HAL_TIMEx_") for api in apis),
        "requires_complementary_pwm": any("PWMN" in api for api in apis),
        "requires_watchdog_policy_adaptation": any(
            item.get("reason_code") == "WATCHDOG_POLICY_NOT_PORTABLE" for item in uses
        ),
        "prefer_arm_native": scan.get("source_vendor") in {"STM32_HAL", "CMSIS_DRIVER", "NXP_MCUXPRESSO", "RENESAS_FSP"},
        "requires_exact_evaluation_board": False,
    }
    if user_requirements:
        for key, value in user_requirements.items():
            if key in {"required_peripherals", "adaptation_peripherals"}:
                if not isinstance(value, list) or not all(isinstance(item, str) for item in value):
                    raise ValueError(f"{key} must be a list of strings")
                requirements[key] = sorted(set(requirements[key]) | set(value))
            elif key in requirements and isinstance(requirements[key], bool):
                if not isinstance(value, bool):
                    raise ValueError(f"{key} must be a boolean")
                requirements[key] = (requirements[key] or value) if key != "prefer_arm_native" else value
            else:
                raise ValueError(f"unknown requirement field: {key}")
    return requirements


def recommend_targets(
    scan: Mapping[str, Any],
    requirements: Mapping[str, Any],
    targets: Mapping[str, Mapping[str, Any]],
    selected: str = "auto",
) -> list[dict[str, Any]]:
    candidates = targets.items() if selected == "auto" else [(selected, targets[selected])]
    results: list[dict[str, Any]] = []
    required = set(requirements.get("required_peripherals", []))
    core_known = {
        "gpio", "spi", "i2c", "adc", "pwm", "wdt", "time", "core_hal",
        "cmsis_driver", "async_it", "async_callback", "dma", "platform_glue",
        "irq_glue", "clock", "stm32_private_macro", "advanced_hal",
    }
    required_core = {item for item in required if item in core_known}
    unknown_peripherals = sorted(required - core_known - {"other", "unknown_stm32_hal", "stm32_ll", "advanced_hal"})

    for key, profile in candidates:
        proven = set(profile.get("proven_hal", []))
        score = 80
        reasons: list[str] = []
        gaps: list[str] = []
        status = "STATIC_FIT"
        missing_core = sorted(item for item in required_core if item not in proven and item not in {"core_hal", "cmsis_driver", "async_it", "dma"})
        if missing_core:
            score -= 45 + 5 * len(missing_core)
            gaps.append("Missing proven HAL backends: " + ", ".join(missing_core))
            status = "BLOCKED_STATIC"
        if unknown_peripherals:
            score -= min(50, 15 * len(unknown_peripherals))
            gaps.append("Outside current accelerator scope: " + ", ".join(unknown_peripherals))
            status = "BLOCKED_STATIC"
        adaptation_peripherals = set(requirements.get("adaptation_peripherals", []))
        if adaptation_peripherals:
            gaps.append("Target adaptation remains for: " + ", ".join(sorted(adaptation_peripherals)))
            if status == "STATIC_FIT":
                status = "FIT_WITH_ADAPTATION"
        if requirements.get("requires_watchdog_policy_adaptation"):
            gaps.append("STM32 watchdog prescaler/reload and enable policy require target-specific authority")
            if status == "STATIC_FIT":
                status = "FIT_WITH_ADAPTATION"
        if requirements.get("requires_complementary_pwm") and not profile.get("pwm_complementary", False):
            score -= 15
            gaps.append("Complementary PWM/dead-time/fault semantics are not implemented by this profile")
            if status == "STATIC_FIT":
                status = "FIT_WITH_ADAPTATION"
        if requirements.get("requires_proven_dma_backend") and not profile.get("proven_dma_backend"):
            score -= 25
            gaps.append("No proven Migration Accelerator DMA executor for this target")
            if status != "BLOCKED_STATIC":
                status = "FAE_DMA_VALIDATION_REQUIRED"
        if requirements.get("requires_async_service") and profile.get("proven_async_service"):
            reasons.append("Portable service-driven async path is available")
        if requirements.get("prefer_arm_native") and "Cortex-M" in str(profile.get("architecture")):
            score += 5
            reasons.append("Architecture is familiar to ARM application teams")
        if requirements.get("requires_dsp"):
            if "dsp" in profile.get("strength_tags", []):
                score += 10
                reasons.append("Target profile includes DSP-oriented strengths")
            else:
                score -= 20
                gaps.append("DSP requirement needs FAE validation")
                if status == "STATIC_FIT":
                    status = "FAE_VALIDATION_REQUIRED"
        if requirements.get("requires_high_speed_pwm"):
            if "high-speed-pwm" in profile.get("strength_tags", []):
                score += 10
                reasons.append("Target profile includes high-speed PWM strengths")
            else:
                score -= 15
                gaps.append("High-speed PWM requirement needs target-specific review")
                if status == "STATIC_FIT":
                    status = "FAE_VALIDATION_REQUIRED"
        if profile.get("board_authority") == "EXACT_NOT_RUN":
            score += 2
            reasons.append("Exact-device evaluation hardware is selected for later HIL")
        if requirements.get("requires_exact_evaluation_board"):
            if profile.get("board_authority") == "EXACT_NOT_RUN":
                score += 5
            else:
                score -= 20
                gaps.append("Selected evaluation hardware is a family/package surrogate")
                if status == "STATIC_FIT":
                    status = "EXACT_HIL_BLOCKED"
        if requirements.get("requires_target_adaptation") and status == "STATIC_FIT":
            status = "FIT_WITH_ADAPTATION"
        if not reasons:
            reasons.append("All currently proven core HAL requirements are present")
        blocked = requirements.get("has_blocked_scope") or scan.get("overall_classification") == "BLOCKED" or any(item.get("classification") == "BLOCKED" for item in scan.get("api_uses", []))
        insufficient = requirements.get("has_insufficient_evidence") or scan.get("overall_classification") == "INSUFFICIENT_EVIDENCE" or bool(scan.get("coverage", {}).get("evidence_gaps"))
        if blocked or insufficient:
            score = 0
            status = "BLOCKED_STATIC" if blocked else "INSUFFICIENT_EVIDENCE"
            reasons = ["No positive project-level target recommendation is authorized"]
            gaps.insert(0, "Detected unsupported API scope must be resolved" if blocked else "Readable, sufficiently scoped source evidence is required before ranking targets")
        score = max(0, min(100, score))
        results.append({
            "target": key,
            "device": profile["device"],
            "architecture": profile["architecture"],
            "static_fit_score": score,
            "status": status,
            "reasons": reasons,
            "gaps": gaps,
            "evaluation_hardware": profile["evaluation_hardware"],
            "board_authority": profile["board_authority"],
            "native_landing": profile.get("native_landing", []),
            "performance_equivalence": "NOT_ASSESSED_REQUIRES_FAE",
            "watchdog_policy": profile.get("watchdog_policy", "UNSPECIFIED"),
            "pwm_profile": profile.get("pwm_profile", "UNSPECIFIED"),
        })
    return sorted(results, key=lambda item: (-item["static_fit_score"], item["target"]))


def estimate_effort(scan: Mapping[str, Any], requirements: Mapping[str, Any]) -> dict[str, Any]:
    if requirements.get("has_insufficient_evidence") or scan.get("coverage", {}).get("evidence_gaps"):
        return {"band": "NOT_ASSESSED", "points": 0.0, "confidence": "LOW",
                "drivers": ["Missing or incomplete source evidence; zero points is not an effort estimate"],
                "assumptions": ["Obtain readable sources and resolve scan gaps before estimating effort."]}
    counts = scan.get("classification_counts", {})
    points = (
        counts.get("AUTO_WITH_SERVICE", 0) * 0.5
        + counts.get("NEEDS_DMA_BACKEND", 0) * 5.0
        + counts.get("NEEDS_ADAPTATION", 0) * 2.5
        + counts.get("BLOCKED", 0) * 12.0
    )
    drivers: list[str] = []
    if scan.get("cubemx", {}).get("count", 0):
        points += 1.0
        drivers.append("CubeMX configuration is available and can improve confidence")
    if scan.get("cubemx", {}).get("dma_entries", 0):
        points += min(10.0, scan["cubemx"]["dma_entries"] * 1.5)
        drivers.append("CubeMX DMA mappings require target-specific executor work")
    if scan.get("cubemx", {}).get("irq_entries", 0):
        points += min(6.0, scan["cubemx"]["irq_entries"] * 0.5)
        drivers.append("IRQ configuration requires callback/latency validation")
    if scan.get("frameworks"):
        points += 2.0
        drivers.append("RTOS/framework integration is present")
    if requirements.get("has_blocked_scope"):
        drivers.append("At least one peripheral/API is outside current accelerator scope")
    if points <= 2:
        band = "XS"
    elif points <= 8:
        band = "S"
    elif points <= 20:
        band = "M"
    elif points <= 40:
        band = "L"
    else:
        band = "XL"
    coverage = scan.get("coverage", {}).get("recognized_fraction", 0.0)
    confidence = "HIGH" if coverage >= 0.95 and scan.get("files_scanned", 0) >= 3 else "MEDIUM"
    if coverage < 0.75 or scan.get("files_scanned", 0) < 2:
        confidence = "LOW"
    if not drivers:
        drivers.append("Only recognized blocking/source-compatible APIs were found")
    return {
        "band": band,
        "points": round(points, 2),
        "confidence": confidence,
        "drivers": drivers,
        "assumptions": [
            "The estimate covers software migration and static proof, not performance equivalence.",
            "Board bring-up, electrical validation, and physical HIL are separate FAE activities.",
            "Calendar-day estimates require calibrated anonymized project history and are not inferred here.",
        ],
    }


def build_risks(scan: Mapping[str, Any], rankings: Sequence[Mapping[str, Any]]) -> list[dict[str, Any]]:
    risks: list[dict[str, Any]] = []
    if scan.get("coverage", {}).get("evidence_gaps") or scan.get("overall_classification") == "INSUFFICIENT_EVIDENCE":
        risks.append({"id": "insufficient-evidence", "severity": "high", "classification": "INSUFFICIENT_EVIDENCE", "observed_calls": 0,
                      "summary": "The source evidence does not authorize a portability conclusion",
                      "recommended_action": "Resolve unreadable, oversized, binary or symlinked input and provide actual source API evidence; API-name recognition is not whole-project semantic coverage."})
    counts = scan.get("classification_counts", {})
    for classification in ("BLOCKED", "NEEDS_DMA_BACKEND", "NEEDS_ADAPTATION", "AUTO_WITH_SERVICE"):
        count = counts.get(classification, 0)
        if not count:
            continue
        action = {
            "BLOCKED": "Confirm scope extension or redesign before starting a PoC.",
            "NEEDS_DMA_BACKEND": "Select a target and prove a real DMA executor; do not emulate DMA with polling.",
            "NEEDS_ADAPTATION": "Assign an FAE/software owner to close semantic differences.",
            "AUTO_WITH_SERVICE": "Integrate the portable async service and validate callback latency.",
        }[classification]
        risks.append({
            "id": classification.lower(),
            "severity": SEVERITY[classification],
            "classification": classification,
            "observed_calls": count,
            "summary": CLASS_LABEL[classification],
            "recommended_action": action,
        })
    if rankings and rankings[0].get("board_authority") != "EXACT_NOT_RUN":
        risks.append({
            "id": "surrogate-board",
            "severity": "medium",
            "classification": "HIL_AUTHORITY",
            "observed_calls": 0,
            "summary": "Top-ranked target currently uses surrogate evaluation hardware",
            "recommended_action": "Treat board results as exploratory until exact-device HIL is available.",
        })
    if not risks:
        risks.append({
            "id": "performance-open",
            "severity": "info",
            "classification": "FAE_VALIDATION",
            "observed_calls": 0,
            "summary": "Static source migration looks straightforward; performance equivalence remains open",
            "recommended_action": "Use an FAE-led PoC to measure CPU load, timing, memory, and electrical behavior.",
        })
    return risks


def assess_project(
    project: pathlib.Path,
    *,
    selected_target: str = "auto",
    requirements_path: pathlib.Path | None = None,
    include_paths: bool = False,
) -> dict[str, Any]:
    scan = scan_project(project, include_paths=include_paths)
    user_requirements = json_load(requirements_path) if requirements_path else None
    requirements = derive_requirements(scan, user_requirements)
    targets = load_targets(project)
    if selected_target != "auto" and selected_target not in targets:
        raise ValueError(f"unknown target: {selected_target}")
    rankings = recommend_targets(scan, requirements, targets, selected_target)
    effort = estimate_effort(scan, requirements)
    risks = build_risks(scan, rankings)
    assessment = {
        "schema_version": SCHEMA_VERSION,
        "generated_utc": utc_now(),
        "tool": {"name": TOOL_NAME, "version": TOOL_VERSION, "network_used": False, "authority": {**scan["authority"], "target_profiles_sha256": canonical_hash(targets)}},
        "privacy": {
            "source_uploaded": False,
            "source_content_embedded": False,
            "source_paths_included": include_paths,
            "customer_safe_by_default": not include_paths,
        },
        "project": {
            "name": scan["project_name"],
            "fingerprint": scan["project_fingerprint"],
            "source_vendor": scan["source_vendor"],
            "files_scanned": scan["files_scanned"],
            "bytes_scanned": scan["bytes_scanned"],
            "frameworks": scan["frameworks"],
            "cubemx": {key: value for key, value in scan["cubemx"].items() if key != "files"},
        },
        "migration": {
            "overall_classification": scan["overall_classification"],
            "classification_counts": scan["classification_counts"],
            "coverage": scan["coverage"],
            "peripheral_usage": scan["peripheral_usage"],
            "api_uses": scan["api_uses"],
            "requirements": requirements,
            "effort": effort,
            "risks": risks,
            "target_rankings": rankings,
        },
        "boundaries": {
            "performance_equivalence": "NOT_ASSESSED_REQUIRES_FAE",
            "board_hil": "NOT_RUN",
            "functional_safety": "NOT_ASSESSED",
            "security": "NOT_ASSESSED",
            "pricing_availability": "NOT_ASSESSED",
        },
        "next_actions": [
            "Review the top target shortlist with an FAE.",
            "Generate a bounded PoC plan from this assessment.",
            "Run exact vendor compile/link and then board HIL; do not infer performance equivalence from source compatibility.",
        ],
    }
    if include_paths:
        assessment["internal"] = scan["internal"]
    assessment["assessment_id"] = canonical_hash({
        "project": assessment["project"],
        "migration": assessment["migration"],
        "boundaries": assessment["boundaries"],
    })[:20]
    return assessment


def customer_safe(assessment: Mapping[str, Any]) -> dict[str, Any]:
    public_fields = {
        "schema_version", "generated_utc", "tool", "privacy", "project",
        "migration", "boundaries", "next_actions", "assessment_id",
    }
    value = json.loads(json.dumps({key: val for key, val in assessment.items() if key in public_fields}))
    value["privacy"] = {
        "source_uploaded": False,
        "source_content_embedded": False,
        "source_paths_included": False,
        "customer_safe_by_default": True,
    }
    value["project"]["name"] = "Project " + value["project"]["fingerprint"][:12]
    value["project"].get("cubemx", {}).get("metadata", {}).pop("ProjectManager.ProjectName", None)
    for item in value["migration"].get("coverage", {}).get("skipped_items", []):
        item.pop("path", None)
    for item in value["migration"].get("api_uses", []):
        item.pop("evidence_paths", None)
    return value


def escape(value: Any) -> str:
    return html.escape(str(value), quote=True)


def badge(classification: str) -> str:
    css = {
        "AUTO": "ok", "AUTO_WITH_SERVICE": "low", "NEEDS_DMA_BACKEND": "high",
        "NEEDS_ADAPTATION": "med", "BLOCKED": "bad", "INSUFFICIENT_EVIDENCE": "bad",
    }.get(classification, "neutral")
    return f'<span class="badge {css}">{escape(classification)}</span>'


def render_customer_html(assessment: Mapping[str, Any]) -> str:
    assessment = customer_safe(assessment)
    migration = assessment["migration"]
    rankings = migration["target_rankings"][:3]
    class_rows = "".join(
        f"<tr><td>{escape(CLASS_LABEL[key])}</td><td>{migration['classification_counts'].get(key, 0)}</td></tr>"
        for key in CLASS_ORDER
    )
    target_rows = "".join(
        "<tr>"
        f"<td><strong>{escape(item['device'])}</strong><br><small>{escape(item['target'])}</small></td>"
        f"<td>{item['static_fit_score']}</td><td>{escape(item['status'])}</td>"
        f"<td>{escape('; '.join(item['reasons']))}</td>"
        f"<td>{escape('; '.join(item['gaps']) or 'No static gap observed')}</td>"
        "</tr>"
        for item in rankings
    )
    risk_cards = "".join(
        f'<div class="risk {escape(item["severity"])}"><h3>{escape(item["summary"])}</h3>'
        f'<p>{escape(item["recommended_action"])}</p></div>'
        for item in migration["risks"]
    )
    api_rows = "".join(
        f"<tr><td><code>{escape(item['api'])}</code></td><td>{item['count']}</td>"
        f"<td>{badge(item['classification'])}</td><td>{escape(item['description'])}</td></tr>"
        for item in migration["api_uses"][:100]
    ) or '<tr><td colspan="4">No recognized STM32/CMSIS calls were detected.</td></tr>'
    css = """
    :root{font-family:Inter,Segoe UI,Arial,sans-serif;color:#16202a;background:#f5f7fa}
    body{margin:0}.wrap{max-width:1100px;margin:auto;padding:32px}.hero{background:#fff;padding:28px;border-radius:16px;box-shadow:0 8px 30px #16202a14}
    h1{margin:0 0 8px;font-size:30px}h2{margin-top:34px}small,.muted{color:#637282}.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(220px,1fr));gap:14px}
    .metric,.risk{background:#fff;border-radius:12px;padding:18px;border:1px solid #dde4eb}.metric b{font-size:24px;display:block}.risk.critical{border-left:6px solid #b42318}.risk.high{border-left:6px solid #dc6803}.risk.medium{border-left:6px solid #fdb022}.risk.low{border-left:6px solid #1570ef}.risk.info{border-left:6px solid #12b76a}
    table{width:100%;border-collapse:collapse;background:#fff;border-radius:12px;overflow:hidden}th,td{text-align:left;padding:12px;border-bottom:1px solid #e7ecf1;vertical-align:top}th{background:#eef3f7}.badge{font-size:12px;padding:4px 8px;border-radius:999px;font-weight:700}.ok{background:#dcfae6;color:#067647}.low{background:#d1e9ff;color:#175cd3}.med{background:#fef0c7;color:#b54708}.high{background:#ffead5;color:#b93815}.bad{background:#fee4e2;color:#b42318}.neutral{background:#eaecf0}.notice{background:#fff7e6;border:1px solid #ffd591;padding:16px;border-radius:10px}.footer{margin-top:40px;color:#637282;font-size:12px}
    @media print{body{background:#fff}.wrap{max-width:none;padding:0}.hero,.metric,.risk,table{box-shadow:none;break-inside:avoid}}
    """
    return f"""<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Migration Readiness — {escape(assessment['project']['name'])}</title><style>{css}</style></head><body><main class="wrap">
    <section class="hero"><div class="muted">Offline customer migration assessment</div><h1>{escape(assessment['project']['name'])}</h1><p>Assessment ID <code>{escape(assessment['assessment_id'])}</code> · Generated {escape(assessment['generated_utc'])}</p><div class="notice"><strong>What this report proves:</strong> source/API migration readiness and static target fit. <strong>What it does not prove:</strong> performance equivalence, board behavior, safety, security, price, availability, or production readiness. Those remain FAE/HIL activities.</div></section>
    <h2>Executive summary</h2><section class="grid"><div class="metric"><span>Overall classification</span><b>{badge(migration['overall_classification'])}</b></div><div class="metric"><span>API-name recognition (not semantic coverage)</span><b>{migration['coverage']['recognized_fraction']*100:.1f}%</b></div><div class="metric"><span>Migration effort band</span><b>{escape(migration['effort']['band'])}</b><small>Confidence {escape(migration['effort']['confidence'])}</small></div><div class="metric"><span>Files scanned locally</span><b>{assessment['project']['files_scanned']}</b><small>No source uploaded</small></div></section>
    <h2>Observed migration work</h2><table><thead><tr><th>Category</th><th>Observed calls</th></tr></thead><tbody>{class_rows}</tbody></table>
    <h2>Target shortlist</h2><table><thead><tr><th>Target</th><th>Static fit</th><th>Status</th><th>Why it fits</th><th>Open gaps</th></tr></thead><tbody>{target_rows}</tbody></table>
    <h2>Risks and next actions</h2><section class="grid">{risk_cards}</section>
    <h2>Detected APIs</h2><table><thead><tr><th>API</th><th>Count</th><th>Classification</th><th>Meaning</th></tr></thead><tbody>{api_rows}</tbody></table>
    <h2>Recommended decision path</h2><ol><li>Review the shortlist and constraints with a Microchip FAE.</li><li>Run a bounded PoC using the generated PoC plan.</li><li>Compile with the exact vendor compiler/DFP.</li><li>Measure performance, timing, memory, electrical behavior, and reset behavior on hardware.</li><li>Choose the production landing: compatibility mode, native MCU HAL, MCC/Harmony, or another approved Microchip stack.</li></ol>
    <div class="footer">Generated offline by {escape(TOOL_NAME)} {escape(TOOL_VERSION)}. Source content and source paths are not embedded in this customer report.</div></main></body></html>"""


def render_markdown(assessment: Mapping[str, Any], audience: str) -> str:
    value = customer_safe(assessment) if audience == "customer" else assessment
    migration = value["migration"]
    lines = [
        f"# Migration {audience.title()} Report — {value['project']['name']}", "",
        f"- Assessment ID: `{value['assessment_id']}`",
        f"- Overall: `{migration['overall_classification']}`",
        f"- API-name recognition (not semantic coverage): {migration['coverage']['recognized_fraction']*100:.1f}%",
        f"- Effort band: `{migration['effort']['band']}` ({migration['effort']['confidence']} confidence)",
        f"- Board HIL: `{value['boundaries']['board_hil']}`", "",
        "## Target shortlist", "",
        "| Target | Device | Score | Status | Open gaps |", "|---|---|---:|---|---|",
    ]
    for item in migration["target_rankings"]:
        lines.append(f"| {item['target']} | {item['device']} | {item['static_fit_score']} | {item['status']} | {'; '.join(item['gaps']) or 'None observed statically'} |")
    lines.extend(["", "## Risks", ""])
    for risk in migration["risks"]:
        lines.append(f"- **{risk['severity'].upper()} — {risk['summary']}**: {risk['recommended_action']}")
    lines.extend(["", "## Boundaries", ""])
    for key, val in value["boundaries"].items():
        lines.append(f"- {key}: `{val}`")
    return "\n".join(lines) + "\n"


def render_fae_html(assessment: Mapping[str, Any]) -> str:
    safe = customer_safe(assessment)
    customer = render_customer_html(safe)
    technical = html.escape(json.dumps(assessment, indent=2, sort_keys=True))
    return customer.replace("</main>", f'<h2>Detailed technical appendix</h2><p>This appendix may contain path evidence only when assessment was run with <code>--include-paths</code>.</p><pre style="white-space:pre-wrap;background:#111827;color:#e5e7eb;padding:18px;border-radius:12px">{technical}</pre></main>')






def write_reports(
    assessment: Mapping[str, Any],
    output_dir: pathlib.Path,
    audience: str,
) -> list[pathlib.Path]:
    output_dir.mkdir(parents=True, exist_ok=True)
    written: list[pathlib.Path] = []
    if audience not in {"customer", "technical", "fae", "all"}:
        raise ValueError("unknown report audience")
    audiences = ["customer", "technical"] if audience == "all" else [audience]
    for item in audiences:
        if item == "customer":
            path = output_dir / "customer-readiness.html"
            path.write_text(render_customer_html(assessment), encoding="utf-8", newline="\n")
            json_dump(customer_safe(assessment), output_dir / "assessment.customer.json")
            (output_dir / "customer-readiness.md").write_text(render_markdown(assessment, "customer"), encoding="utf-8", newline="\n")
            written.extend([path, output_dir / "assessment.customer.json", output_dir / "customer-readiness.md"])
        elif item in {"technical", "fae"}:
            stem = "technical-report" if item == "technical" else "fae-technical"
            path = output_dir / f"{stem}.html"
            path.write_text(render_fae_html(assessment), encoding="utf-8", newline="\n")
            (output_dir / f"{stem}.md").write_text(render_markdown(assessment, "technical"), encoding="utf-8", newline="\n")
            written.extend([path, output_dir / f"{stem}.md"])
    return written


def build_poc_plan(assessment: Mapping[str, Any], target: str | None = None) -> dict[str, Any]:
    rankings = assessment["migration"]["target_rankings"]
    chosen = next((item for item in rankings if item["target"] == target), rankings[0]) if target else rankings[0]
    peripherals = sorted(assessment["migration"]["requirements"].get("required_peripherals", []))
    tests: list[dict[str, Any]] = [
        {"gate": "P0", "name": "Exact vendor compile/link", "evidence": ["compiler identity", "DFP identity", "ELF", "HEX", "source fingerprint"]},
        {"gate": "P1", "name": "Board startup and safe GPIO defaults", "evidence": ["programmer log", "reset entry", "pin ownership"]},
    ]
    for peripheral in peripherals:
        if peripheral in {"gpio", "spi", "i2c", "adc", "pwm", "wdt"}:
            tests.append({
                "gate": "P2",
                "name": f"{peripheral.upper()} migrated application proof",
                "evidence": ["native-vs-migrated behavior", "requested-vs-measured", "error-path result"],
            })
    if assessment["migration"]["requirements"].get("requires_proven_dma_backend"):
        tests.append({"gate": "P3", "name": "True DMA executor and interrupt proof", "evidence": ["DMA channel mapping", "IRQ completion", "alignment", "throughput", "CPU load"]})
    return {
        "schema_version": SCHEMA_VERSION,
        "generated_utc": utc_now(),
        "assessment_id": assessment["assessment_id"],
        "target": chosen,
        "scope": tests,
        "acceptance": {
            "static": "All selected exact vendor gates pass on one source commit.",
            "hil": "Measured board evidence exists and authority is EXACT; surrogate evidence remains exploratory.",
            "performance": "FAE records CPU load, memory, latency, throughput, and electrical measurements; no implicit equivalence claim.",
        },
        "hil_state": "NOT_RUN",
    }


def render_poc_markdown(plan: Mapping[str, Any]) -> str:
    lines = [f"# Migration PoC Plan — {plan['target']['device']}", "", f"Assessment: `{plan['assessment_id']}`", "", "## Scope", ""]
    for item in plan["scope"]:
        lines.append(f"- **{item['gate']} — {item['name']}**")
        for evidence in item["evidence"]:
            lines.append(f"  - {evidence}")
    lines.extend(["", "## Acceptance", ""])
    for key, value in plan["acceptance"].items():
        lines.append(f"- {key}: {value}")
    lines.extend(["", f"HIL state: `{plan['hil_state']}`", ""])
    return "\n".join(lines)


def build_nativeization_plan(assessment: Mapping[str, Any], target: str | None = None) -> dict[str, Any]:
    rankings = assessment["migration"]["target_rankings"]
    chosen = next((item for item in rankings if item["target"] == target), rankings[0]) if target else rankings[0]
    actions: list[dict[str, Any]] = []
    for api in assessment["migration"]["api_uses"]:
        if api["classification"] == "AUTO":
            recommendation = "KEEP_COMPAT_INITIALLY_THEN_CONSIDER_NATIVE"
        elif api["classification"] == "AUTO_WITH_SERVICE":
            recommendation = "PORT_TO_NATIVE_ASYNC_LIFECYCLE"
        elif api["classification"] == "NEEDS_DMA_BACKEND":
            recommendation = "TARGET_SPECIFIC_DMA_OR_APPLICATION_REDESIGN"
        elif api["classification"] == "NEEDS_ADAPTATION":
            recommendation = "CONVERT_TO_NATIVE_OR_APPROVED_MICROCHIP_STACK"
        else:
            recommendation = "BLOCKED_SCOPE_EXTENSION_DECISION"
        actions.append({
            "api": api["api"],
            "classification": api["classification"],
            "recommendation": recommendation,
            "reason_code": api["reason_code"],
        })
    return {
        "schema_version": SCHEMA_VERSION,
        "generated_utc": utc_now(),
        "assessment_id": assessment["assessment_id"],
        "target": chosen,
        "landing_options": chosen.get("native_landing", []),
        "actions": actions,
        "policy": [
            "Compatibility mode is a migration bridge, not a permanent requirement.",
            "Nativeization must preserve tested semantics before removing compatibility calls.",
            "MCC/Harmony/Zephyr landing selection requires product and FAE review.",
        ],
    }


def zip_deterministic(output: pathlib.Path, root: pathlib.Path, files: Sequence[pathlib.Path]) -> None:
    output.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(output, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for path in sorted(files, key=lambda item: item.relative_to(root).as_posix()):
            rel = path.relative_to(root).as_posix()
            info = zipfile.ZipInfo(rel, date_time=(2020, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = (0o755 if os.access(path, os.X_OK) else 0o644) << 16
            archive.writestr(info, path.read_bytes())


def write_hash_manifest(root: pathlib.Path, files: Sequence[pathlib.Path]) -> pathlib.Path:
    lines = [f"{sha256_file(path)}  {path.relative_to(root).as_posix()}" for path in sorted(files)]
    target = root / "SHA256SUMS"
    target.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    return target


def package_customer_report(assessment: Mapping[str, Any], report_dir: pathlib.Path, output: pathlib.Path) -> None:
    with tempfile.TemporaryDirectory(prefix="migration-customer-") as temp_name:
        root = pathlib.Path(temp_name)
        safe = customer_safe(assessment)
        json_dump(safe, root / "assessment.customer.json")
        (root / "customer-readiness.html").write_text(render_customer_html(safe), encoding="utf-8", newline="\n")
        (root / "customer-readiness.md").write_text(render_markdown(safe, "customer"), encoding="utf-8", newline="\n")
        (root / "README.txt").write_text(textwrap.dedent(f"""\
            {TOOL_NAME} customer report package

            Assessment ID: {safe['assessment_id']}
            Generated offline: {safe['generated_utc']}
            Source uploaded: no
            Source content embedded: no
            Source paths embedded: no
            Board HIL: {safe['boundaries']['board_hil']}

            Open customer-readiness.html in a browser. The report is a source/API
            readiness assessment, not a performance-equivalence or production approval.
            """), encoding="utf-8", newline="\n")
        files = [path for path in root.iterdir() if path.is_file()]
        files.append(write_hash_manifest(root, files))
        zip_deterministic(output, root, files)


def build_evidence_pack(
    assessment: Mapping[str, Any],
    output: pathlib.Path,
    report_dir: pathlib.Path | None,
    build_evidence: Sequence[pathlib.Path],
    hil_evidence: Sequence[pathlib.Path],
    hil_state: str,
) -> None:
    if hil_state == "PASS" and not hil_evidence:
        raise ValueError("HIL PASS requires at least one explicit HIL evidence file")
    with tempfile.TemporaryDirectory(prefix="migration-evidence-") as temp_name:
        root = pathlib.Path(temp_name)
        json_dump(assessment, root / "assessment.json")
        manifest: dict[str, Any] = {
            "schema_version": SCHEMA_VERSION,
            "assessment_id": assessment["assessment_id"],
            "generated_utc": utc_now(),
            "static_state": "ASSESSED",
            "hil_state": hil_state,
            "performance_equivalence": assessment["boundaries"]["performance_equivalence"],
            "files": [],
        }
        if report_dir and report_dir.is_dir():
            for path in sorted(report_dir.iterdir()):
                if path.is_file():
                    target = root / "reports" / path.name
                    target.parent.mkdir(parents=True, exist_ok=True)
                    shutil.copy2(path, target)
        for group, paths in (("build-evidence", build_evidence), ("hil-evidence", hil_evidence)):
            for index, path in enumerate(paths):
                if not path.is_file():
                    raise ValueError(f"evidence file not found: {path}")
                target = root / group / f"{index:03d}-{path.name}"
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(path, target)
        files = [path for path in root.rglob("*") if path.is_file()]
        for path in files:
            manifest["files"].append({
                "path": path.relative_to(root).as_posix(),
                "size": path.stat().st_size,
                "sha256": sha256_file(path),
            })
        json_dump(manifest, root / "MANIFEST.json")
        files = [path for path in root.rglob("*") if path.is_file()]
        files.append(write_hash_manifest(root, files))
        zip_deterministic(output, root, files)


def bundle_customer_tool(output: pathlib.Path) -> None:
    repository_root = pathlib.Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory(prefix="migration-tool-") as temp_name:
        root = pathlib.Path(temp_name) / "onigiri-migration"
        (root / "tools").mkdir(parents=True)
        shutil.copy2(pathlib.Path(__file__).resolve(), root / "tools/migration_accelerator.py")
        for rel in ("migration/rules", "migration/schemas"):
            source = repository_root / rel
            if source.is_dir():
                shutil.copytree(source, root / rel)
        for name in ("LICENSE", "NOTICE"):
            source = repository_root / name
            if not source.is_file():
                raise ValueError(f"required distribution notice missing: {name}")
            shutil.copy2(source, root / name)
        docs = root / "docs"
        docs.mkdir(parents=True)
        (docs / "CUSTOMER_OFFLINE_REPORTING.md").write_text(textwrap.dedent("""\
            # Customer offline reporting

            Run entirely on the customer PC:

            ```bash
            python3 tools/migration_accelerator.py customer-report /path/to/project --out report
            ```

            No network access or source upload is used. The customer report excludes
            source paths and project names. Review artifacts before sharing: technical
            metadata and fingerprints remain. Performance equivalence and board HIL
            require separate engineering validation.
            """), encoding="utf-8", newline="\n")
        files = [path for path in root.rglob("*") if path.is_file()]
        files.append(write_hash_manifest(root, files))
        zip_deterministic(output, root, files)


def add_feedback(database: pathlib.Path, record_path: pathlib.Path) -> dict[str, Any]:
    record = json_load(record_path)
    forbidden = {"customer_name", "source_path", "repository_url", "email", "source_code", "salesforce_id"}
    if forbidden.intersection(record):
        raise ValueError("feedback record contains forbidden identifying/source fields")
    allowed = {
        "source_vendor", "source_family", "api_profile", "target", "assessment_classification",
        "estimated_effort_band", "actual_effort_band", "static_result", "hil_result",
        "failure_reason_codes", "notes_tags",
    }
    unknown = set(record) - allowed
    if unknown:
        raise ValueError("unknown feedback fields: " + ", ".join(sorted(unknown)))
    entry = dict(record)
    entry["record_id"] = canonical_hash(record)[:20]
    entry["created_utc"] = utc_now()
    db = {"schema_version": SCHEMA_VERSION, "records": []}
    if database.exists():
        db = json_load(database)
    if not any(item.get("record_id") == entry["record_id"] for item in db["records"]):
        db["records"].append(entry)
    db["records"] = sorted(db["records"], key=lambda item: item["record_id"])
    json_dump(db, database)
    return entry


def summarize_feedback(database: pathlib.Path) -> dict[str, Any]:
    db = json_load(database)
    records = db.get("records", [])
    return {
        "schema_version": SCHEMA_VERSION,
        "record_count": len(records),
        "by_target": dict(Counter(item.get("target", "UNKNOWN") for item in records)),
        "by_source_vendor": dict(Counter(item.get("source_vendor", "UNKNOWN") for item in records)),
        "static_results": dict(Counter(item.get("static_result", "UNKNOWN") for item in records)),
        "hil_results": dict(Counter(item.get("hil_result", "UNKNOWN") for item in records)),
        "calibration_policy": "Generate rule-change proposals only; never auto-edit migration rules.",
    }


def validate_customer_output(path: pathlib.Path) -> None:
    text = path.read_text(encoding="utf-8")
    forbidden = ["source_path", "repository_url", "opportunity_score", "gross_margin", "salesforce"]
    found = [token for token in forbidden if token in text]
    if found:
        raise AssertionError("customer output contains forbidden tokens: " + ", ".join(found))


def self_test(repository_root: pathlib.Path) -> dict[str, Any]:
    corpus_root = repository_root / "migration/corpus"
    expected_path = corpus_root / "expected.json"
    if not expected_path.is_file():
        raise AssertionError(f"corpus expectations missing: {expected_path}")
    expected = json_load(expected_path)
    results: list[dict[str, Any]] = []
    with tempfile.TemporaryDirectory(prefix="migration-selftest-") as temp_name:
        temp = pathlib.Path(temp_name)
        for case in expected["cases"]:
            project = corpus_root / case["path"]
            assessment = assess_project(project, selected_target="auto")
            observed = assessment["migration"]["overall_classification"]
            ok = observed == case["expected_classification"]
            results.append({"case": case["name"], "expected": case["expected_classification"], "observed": observed, "pass": ok})
            if not ok:
                raise AssertionError(f"{case['name']}: expected {case['expected_classification']}, got {observed}")
        sample = assess_project(corpus_root / expected["cases"][0]["path"])
        report_dir = temp / "reports"
        write_reports(sample, report_dir, "all")
        validate_customer_output(report_dir / "customer-readiness.html")
        package_customer_report(sample, report_dir, temp / "customer-package.zip")
        poc = build_poc_plan(sample)
        native = build_nativeization_plan(sample)
        json_dump(poc, temp / "poc.json")
        json_dump(native, temp / "native.json")
        build_evidence_pack(sample, temp / "evidence.zip", report_dir, [], [], "NOT_RUN")
        for archive in (temp / "customer-package.zip", temp / "evidence.zip"):
            with zipfile.ZipFile(archive) as handle:
                bad = handle.testzip()
                if bad is not None:
                    raise AssertionError(f"ZIP CRC failure: {bad}")
    return {
        "tool": TOOL_NAME,
        "version": TOOL_VERSION,
        "generated_utc": utc_now(),
        "cases": results,
        "customer_privacy": "PASS",
        "report_generation": "PASS",
        "evidence_pack": "PASS",
        "network_used": False,
    }


def command_assess(args: argparse.Namespace) -> None:
    assessment = assess_project(pathlib.Path(args.project), selected_target=args.target, requirements_path=pathlib.Path(args.requirements) if args.requirements else None, include_paths=args.include_paths)
    json_dump(assessment, pathlib.Path(args.output))
    print(f"assessment: {args.output}")
    print(f"classification: {assessment['migration']['overall_classification']}")
    print(f"top target: {assessment['migration']['target_rankings'][0]['device']}")


def command_report(args: argparse.Namespace) -> None:
    assessment = json_load(pathlib.Path(args.assessment))
    written = write_reports(assessment, pathlib.Path(args.out), args.audience)
    for path in written:
        print(path)


def command_customer_report(args: argparse.Namespace) -> None:
    output_dir = pathlib.Path(args.out)
    assessment = assess_project(pathlib.Path(args.project), selected_target=args.target, requirements_path=pathlib.Path(args.requirements) if args.requirements else None, include_paths=False)
    output_dir.mkdir(parents=True, exist_ok=True)
    json_dump(customer_safe(assessment), output_dir / "assessment.customer.json")
    write_reports(assessment, output_dir, "customer")
    package = output_dir / "customer-report-package.zip"
    package_customer_report(assessment, output_dir, package)
    validate_customer_output(output_dir / "customer-readiness.html")
    print(output_dir / "customer-readiness.html")
    print(package)


def command_poc(args: argparse.Namespace) -> None:
    assessment = json_load(pathlib.Path(args.assessment))
    plan = build_poc_plan(assessment, args.target)
    output = pathlib.Path(args.output)
    json_dump(plan, output)
    output.with_suffix(".md").write_text(render_poc_markdown(plan), encoding="utf-8", newline="\n")
    print(output)


def command_nativeize(args: argparse.Namespace) -> None:
    assessment = json_load(pathlib.Path(args.assessment))
    plan = build_nativeization_plan(assessment, args.target)
    json_dump(plan, pathlib.Path(args.output))
    print(args.output)




def command_evidence(args: argparse.Namespace) -> None:
    assessment = json_load(pathlib.Path(args.assessment))
    build_evidence = [pathlib.Path(item) for item in args.build_evidence]
    hil_evidence = [pathlib.Path(item) for item in args.hil_evidence]
    build_evidence_pack(assessment, pathlib.Path(args.output), pathlib.Path(args.report_dir) if args.report_dir else None, build_evidence, hil_evidence, args.hil_state)
    print(args.output)


def command_feedback_add(args: argparse.Namespace) -> None:
    entry = add_feedback(pathlib.Path(args.database), pathlib.Path(args.record))
    print(entry["record_id"])


def command_feedback_summary(args: argparse.Namespace) -> None:
    summary = summarize_feedback(pathlib.Path(args.database))
    if args.output:
        json_dump(summary, pathlib.Path(args.output))
    print(json.dumps(summary, indent=2, sort_keys=True))


def command_self_test(args: argparse.Namespace) -> None:
    root = pathlib.Path(args.root).resolve() if args.root else pathlib.Path(__file__).resolve().parents[1]
    result = self_test(root)
    if args.output:
        json_dump(result, pathlib.Path(args.output))
    print(json.dumps(result, indent=2, sort_keys=True))


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)

    assess = sub.add_parser("assess", help="Scan a customer project and create assessment JSON")
    assess.add_argument("project")
    assess.add_argument("--target", default="auto", choices=["auto", *DEFAULT_TARGETS])
    assess.add_argument("--requirements")
    assess.add_argument("--include-paths", action="store_true", help="Include relative source paths in the detailed technical assessment")
    assess.add_argument("--output", default="assessment.json")
    assess.set_defaults(func=command_assess)

    report = sub.add_parser("report", help="Generate sanitized or detailed technical migration reports")
    report.add_argument("assessment")
    report.add_argument("--audience", choices=["customer", "technical", "fae", "all"], default="all")
    report.add_argument("--out", default="migration-report")
    report.set_defaults(func=command_report)

    customer = sub.add_parser("customer-report", help="One-command offline customer assessment and sanitized report")
    customer.add_argument("project")
    customer.add_argument("--target", default="auto", choices=["auto", *DEFAULT_TARGETS])
    customer.add_argument("--requirements")
    customer.add_argument("--out", default="customer-migration-report")
    customer.set_defaults(func=command_customer_report)

    poc = sub.add_parser("poc-plan", help="Generate bounded PoC scope and HIL evidence plan")
    poc.add_argument("assessment")
    poc.add_argument("--target")
    poc.add_argument("--output", default="poc-plan.json")
    poc.set_defaults(func=command_poc)

    native = sub.add_parser("nativeize", help="Generate compatibility-to-native landing plan")
    native.add_argument("assessment")
    native.add_argument("--target")
    native.add_argument("--output", default="nativeization-plan.json")
    native.set_defaults(func=command_nativeize)

    evidence = sub.add_parser("evidence-pack", help="Create deterministic static/HIL evidence ZIP")
    evidence.add_argument("assessment")
    evidence.add_argument("--report-dir")
    evidence.add_argument("--build-evidence", action="append", default=[])
    evidence.add_argument("--hil-evidence", action="append", default=[])
    evidence.add_argument("--hil-state", choices=["NOT_RUN", "PARTIAL", "PASS", "FAIL"], default="NOT_RUN")
    evidence.add_argument("--output", default="migration-evidence.zip")
    evidence.set_defaults(func=command_evidence)

    bundle = sub.add_parser("bundle-customer-tool", help="Build redistributable offline customer CLI package")
    bundle.add_argument("--output", default="onigiri-migration-tool.zip")
    bundle.set_defaults(func=lambda args: (bundle_customer_tool(pathlib.Path(args.output)), print(args.output)))

    feedback_add = sub.add_parser("feedback-add", help="Add one anonymized project outcome record")
    feedback_add.add_argument("--database", required=True)
    feedback_add.add_argument("--record", required=True)
    feedback_add.set_defaults(func=command_feedback_add)

    feedback_summary = sub.add_parser("feedback-summary", help="Summarize anonymized project outcomes")
    feedback_summary.add_argument("--database", required=True)
    feedback_summary.add_argument("--output")
    feedback_summary.set_defaults(func=command_feedback_summary)

    test = sub.add_parser("self-test", help="Run scanner, corpus, privacy, report, and evidence tests")
    test.add_argument("--root")
    test.add_argument("--output")
    test.set_defaults(func=command_self_test)
    return parser


def main() -> None:
    args = build_parser().parse_args()
    try:
        args.func(args)
    except (ValueError, AssertionError, OSError, json.JSONDecodeError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        raise SystemExit(2) from exc


if __name__ == "__main__":
    main()
