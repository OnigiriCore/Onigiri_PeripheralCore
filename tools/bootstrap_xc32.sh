#!/usr/bin/env bash
set -euo pipefail
SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"

DEST="${HOME}/.cache/microchip-xc32"
XC32_URL="${XC32_URL:-https://ww1.microchip.com/downloads/aemDocuments/documents/DEV/ProductDocuments/SoftwareTools/xc32-v6.00-full-install-linux-x64.tar.xz}"
: "${DFP_URL:?set DFP_URL}"
: "${DFP_NAME:?set DFP_NAME}"
: "${DFP_ARCHIVE:?set DFP_ARCHIVE}"
: "${DFP_DEVICE:?set DFP_DEVICE}"

while [[ $# -gt 0 ]]; do
  case "$1" in
    --dest) DEST="$2"; shift 2 ;;
    *) echo "unknown arg: $1" >&2; exit 2 ;;
  esac
done

DOWNLOADS="$DEST/downloads"
COMPILER_DIR="$DEST/xc32"
DFP_DIR="$DEST/packs/$DFP_NAME"
DFP_ROOT_MARKER="$DFP_DIR/.mcu-hal-device-root"
mkdir -p "$DOWNLOADS" "$COMPILER_DIR" "$DFP_DIR"

resolve_dfp_root() {
  python3 - "$DFP_DIR" "$DFP_DEVICE" "$DFP_ROOT_MARKER" <<'PY'
from __future__ import annotations

import pathlib
import sys

pack_root = pathlib.Path(sys.argv[1]).resolve()
device = sys.argv[2].lower()
marker = pathlib.Path(sys.argv[3])


def valid(candidate: pathlib.Path) -> bool:
    xc32 = candidate / "xc32"
    if not xc32.is_dir():
        return False
    for path in xc32.rglob("*"):
        if path.is_file() and path.suffix.lower() == ".ld" and device in path.name.lower():
            return True
    return False

if marker.is_file():
    relative = marker.read_text(encoding="utf-8").strip()
    if relative:
        candidate = (pack_root / relative).resolve()
        try:
            candidate.relative_to(pack_root)
        except ValueError:
            pass
        else:
            if valid(candidate):
                print(candidate)
                raise SystemExit(0)

candidates: list[pathlib.Path] = []
for xc32 in sorted(path for path in pack_root.rglob("xc32") if path.is_dir()):
    candidate = xc32.parent.resolve()
    if valid(candidate) and candidate not in candidates:
        candidates.append(candidate)

if len(candidates) != 1:
    rendered = ", ".join(str(path) for path in candidates) or "none"
    print(
        f"unable to resolve one exact-device DFP root for {sys.argv[2]}: {rendered}",
        file=sys.stderr,
    )
    raise SystemExit(1)

relative = candidates[0].relative_to(pack_root).as_posix() or "."
marker.write_text(relative + "\n", encoding="utf-8")
print(candidates[0])
PY
}

if ! find "$COMPILER_DIR" -type f -path '*/bin/xc32-gcc' -print -quit | grep -q .; then
  curl --fail --location --retry 3 --retry-all-errors \
    "$XC32_URL" -o "$DOWNLOADS/xc32-v6.00-linux-x64.tar.xz"
  python3 "$SCRIPT_DIR/verify_toolchain_download.py" "$XC32_URL" "$DOWNLOADS/xc32-v6.00-linux-x64.tar.xz"
  rm -rf "$COMPILER_DIR"
  mkdir -p "$COMPILER_DIR"
  tar -xJf "$DOWNLOADS/xc32-v6.00-linux-x64.tar.xz" -C "$COMPILER_DIR"
fi

if ! DFP_ROOT="$(resolve_dfp_root 2>/dev/null)"; then
  curl --fail --location --retry 3 --retry-all-errors \
    "$DFP_URL" -o "$DOWNLOADS/$DFP_ARCHIVE"
  python3 "$SCRIPT_DIR/verify_toolchain_download.py" "$DFP_URL" "$DOWNLOADS/$DFP_ARCHIVE"
  rm -rf "$DFP_DIR"
  mkdir -p "$DFP_DIR"
  python3 - "$DOWNLOADS/$DFP_ARCHIVE" "$DFP_DIR" <<'PY'
import pathlib
import sys
import zipfile

source = pathlib.Path(sys.argv[1])
destination = pathlib.Path(sys.argv[2])
with zipfile.ZipFile(source) as archive:
    archive.extractall(destination)
PY
  DFP_ROOT="$(resolve_dfp_root)"
fi

COMPILER_BIN="$(find "$COMPILER_DIR" -type f -path '*/bin/xc32-gcc' -print -quit)"
test -n "$COMPILER_BIN"
test -d "$DFP_ROOT/xc32"
XC32_ROOT="$(dirname "$(dirname "$COMPILER_BIN")")"

cat > "$DEST/env-$DFP_NAME.sh" <<ENV
export XC32_ROOT="$XC32_ROOT"
export DFP_ROOT="$DFP_ROOT"
ENV
printf 'created %s\n' "$DEST/env-$DFP_NAME.sh"
printf 'resolved exact-device DFP root: %s\n' "$DFP_ROOT"
