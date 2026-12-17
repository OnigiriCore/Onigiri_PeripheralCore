"""Run the offline host regression suite from a source checkout or archive."""
import os
import shutil
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]


def main():
    for command in (
        "tools/mcu.py smoke",
        "tools/validate_arm_migration.py",
        "harness/mcu_hal/run.py --mode migration",
        "tools/run_pwm_contract.py",
        "tools/validate_board_profiles.py",
        "tools/migration_accelerator.py self-test",
        "-m unittest discover -s tests/migration_accelerator -v",
        "-m unittest discover -s tests/release -v",
        "examples/migration/stm32-representative/run_trials.py --check",
        "examples/migration/actual/validate_migrations.py",
    ):
        print("Running", command, flush=True)
        subprocess.run([sys.executable, *command.split()], check=True, cwd=ROOT)
    dest = ROOT / "build" / "host"
    dest.mkdir(exist_ok=True, parents=True)
    binary = dest / ("foc_test.exe" if os.name == "nt" else "foc_test")
    subprocess.run([os.environ.get("CC") or shutil.which("gcc") or "clang", "-std=c11", "-Wall",
                    "-Wextra", "-Werror", "-pedantic", "-Iinclude",
                    "tests/host/test_foc_lan9253.c", "src/core/time.c",
                    "src/core/foc_core.c", "src/core/lan9253_esc.c",
                    "-o", str(binary)], check=True, cwd=ROOT)
    subprocess.run([str(binary)], check=True, cwd=ROOT)
    print("Host checks passed. Vendor builds and physical measurements are separate.")


if __name__ == "__main__":
    main()
