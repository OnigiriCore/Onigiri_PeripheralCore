#!/usr/bin/env python3
"""Inventory a fixed Git tree for publication review; never grant release approval."""
from __future__ import annotations
import argparse
import hashlib
import json
import pathlib
import re
import subprocess

ROOT = pathlib.Path(__file__).resolve().parents[1]

def git(*args: str) -> bytes:
    return subprocess.check_output(["git", "-C", str(ROOT), *args], timeout=60)

def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ref", default="HEAD")
    parser.add_argument("--output", type=pathlib.Path, required=True)
    args = parser.parse_args()
    if args.ref.startswith("-"):
        parser.error("ref must not be an option")
    commit = git("rev-parse", "--verify", args.ref + "^{commit}").decode().strip()
    tree = git("rev-parse", commit + "^{tree}").decode().strip()
    entries, findings = [], []
    for record in git("ls-tree", "-r", "-z", commit).split(b"\0"):
        if not record:
            continue
        info, path_bytes = record.split(b"\t", 1)
        mode, kind, blob = info.decode().split()
        path = path_bytes.decode("utf-8")
        if kind != "blob" or mode not in {"100644", "100755"}:
            findings.append({"path": path, "reason": "NON_REGULAR_GIT_ENTRY"})
            continue
        data = git("cat-file", "blob", blob)
        entries.append({"path": path, "git_blob": blob, "bytes": len(data),
                        "sha256": hashlib.sha256(data).hexdigest()})
        if any(part in {"build", ".toolchain", ".venv", "__pycache__"} for part in pathlib.PurePosixPath(path).parts):
            findings.append({"path": path, "reason": "GENERATED_OR_LOCAL_PATH"})
        if path.startswith(".github/maintenance/") or pathlib.PurePosixPath(path).name.startswith("_publication"):
            findings.append({"path": path, "reason": "TEMPORARY_MAINTENANCE_FILE"})
        if re.search(rb"-----BEGIN (?:RSA |EC |OPENSSH )?PRIVATE KEY-----|gh[pousr]_[A-Za-z0-9]{30,}|github_pat_[A-Za-z0-9_]{40,}", data):
            findings.append({"path": path, "reason": "POTENTIAL_SECRET_REVIEW_REQUIRED"})
        if path.startswith(".github/workflows/") and b"self-hosted" in data:
            findings.append({"path": path, "reason": "EXCLUDE_FROM_PUBLIC_EXPORT_SELF_HOSTED_WORKFLOW"})
    if not any(entry["path"] == "LICENSE" for entry in entries):
        findings.append({"path": "LICENSE", "reason": "RIGHTS_HOLDER_LICENSE_APPROVAL_REQUIRED"})
    report = {"schema_version": 1, "source_commit": commit, "source_tree": tree,
              "files": entries, "findings": findings, "public_release_approved": False,
              "limitations": ["Heuristic secret detection is not a complete confidentiality audit",
                              "No Git history, branch, issue, artifact or ownership clearance is implied",
                              "Human approval of exact export and license remains required"]}
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(json.dumps({"source_commit": commit, "source_tree": tree, "files": len(entries),
                      "findings": len(findings), "public_release_approved": False}))
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
