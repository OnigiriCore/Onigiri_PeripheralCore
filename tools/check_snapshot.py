"""Compare committed files to the reviewed inventory without running build tools."""
import hashlib
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
LIST = "SOURCE.sha256"


def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT)


def main():
    if git("status", "--porcelain", "--untracked-files=all"):
        raise SystemExit("Review local changes and untracked files first.")
    rows = []
    for entry in git("ls-tree", "-r", "-z", "HEAD").split(b"\0"):
        if not entry:
            continue
        meta, path = entry.split(b"\t", 1)
        mode, kind, oid = meta.split()
        if kind != b"blob" or mode not in (b"100644", b"100755"):
            raise SystemExit("Unexpected file type in snapshot.")
        name = path.decode("utf-8")
        if name == LIST:
            continue
        digest = hashlib.sha256(git("cat-file", "blob", oid.decode())).hexdigest()
        rows.append((name, digest))
    expected = "".join(f"{digest}  {name}\n" for name, digest in sorted(rows))
    if not rows or git("show", "HEAD:" + LIST) != expected.encode():
        raise SystemExit("Source list differs. Review added, removed and modified files.")
    print(f"Verified {len(rows)} committed files.")


if __name__ == "__main__":
    main()
