#!/usr/bin/env python3
"""Forbid customer/product #ifdefs in shared domains/ and components/ layers."""
from __future__ import annotations

import argparse
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DIRECTIVE = re.compile(r"^\s*#\s*(if|ifdef|ifndef|elif)\b(.*)$")
PATTERNS = (
    re.compile(r"\bCUSTOMER_[A-Za-z0-9_]*"),
    re.compile(r"\bCLIENT_[A-Za-z0-9_]*"),
    re.compile(r"\bPRODUCT_[A-Za-z0-9_]*"),
    re.compile(r"\bCUST_[A-Za-z0-9_]*"),
    re.compile(r"\bTARGET_IDIS\b"),
    re.compile(r"\bTARGET_STATEGRID\b"),
    re.compile(r"\bBOARD_IDIS\b"),
    re.compile(r"\bBOARD_STATEGRID\b"),
    re.compile(r"客户"),
)


def scan_text(relative: str, text: str) -> list[str]:
    errors: list[str] = []
    for number, line in enumerate(text.splitlines(), 1):
        match = DIRECTIVE.match(line)
        if not match:
            continue
        expression = match.group(2)
        for pattern in PATTERNS:
            hit = pattern.search(expression)
            if hit:
                errors.append(
                    f"{relative}:{number}: customer/product macro in shared "
                    f"layer: {hit.group(0)}")
    return errors


def scan(root: Path) -> tuple[list[str], int]:
    root = Path(root).resolve()
    errors: list[str] = []
    count = 0
    for base in ("domains", "components"):
        directory = root / base
        if not directory.is_dir():
            continue
        for path in sorted(directory.rglob("*")):
            if not path.is_file() or path.suffix not in (".c", ".h"):
                continue
            count += 1
            relative = path.relative_to(root).as_posix()
            errors.extend(scan_text(
                relative, path.read_text(encoding="utf-8", errors="replace")))
    return errors, count


def self_check() -> list[str]:
    failures = []
    clean = "#ifndef CLEAN_HEADER_H\n#define CLEAN_HEADER_H\nint x;\n#endif\n"
    if scan_text("clean.h", clean):
        failures.append("clean shared code rejected")
    for name, text in (
            ("CUSTOMER", "#ifdef CUSTOMER_ACME\n#endif\n"),
            ("PRODUCT", "#if defined(PRODUCT_STATEGRID)\n#endif\n"),
            ("Chinese", "#ifdef 客户A\n#endif\n"),
            ("TARGET", "#if TARGET_IDIS\n#endif\n"),
            ("CUST", "#ifdef CUST_FOO\n#endif\n")):
        if not scan_text("bad.h", text):
            failures.append(f"{name} ifdef fixture was accepted")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    failures = self_check()
    if failures:
        for failure in failures:
            print(f"customer-ifdefs self-check: {failure}", file=sys.stderr)
        return 1
    print("customer-ifdefs self-check ok: clean shared code passes; "
          "CUSTOMER_/PRODUCT_/TARGET_/客户 fixtures reject")
    errors, count = scan(args.root.resolve())
    for error in errors:
        print(error, file=sys.stderr)
    if errors:
        return 1
    print(f"customer ifdefs ok ({count} shared .c/.h files scanned, 0 hits)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
