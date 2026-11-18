#!/usr/bin/env python3
"""Ratchet mutable file-scope port pointers in domain and application sources.

The baseline records the bind-once ports that still write a file-scope
pointer. A new pointer or a stale entry fails; delete the port and run
--update to lower the baseline.
"""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BASELINE = ROOT / "tools" / "mutable_globals_baseline.txt"
GLOBAL_POINTER = re.compile(
    r"^\s*static\s+[^;{}()]*\*\s*([A-Za-z_]\w*)\s*(?:=[^;]*)?;",
    re.MULTILINE,
)
COMMENTS = re.compile(r"/\*.*?\*/|//[^\n]*", re.DOTALL)
SELF_CHECK_HIT = "static const nd_example_port_t *bound;\n"
SELF_CHECK_MISS = "static const nd_example_port_t *const bound = &port;\n"


def strip_comments(text: str) -> str:
    return COMMENTS.sub(lambda match: "\n" * match.group(0).count("\n"), text)


def pointers(path: Path) -> int:
    return len(GLOBAL_POINTER.findall(strip_comments(path.read_text(errors="replace"))))


def counts() -> dict[str, int]:
    found: dict[str, int] = {}
    for base in ("domain", "application"):
        for path in sorted((ROOT / base).rglob("*.c")):
            rel = path.relative_to(ROOT)
            number = pointers(path)
            if number:
                found[rel.as_posix()] = number
    return found


def load() -> dict[str, int]:
    baseline: dict[str, int] = {}
    for line in BASELINE.read_text(encoding="utf-8").splitlines():
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        path, number = line.rsplit(None, 1)
        baseline[path] = int(number)
    return baseline


def self_check() -> bool:
    return (GLOBAL_POINTER.findall(SELF_CHECK_HIT) == ["bound"]
            and not GLOBAL_POINTER.findall(SELF_CHECK_MISS))


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--update", action="store_true")
    args = parser.parse_args()

    if not self_check():
        print("mutable globals self-check failed: detector missed the bind pattern")
        return 1

    current = counts()
    if args.update:
        lines = ["# file pointers", *[f"{path} {n}" for path, n in current.items()]]
        BASELINE.write_text("\n".join(lines) + "\n", encoding="utf-8")
        print(f"mutable globals baseline updated: {sum(current.values())} pointers")
        return 0

    baseline = load()
    failures = 0
    for path, number in sorted(current.items()):
        allowed = baseline.get(path, 0)
        if number > allowed:
            print(f"{path}: {number} mutable port pointers, baseline {allowed}")
            failures += 1
    for path in sorted(set(baseline) - set(current)):
        print(f"{path}: baseline entry is stale")
        failures += 1
    if failures:
        return 1
    print(f"mutable globals ok ({sum(current.values())} pointers, {len(current)} files)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
