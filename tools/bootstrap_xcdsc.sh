#!/usr/bin/env bash
set -euo pipefail
SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"

DEST="${HOME}/.cache/microchip-xcdsc"
XCDSC_URL="${XCDSC_URL:-https://ww1.microchip.com/downloads/aemDocuments/documents/DEV/ProductDocuments/SoftwareTools/xc-dsc-v4.00-full-install-linux64.tar.xz}"
DFP_URL="${DFP_URL:-https://packs.download.microchip.com/Microchip.dsPIC33CK-MP_DFP.1.16.521.atpack}"
DFP_NAME="${DFP_NAME:-dsPIC33CK-MP_DFP}"
DFP_ARCHIVE="${DFP_ARCHIVE:-Microchip.dsPIC33CK-MP_DFP.1.16.521.atpack}"

while [[ $# -gt 0 ]]; do
  case "$1" in
    --dest) DEST="$2"; shift 2 ;;
    *) echo "unknown arg: $1" >&2; exit 2 ;;
  esac
done

DOWNLOADS="$DEST/downloads"
COMPILER_DIR="$DEST/xc-dsc"
DFP_DIR="$DEST/packs/$DFP_NAME"
mkdir -p "$DOWNLOADS" "$COMPILER_DIR" "$DFP_DIR"

if ! find "$COMPILER_DIR" -type f -path '*/bin/xc-dsc-gcc' -print -quit | grep -q .; then
  curl --fail --location --retry 3 --retry-all-errors \
    "$XCDSC_URL" -o "$DOWNLOADS/xc-dsc-v4.00-linux64.tar.xz"
  python3 "$SCRIPT_DIR/verify_toolchain_download.py" "$XCDSC_URL" "$DOWNLOADS/xc-dsc-v4.00-linux64.tar.xz"
  rm -rf "$COMPILER_DIR"
  mkdir -p "$COMPILER_DIR"
  tar -xJf "$DOWNLOADS/xc-dsc-v4.00-linux64.tar.xz" -C "$COMPILER_DIR"
fi

if ! find "$DFP_DIR" -type d \( -name xc-dsc -o -name xc16 \) -print -quit | grep -q .; then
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
fi

COMPILER_BIN="$(find "$COMPILER_DIR" -type f -path '*/bin/xc-dsc-gcc' -print -quit)"
DFP_COMPILER_DIR="$(find "$DFP_DIR" -type d \( -name xc-dsc -o -name xc16 \) -print -quit)"
test -n "$COMPILER_BIN"
test -n "$DFP_COMPILER_DIR"
XCDSC_ROOT="$(dirname "$(dirname "$COMPILER_BIN")")"
DFP_ROOT="$(dirname "$DFP_COMPILER_DIR")"

cat > "$DEST/env-$DFP_NAME.sh" <<ENV
export XCDSC_ROOT="$XCDSC_ROOT"
export DFP_ROOT="$DFP_ROOT"
ENV
printf 'created %s\n' "$DEST/env-$DFP_NAME.sh"
