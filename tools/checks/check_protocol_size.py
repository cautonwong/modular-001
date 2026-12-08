#!/usr/bin/env python3
"""Ratchet line ceilings for components/protocol/{dl698,dl645}/*.c.

The baseline records every tracked adapter source and its logical line count
(`splitlines`, so a missing final newline is stable), plus one `total` line.
A file above its ceiling, a total above its ceiling, or a baseline entry whose
file is gone fails. A new file over 200 lines must be registered; a smaller new
file is tolerated, but its lines still count toward the total ceiling.

--update lowers ceilings and drops vanished files. Adding a file or raising a
file or total ceiling needs --allow-raise "<reason>"; otherwise every rejected
raise is listed, the baseline is not written, and the exit is 1. The reason
lands in the baseline header comment.
"""
from __future__ import annotations

import argparse
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
BASELINE = ROOT / "tools" / "protocol_size_baseline.txt"
PATTERNS = ("components/protocol/dl698/*.c", "components/protocol/dl645/*.c")
NEW_FILE_SOFT = 200


def scan(root: Path) -> dict[str, int]:
    output = subprocess.check_output(
        ["git", "-C", str(root), "ls-files", "-z", "--", *PATTERNS])
    files = {}
    for relative in sorted(name for name in output.decode().split("\0") if name):
        path = root / relative
        if not path.is_file():
            raise SystemExit(f"protocol size: tracked file is missing: {relative}")
        files[relative] = len(path.read_text(encoding="utf-8", errors="replace").splitlines())
    return files


def load(path: Path = BASELINE) -> tuple[dict[str, int], int | None, list[str]]:
    entries: dict[str, int] = {}
    total = None
    errors = []
    if not path.is_file():
        return entries, total, errors
    for number, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        line = raw.split("#", 1)[0].strip()
        if not line:
            continue
        fields = line.split()
        if len(fields) != 2:
            errors.append(f"{path}:{number}: expected `path lines` or `total lines`")
            continue
        try:
            count = int(fields[1])
        except ValueError:
            errors.append(f"{path}:{number}: not a line count: {fields[1]}")
            continue
        if fields[0] == "total":
            total = count
        else:
            entries[fields[0]] = count
    return entries, total, errors


def render(files: dict[str, int], reason: str | None = None) -> str:
    lines = [
        "# <path> <lines>: per-file ceilings for components/protocol/{dl698,dl645}/*.c.",
        "# The last line is `total <lines>`. Refresh with "
        "tools/checks/check_protocol_size.py --update; ceilings only go down.",
    ]
    if reason:
        lines.append(f"# --allow-raise: {reason}")
    lines.extend(f"{path} {count}" for path, count in sorted(files.items()))
    lines.append(f"total {sum(files.values())}")
    return "\n".join(lines) + "\n"


def check(files: dict[str, int], baseline: dict[str, int],
          total: int | None) -> list[str]:
    errors = []
    for path, ceiling in sorted(baseline.items()):
        if path not in files:
            errors.append(f"{path}: baseline entry is stale (file is no longer "
                          "tracked); run --update")
        elif files[path] > ceiling:
            errors.append(f"{path}: {files[path]} lines, ceiling {ceiling}")
    for path, count in sorted(files.items()):
        if path not in baseline and count > NEW_FILE_SOFT:
            errors.append(f"{path}: new file has {count} lines (over "
                          f"{NEW_FILE_SOFT}); register it with --update "
                          "--allow-raise \"<reason>\"")
    actual = sum(files.values())
    if total is None:
        errors.append("baseline has no total line; run --update")
    elif actual > total:
        errors.append(f"total: {actual} lines, ceiling {total}")
    return errors


def update(files: dict[str, int], baseline: dict[str, int], total: int | None,
           reason: str | None) -> tuple[str | None, list[str]]:
    rejected = []
    for path, count in sorted(files.items()):
        if path not in baseline:
            rejected.append(f"{path}: new file ({count} lines)")
        elif count > baseline[path]:
            rejected.append(f"{path}: {baseline[path]} -> {count} lines")
    actual = sum(files.values())
    if total is not None and actual > total:
        rejected.append(f"total: {total} -> {actual} lines")
    if rejected and reason is None:
        return None, rejected
    return render(files, reason), []


def _git(root: Path, *args: str) -> None:
    subprocess.run(["git", "-C", str(root), *args], check=True,
                   stdout=subprocess.DEVNULL)


def self_check() -> bool:
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        _git(root, "init", "-q")
        d698 = root / "components" / "protocol" / "dl698"
        d645 = root / "components" / "protocol" / "dl645"
        d698.mkdir(parents=True)
        d645.mkdir(parents=True)
        (d698 / "a.c").write_text("1\n2\n3\n4\n5\n", encoding="utf-8")
        (d698 / "b.c").write_text("6\n7\n8\n", encoding="utf-8")
        _git(root, "add", "-A")
        files = scan(root)
        expected = {"components/protocol/dl698/a.c": 5,
                    "components/protocol/dl698/b.c": 3}
        if files != expected:
            print(f"protocol size self-check failed: scan found {files}")
            return False
        baseline = dict(expected)
        total = sum(baseline.values())
        if check(files, baseline, total):
            print("protocol size self-check failed: clean tree rejected")
            return False
        with (d698 / "a.c").open("a", encoding="utf-8") as handle:
            handle.write("9\n10\n")
        raised = scan(root)
        errors = check(raised, baseline, total)
        if not any("a.c" in error and "ceiling 5" in error for error in errors):
            print(f"protocol size self-check failed: ceiling raise accepted "
                  f"({errors})")
            return False
        if not any(error.startswith("total:") for error in errors):
            print(f"protocol size self-check failed: total raise accepted "
                  f"({errors})")
            return False
        text, rejected = update(raised, baseline, total, None)
        if text is not None or not rejected:
            print("protocol size self-check failed: silent raise not rejected")
            return False
        text, rejected = update(raised, baseline, total, "self-check")
        if rejected or text is None or "--allow-raise: self-check" not in text:
            print("protocol size self-check failed: reasoned raise not written")
            return False
        _git(root, "rm", "-q", "-f", "components/protocol/dl698/b.c")
        stale = scan(root)
        errors = check(stale, baseline, total)
        if not any("b.c" in error and "stale" in error for error in errors):
            print(f"protocol size self-check failed: stale entry accepted "
                  f"({errors})")
            return False
        (d645 / "c.c").write_text("x\n" * (NEW_FILE_SOFT + 1), encoding="utf-8")
        _git(root, "add", "-A")
        errors = check(scan(root), baseline, total)
        if not any("c.c" in error and "new file" in error for error in errors):
            print(f"protocol size self-check failed: large new file accepted "
                  f"({errors})")
            return False
    print("protocol size self-check ok: ceilings, total, new files, stale "
          "entries, refused and reasoned raises")
    return True


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--update", action="store_true")
    parser.add_argument("--allow-raise", metavar="REASON")
    parser.add_argument("--self-check", action="store_true")
    args = parser.parse_args()
    if args.allow_raise is not None and not args.update:
        parser.error("--allow-raise requires --update")
    if not self_check():
        return 1
    if args.self_check:
        return 0

    files = scan(ROOT)
    baseline, total, errors = load()
    for error in errors:
        print(error, file=sys.stderr)
    if errors:
        return 1
    if args.update:
        reason = args.allow_raise.strip() if args.allow_raise is not None else None
        if reason == "":
            print("--allow-raise needs a non-empty reason", file=sys.stderr)
            return 1
        text, rejected = update(files, baseline, total, reason)
        if rejected:
            for item in rejected:
                print(f"refusing to raise the baseline: {item}", file=sys.stderr)
            print("baseline not written; rerun with --update --allow-raise "
                  "\"<reason>\"", file=sys.stderr)
            return 1
        BASELINE.write_text(text, encoding="utf-8")
        print(f"protocol size baseline updated: {sum(files.values())} lines "
              f"in {len(files)} files")
        return 0

    errors = check(files, baseline, total)
    for error in errors:
        print(f"error: {error}", file=sys.stderr)
    if errors:
        return 1
    print(f"protocol size ok ({sum(files.values())} lines, {len(files)} files, "
          f"total ceiling {total})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
