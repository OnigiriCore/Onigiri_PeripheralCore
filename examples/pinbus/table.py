"""Write data only. For custom transitions supply 4096 next_state,output CSV rows."""
import argparse
import csv
from pathlib import Path
import struct


def encode(rows):
    words = []
    for s, y in rows:
        if not (0 <= s < 256 and 0 <= y < 16):
            raise ValueError("state/output out of range")
        words.append((s << 6) | (y & 3) | ((y & 12) << 12))
    if len(words) != 4096:
        raise ValueError("expected exactly 4096 rows")
    return struct.pack("<4096I", *words)


def demo(name):
    for state in range(256):
        for inputs in range(16):
            if name == "counter":
                nxt = 0 if inputs & 4 else (state + (inputs & 1) - ((inputs >> 1) & 1)) & 255
            elif name == "toggle":
                nxt = state ^ inputs
            else:
                raise ValueError("unknown example")
            yield nxt, nxt & 15


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--example", choices=("counter", "toggle"))
    group.add_argument("--csv", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    if args.csv:
        with args.csv.open(encoding="utf-8", newline="") as f:
            image = encode((int(a), int(b)) for a, b in csv.reader(f))
    else:
        image = encode(demo(args.example))
    with args.output.open("xb") as f:
        f.write(image)
