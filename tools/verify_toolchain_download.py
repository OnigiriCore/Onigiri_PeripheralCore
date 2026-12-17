#!/usr/bin/env python3
"""Check a reviewed vendor download before a bootstrap extracts or executes it."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path


def verify(url: str, archive: Path) -> None:
    manifest = json.loads(Path(__file__).with_name("toolchain-downloads.json").read_text())
    expected = manifest["downloads"].get(url)
    if expected is None:
        raise ValueError("URL is not in the reviewed toolchain download manifest")
    if archive.stat().st_size != expected["bytes"]:
        raise ValueError("download size differs from the reviewed archive")
    digest = hashlib.sha256()
    with archive.open("rb") as source:
        for block in iter(lambda: source.read(1024 * 1024), b""):
            digest.update(block)
    if digest.hexdigest() != expected["sha256"]:
        raise ValueError("download SHA-256 differs from the reviewed archive")
    print(f"Verified {archive.name}: {digest.hexdigest()}")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("url")
    parser.add_argument("archive", type=Path)
    args = parser.parse_args()
    try:
        verify(args.url, args.archive)
    except (OSError, ValueError, KeyError) as error:
        parser.exit(1, f"Toolchain download rejected: {error}\n")


if __name__ == "__main__":
    main()
