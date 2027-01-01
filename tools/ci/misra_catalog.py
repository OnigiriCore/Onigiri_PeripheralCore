"""Account for every guideline separately from executable screening."""
import csv
import hashlib
from pathlib import Path

CATALOG = Path(__file__).resolve().parents[2] / "tests/misra2025/catalog.csv"
IDENTITY = "aaca94e920c4c48b7f7857f4ac212e1686a6a98664417377c78ef169bdc13e38"


def inventory(checks, counts, path=CATALOG):
    with path.open(encoding="utf-8", newline="") as stream:
        rows = list(csv.DictReader(stream))
    ids = {row["id"] for row in rows}
    identity = "\n".join(sorted(r["id"] + "=" + r["category"] for r in rows))
    if (len(rows) != 223 or len(ids) != 223 or
            hashlib.sha256(identity.encode()).hexdigest() != IDENTITY or
            any(not r["review_focus"].strip() for r in rows)):
        raise ValueError("Missing or changed 2025 guideline identity, category or review focus")
    implemented = {}
    for row in rows:
        key = row["id"].removeprefix("Rule ")
        if row["category"] == "Disapplied":
            row["status"] = "DISAPPLIED"
        elif key in checks:
            row.update(status="CANDIDATE" if counts[key] else "PARTIAL_NO_HIT",
                       candidates=counts[key], scope=checks[key])
            implemented[key] = dict(scope=checks[key], category=row["category"], candidates=counts[key])
        else:
            row["status"] = "REVIEW_REQUIRED"
    if set(implemented) != set(checks) or set(counts) - set(implemented):
        raise ValueError("Unknown or disabled check")
    return rows, implemented
