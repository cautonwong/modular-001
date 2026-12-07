#!/usr/bin/env python3
"""Compare two acceptance work trees artifact by artifact.

The acceptance harness writes ``<workdir>/<case>/run-N/`` per run. This tool
pairs runs by numeric order inside each case and compares every file except
``trace.txt``, so a protocol or object-model rewrite can prove byte-identical
external behavior (EEPROM, flash, UART TX and logs). ``trace.txt`` carries
addresses and timing; compare it separately when a boot-line change is
expected.
"""
from __future__ import annotations

import argparse
import re
import sys
import tempfile
from pathlib import Path

EXCLUDE = {"trace.txt"}
RUN_RE = re.compile(r"run-(\d+)")


def runs(case_dir: Path) -> list[Path]:
    found = [p for p in case_dir.iterdir()
             if p.is_dir() and RUN_RE.fullmatch(p.name)]
    return sorted(found, key=lambda p: int(RUN_RE.fullmatch(p.name).group(1)))


def compare(before: Path, after: Path) -> list[str]:
    diffs: list[str] = []
    cases = sorted(p.name for p in before.iterdir() if p.is_dir())
    for case in cases:
        left = runs(before / case)
        right = runs(after / case)
        if len(left) != len(right):
            diffs.append(f"{case}: run count {len(left)} vs {len(right)}")
        for first, second in zip(left, right):
            left_files = {p.name for p in first.iterdir()
                          if p.is_file() and p.name not in EXCLUDE}
            right_files = {p.name for p in second.iterdir()
                           if p.is_file() and p.name not in EXCLUDE}
            if left_files != right_files:
                diffs.append(f"{case}/{first.name}: file set differs "
                             f"{sorted(left_files ^ right_files)}")
                continue
            for name in sorted(left_files):
                if (first / name).read_bytes() != (second / name).read_bytes():
                    diffs.append(f"{case}/{first.name}/{name}")
    return diffs


def self_check() -> int:
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        for side, payload in (("before", b"same"), ("after", b"same")):
            run = root / side / "ACC-X" / "run-1"
            run.mkdir(parents=True)
            (run / "uart-tx.bin").write_bytes(payload)
            (run / "trace.txt").write_text("varies")
        if compare(root / "before", root / "after"):
            print("self-check: identical artifacts were reported as different")
            return 1
        (root / "after/ACC-X/run-1/uart-tx.bin").write_bytes(b"diff")
        if not compare(root / "before", root / "after"):
            print("self-check: a changed artifact was not detected")
            return 1
    print("compare-acceptance self-check ok")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("before", type=Path, nargs="?")
    parser.add_argument("after", type=Path, nargs="?")
    parser.add_argument("--self-check", action="store_true")
    args = parser.parse_args()
    if args.self_check:
        return self_check()
    if args.before is None or args.after is None:
        parser.error("two work directories are required")
    diffs = compare(args.before, args.after)
    for line in diffs[:40]:
        print("DIFF", line)
    print(f"acceptance artifacts: diffs={len(diffs)} "
          f"(trace.txt excluded)")
    return 1 if diffs else 0


if __name__ == "__main__":
    raise SystemExit(main())
