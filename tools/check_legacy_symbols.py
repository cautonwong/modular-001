#!/usr/bin/env python3
"""Zero-residue guard for legacy APIs and tables (W0-01).

Scans source suffixes under domains/, components/, infra/ (vendor third-party
code excluded) and targets/ for forbidden identifiers. Any hit is a hard
failure. The expired W1-04 targets allowlist is gone:
tools/legacy_symbols_temp.txt must not exist, and its presence is an error.
"""
from __future__ import annotations

import argparse
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FORBIDDEN_ALLOWLIST = Path("tools/legacy_symbols_temp.txt")
SCAN_ROOTS = ("domains", "components", "infra", "targets")
SKIP_PREFIXES = ("infra/third_party/",)
SUFFIXES = (".c", ".h", ".inc", ".S", ".s", ".cpp", ".cc", ".hpp")
SYMBOLS = ("nd_get", "nd_set", "nd_action", "resource_map_698", "CommTab",
           "fr_698_comm", "GET_record_sel_", "device_ops", "nd_os_port_t",
           "nd_allocator_t")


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
            relative = path.relative_to(root).as_posix()
            if relative.startswith(SKIP_PREFIXES):
                continue
            text = path.read_text(errors="replace")
            found = {symbol for symbol, pattern in PATTERNS
                     if pattern.search(text)}
            if found:
                hits[relative] = found
    return hits


def check(root: Path = ROOT) -> list[str]:
    errors = []
    if (root / FORBIDDEN_ALLOWLIST).is_file():
        errors.append(
            f"{FORBIDDEN_ALLOWLIST} exists: the W1-04 targets allowlist "
            "escape hatch has expired")
    hits = scan(root)
    for path in sorted(hits):
        symbols = ", ".join(sorted(hits[path]))
        errors.append(f"{path}: forbidden legacy symbol {symbols}")
    return errors


def self_check() -> bool:
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        for base in SCAN_ROOTS:
            (root / base).mkdir()
        (root / "tools").mkdir()
        (root / "domains" / "clean.h").write_text("int clean(void);\n")
        (root / "components" / "clean.c").write_text("int clean(void);\n")
        (root / "infra" / "rtos").mkdir()
        (root / "infra" / "rtos" / "clean.c").write_text("int clean(void);\n")
        (root / "infra" / "third_party").mkdir()
        (root / "infra" / "third_party" / "vendor.c").write_text(
            "int nd_get(void);\n")
        (root / "targets" / "clean.c").write_text("int clean(void);\n")

        if check(root):
            print("legacy symbols self-check failed: clean tree rejected: "
                  + repr(check(root)))
            return False

        bad = root / "components" / "bad.c"
        bad.write_text("int nd_get(void);\n")
        if not any("components/bad.c" in error for error in check(root)):
            print("legacy symbols self-check failed: nd_get in components passed")
            return False
        bad.unlink()

        # F2: infra/ drivers are scanned; vendor third-party code is not.
        bad = root / "infra" / "drivers.c"
        bad.write_text("struct device_ops ops;\n")
        if not any("infra/drivers.c" in error for error in check(root)):
            print("legacy symbols self-check failed: device_ops in infra passed")
            return False
        bad.unlink()
        bad = root / "infra" / "rtos" / "bad.h"
        bad.write_text("typedef int nd_allocator_t;\n")
        if not any("infra/rtos/bad.h" in error for error in check(root)):
            print("legacy symbols self-check failed: nd_allocator_t in infra "
                  "passed")
            return False
        bad.unlink()

        # F3: preprocessed and assembly suffixes are scanned.
        for suffix, text in ((".inc", "int fr_698_comm(void);\n"),
                             (".S", "CommTab:\n"),
                             (".s", "CommTab:\n"),
                             (".cpp", "int nd_set(void);\n")):
            bad = root / "targets" / ("bad" + suffix)
            bad.write_text(text)
            if not any(f"targets/bad{suffix}" in error for error in check(root)):
                print(f"legacy symbols self-check failed: {suffix} hit passed")
                return False
            bad.unlink()

        # Any targets hit is a hard failure now (no allowlist).
        bad = root / "targets" / "legacy.c"
        bad.write_text("int nd_set(void);\n")
        if not any("targets/legacy.c" in error for error in check(root)):
            print("legacy symbols self-check failed: targets hit passed")
            return False
        bad.unlink()

        # F1: the expired allowlist file must not exist.
        (root / FORBIDDEN_ALLOWLIST).write_text(
            "# Temporary residue; expires W1-04.\ntargets/legacy.c\n")
        if not any("has expired" in error for error in check(root)):
            print("legacy symbols self-check failed: the expired allowlist "
                  "was accepted")
            return False
        (root / FORBIDDEN_ALLOWLIST).unlink()
    print("check_legacy_symbols self-check ok")
    return True


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-check", action="store_true")
    args = parser.parse_args()

    if not self_check():
        return 1
    if args.self_check:
        return 0

    errors = check()
    for error in errors:
        print(f"error: {error}", file=sys.stderr)
    if errors:
        return 1
    print("legacy symbols ok (0 hits under domains/components/infra/targets)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
