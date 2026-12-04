#!/usr/bin/env python3
"""Zero-residue guard for legacy APIs and tables (W0-01).

Scans .c/.h files under domains/, components/ and targets/ for forbidden
identifiers. A hit in domains/ or components/ is always a hard failure. A
hit under targets/ must be isolated in tools/legacy_symbols_temp.txt, one
exact repo-relative path per line. The allowlist expires at W1-04 and must
shrink: an entry whose file no longer contains a forbidden symbol is stale
and fails.
"""
from __future__ import annotations

import argparse
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ALLOWLIST = Path("tools/legacy_symbols_temp.txt")
SCAN_ROOTS = ("domains", "components", "targets")
SUFFIXES = (".c", ".h")
SYMBOLS = ("nd_get", "nd_set", "nd_action", "resource_map_698", "CommTab",
           "fr_698_comm", "GET_record_sel_", "device_ops", "nd_os_port_t")
EXPIRY = "W1-04"


def compiled(symbol: str) -> re.Pattern[str]:
    # GET_record_sel_ names a function family (GET_record_sel_0/11), so it
    # matches from its left token boundary. The rest match whole words.
    tail = "" if symbol.endswith("_") else r"(?![A-Za-z0-9_])"
    return re.compile(r"(?<![A-Za-z0-9_])" + re.escape(symbol) + tail)


PATTERNS = tuple((symbol, compiled(symbol)) for symbol in SYMBOLS)


def scan(root: Path = ROOT) -> dict[str, set[str]]:
    hits: dict[str, set[str]] = {}
    for base in SCAN_ROOTS:
        directory = root / base
        if not directory.is_dir():
            continue
        for path in sorted(directory.rglob("*")):
            if not path.is_file() or path.suffix not in SUFFIXES:
                continue
            text = path.read_text(errors="replace")
            found = {symbol for symbol, pattern in PATTERNS
                     if pattern.search(text)}
            if found:
                hits[path.relative_to(root).as_posix()] = found
    return hits


def allowlist_entries(root: Path) -> list[str]:
    path = root / ALLOWLIST
    if not path.is_file():
        return []
    lines = path.read_text(encoding="utf-8").splitlines()
    header = next((line for line in lines if line.strip()), "")
    if not header.startswith("#") or EXPIRY not in header:
        raise ValueError(f"{ALLOWLIST}: first line must state expiry {EXPIRY}")
    entries = [line.strip() for line in lines
               if line.strip() and not line.strip().startswith("#")]
    for entry in entries:
        parts = Path(entry).parts
        if Path(entry).is_absolute() or ".." in parts:
            raise ValueError(f"{ALLOWLIST}: not a repo-relative path: {entry}")
    return entries


def check(root: Path = ROOT) -> list[str]:
    hits = scan(root)
    try:
        allowed = allowlist_entries(root)
    except ValueError as error:
        return [str(error)]

    errors = []
    for path in sorted(hits):
        symbols = ", ".join(sorted(hits[path]))
        if path.startswith(("domains/", "components/")):
            errors.append(f"{path}: forbidden legacy symbol {symbols}")
        elif path not in allowed:
            errors.append(f"{path}: forbidden legacy symbol {symbols} "
                          f"not in {ALLOWLIST}")

    for entry in allowed:
        if not entry.startswith("targets/"):
            errors.append(f"{ALLOWLIST}: {entry} is not under targets/; "
                          "domains/components hits are hard failures")
        if entry not in hits:
            errors.append(f"{ALLOWLIST}: stale entry {entry} no longer "
                          "contains a forbidden symbol")
    return errors


def self_check() -> bool:
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        for base in SCAN_ROOTS:
            (root / base).mkdir()
        (root / "domains" / "clean.h").write_text("int clean(void);\n")
        (root / "components" / "clean.c").write_text("int clean(void);\n")
        (root / "targets" / "clean.c").write_text("int clean(void);\n")
        allowlist = root / ALLOWLIST
        allowlist.parent.mkdir(parents=True)
        allowlist.write_text(f"# Temporary residue; expires {EXPIRY}.\n")

        if check(root):
            print(f"legacy symbols self-check failed: clean tree rejected: "
                  f"{check(root)}")
            return False

        bad = root / "components" / "bad.c"
        bad.write_text("int nd_get(void);\n")
        if not any("components/bad.c" in error for error in check(root)):
            print("legacy symbols self-check failed: nd_get in components passed")
            return False
        bad.unlink()

        bad = root / "domains" / "bad.h"
        bad.write_text("enum { CommTab };\n")
        if not any("domains/bad.h" in error for error in check(root)):
            print("legacy symbols self-check failed: CommTab in domain passed")
            return False

        allowlist.write_text(f"# Temporary residue; expires {EXPIRY}.\n"
                             "domains/bad.h\n")
        if not any("not under targets/" in error for error in check(root)):
            print("legacy symbols self-check failed: allowlisted domain hit passed")
            return False
        bad.unlink()
        allowlist.write_text(f"# Temporary residue; expires {EXPIRY}.\n")

        legacy = root / "targets" / "legacy.c"
        legacy.write_text("int nd_set(void);\n")
        allowlist.write_text(f"# Temporary residue; expires {EXPIRY}.\n"
                             "targets/legacy.c\n")
        if check(root):
            print(f"legacy symbols self-check failed: allowlisted targets hit "
                  f"rejected: {check(root)}")
            return False

        legacy.write_text("int clean(void);\n")
        if not any("stale entry targets/legacy.c" in error for error in check(root)):
            print("legacy symbols self-check failed: stale allowlist entry passed")
            return False
    print("check_legacy_symbols self-check ok")
    return True


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-check", action="store_true")
    args = parser.parse_args()

    if args.self_check:
        return 0 if self_check() else 1

    errors = check()
    for error in errors:
        print(f"error: {error}", file=sys.stderr)
    if errors:
        return 1
    print(f"legacy symbols ok (0 in domains/components, {len(scan())} "
          "allowlisted targets files)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
