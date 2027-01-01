"""Evidence for five review decisions. No automatic authorization or concurrency proof."""
import json
from pathlib import Path
import re
import subprocess
import tempfile

# Each row is a local contract anchor, not an approved product requirement.
LINKS = {
    "adc_math": ("adc", "adc_raw_to_uv", "host/test_core.c"),
    "foc_core": ("foc", "foc_step", "host/test_foc_numeric.c"),
    "lan9253_esc": ("ethercat", "lan9253_cycle", "host/test_foc_lan9253.c"),
    "pwm_math": ("pwm", "pwm_quantize", "host/test_pwm.c"),
    "pwm_unsupported": ("pwm_io", "pwm_open", "host/test_pwm.c"),
    "time": ("time", "time_bind", "host/test_core.c"),
    "touch": ("touch", "touch_service", "misra2025/touch_error.c"),
}


def trace(root, sources):
    links = {}
    for stem, (header, suffix, test) in LINKS.items():
        source = f"src/core/{stem}.c"
        if source not in sources:
            raise ValueError("Missing source " + source)
        paths = [f"include/mcu_hal/{header}.h", source, f"tests/{test}"]
        symbol = "mcu_hal_" + suffix
        for path in paths:
            code = re.sub(r"/\*.*?\*/|//[^\n]*", "", (root / path).read_text(), flags=re.S)
            if not re.search(r"\b" + symbol + r"\s*\(", code):
                raise ValueError(f"Missing {symbol} in {path}")
        links[symbol] = paths
    if set(sources) != {p[1] for p in links.values()}:
        raise ValueError("Provide a header and test link for each additional core source")
    return links


def symbols(obj):
    raw = subprocess.check_output(["nm", "-P", str(obj)], text=True, timeout=30)
    return [tuple(line.split()[:2]) for line in raw.splitlines() if line.strip()]


def opaque(root):
    # A second completion of either tag would be rejected by the compiler.
    code = '#include "src/core/pwm_unsupported.c"\n' + ''.join(
        'struct mcu_hal_pwm_' + tag + ' { unsigned char probe; };\n'
        for tag in ("config", "actual"))
    subprocess.run(["clang", "-std=c11", "-Iinclude", "-fsyntax-only", "-x", "c", "-"],
                   input=code, text=True, cwd=root, check=True, timeout=30)


def review(root):
    sources = sorted(p.relative_to(root).as_posix() for p in (root / "src/core").rglob("*.c"))
    links = trace(root, sources)
    opaque(root)
    writable, external, uses = [], {}, {}
    with tempfile.TemporaryDirectory() as d:
        for i, name in enumerate(sources):
            obj = Path(d) / f"unit-{i}.o"
            subprocess.run(["clang", "-std=c11", "-Iinclude", "-O0", "-fno-common",
                            "-c", name, "-o", str(obj)], cwd=root, check=True, timeout=60)
            for symbol, kind in symbols(obj):
                if kind in "BbDdCcGgSs":
                    writable.append([name, symbol])
                if kind in "TDBR":
                    external[symbol] = name
                if kind == "U":
                    uses.setdefault(symbol, []).append(name)
    if writable != [["src/core/time.c", "s_time_source"]]:
        raise ValueError(f"Review mutable storage ownership and startup order: {writable}")
    return {"Dir 2.1": {"host_objects": sources}, "Dir 3.1": links,
            "Dir 4.8": "PWM unsupported unit accepts incomplete config and actual tags",
            "Dir 5.1": {"host_writable_symbols": writable},
            "Rule 8.7": {sym: {"owner": owner, "other_core_units": uses.get(sym, [])}
                         for sym, owner in sorted(external.items())}}


if __name__ == "__main__":
    result = review(Path.cwd())
    Path("build").mkdir(exist_ok=True)
    Path("build/review-evidence.json").write_text(json.dumps(result, indent=2) + "\n")
    print("Evidence collected for five manual decisions. Product review remains open.")
