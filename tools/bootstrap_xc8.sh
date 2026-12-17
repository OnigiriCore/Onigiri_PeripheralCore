#!/usr/bin/env bash
set -euo pipefail
SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"

DEST="${HOME}/.cache/microchip"
XC8_URL="${XC8_URL:-https://ww1.microchip.com/downloads/aemDocuments/documents/DEV/ProductDocuments/SoftwareTools/xc8-v4.00-full-install-linux-x64.tar.xz}"
DFP_URL="${DFP_URL:-https://packs.download.microchip.com/Microchip.PIC18F-Q_DFP.1.30.487.atpack}"

while [[ $# -gt 0 ]]; do
  case "$1" in
    --dest) DEST="$2"; shift 2 ;;
    *) echo "unknown arg: $1" >&2; exit 2 ;;
  esac
done

DOWNLOADS="$DEST/downloads"
XC8_DIR="$DEST/xc8"
DFP_DIR="$DEST/packs/PIC18F-Q_DFP"
mkdir -p "$DOWNLOADS" "$XC8_DIR" "$DFP_DIR"

if ! find "$XC8_DIR" -type f -path '*/bin/xc8-cc' -print -quit | grep -q .; then
  curl --fail --location --retry 3 --retry-all-errors \
    "$XC8_URL" -o "$DOWNLOADS/xc8-v4.00-linux-x64.tar.xz"
  python3 "$SCRIPT_DIR/verify_toolchain_download.py" "$XC8_URL" "$DOWNLOADS/xc8-v4.00-linux-x64.tar.xz"
  rm -rf "$XC8_DIR"
  mkdir -p "$XC8_DIR"
  tar -xJf "$DOWNLOADS/xc8-v4.00-linux-x64.tar.xz" -C "$XC8_DIR"
fi

if ! find "$DFP_DIR" -type d -name xc8 -print -quit | grep -q .; then
  curl --fail --location --retry 3 --retry-all-errors \
    "$DFP_URL" -o "$DOWNLOADS/Microchip.PIC18F-Q_DFP.1.30.487.atpack"
  python3 "$SCRIPT_DIR/verify_toolchain_download.py" "$DFP_URL" "$DOWNLOADS/Microchip.PIC18F-Q_DFP.1.30.487.atpack"
  rm -rf "$DFP_DIR"
  mkdir -p "$DFP_DIR"
  python3 - "$DOWNLOADS/Microchip.PIC18F-Q_DFP.1.30.487.atpack" "$DFP_DIR" <<'PY'
import pathlib
import sys
import zipfile

source = pathlib.Path(sys.argv[1])
destination = pathlib.Path(sys.argv[2])
with zipfile.ZipFile(source) as archive:
    archive.extractall(destination)
PY
fi

XC8_BIN="$(find "$XC8_DIR" -type f -path '*/bin/xc8-cc' -print -quit)"
DFP_XC8="$(find "$DFP_DIR" -type d -name xc8 -print -quit)"
test -n "$XC8_BIN"
test -n "$DFP_XC8"
XC8_ROOT="$(dirname "$(dirname "$XC8_BIN")")"
PIC18F_Q_DFP_ROOT="$(dirname "$DFP_XC8")"

cat > "$DEST/env.sh" <<ENV
export XC8_ROOT="$XC8_ROOT"
export PIC18F_Q_DFP_ROOT="$PIC18F_Q_DFP_ROOT"
ENV
printf 'created %s\n' "$DEST/env.sh"
