#!/usr/bin/env python3
"""Validate docs/verification-tiers.md paths, tiers and dependency direction."""
from __future__ import annotations

import argparse
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HEADER = ["资产", "路径", "档位", "依赖/说明"]
TIERS = {"REFERENCE", "LEGACY"}


def _write(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def parse_doc(path: Path) -> tuple[list[dict], list[str]]:
    if not path.is_file():
        return [], [f"{path}: missing verification tiers document"]
    lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    header_at = None
    for index, line in enumerate(lines):
        if not line.strip().startswith("|"):
            continue
        cells = [cell.strip() for cell in line.strip().strip("|").split("|")]
        if cells == HEADER:
            header_at = index
            break
    if header_at is None:
        return [], [f"{path}: missing verification tiers table header"]
    rows = []
    errors = []
    for number, line in enumerate(lines[header_at + 1:], header_at + 2):
        if not line.strip().startswith("|"):
            break
        cells = [cell.strip() for cell in line.strip().strip("|").split("|")]
        if all(re.fullmatch(r":?-{2,}:?", cell) for cell in cells if cell):
            continue
        if len(cells) != len(HEADER):
            errors.append(f"{path}:{number}: expected {len(HEADER)} cells")
            continue
        rows.append({"asset": cells[0], "path": cells[1].strip("`"),
                     "tier": cells[2], "note": cells[3], "line": number})
    return rows, errors


def validate(root: Path, rows: list[dict]) -> list[str]:
    root = Path(root).resolve()
    errors: list[str] = []
    seen: set[str] = set()
    legacy_paths = {row["path"] for row in rows if row["tier"] == "LEGACY"}
    for row in rows:
        label = row["asset"] or row["path"] or f"line {row['line']}"
        for field in ("asset", "path", "tier", "note"):
            if not row[field]:
                errors.append(f"{label}: empty {field}")
        if row["tier"] not in TIERS:
            errors.append(f"{label}: tier must be REFERENCE or LEGACY, got "
                          f"{row['tier']!r}")
        path = row["path"]
        if path in seen:
            errors.append(f"{label}: duplicate path {path}")
        seen.add(path)
        if path and not (root / path).exists():
            errors.append(f"{label}: path does not exist: {path}")
        if row["tier"] == "REFERENCE" and path:
            text = f"{path} {row['note']}"
            for legacy in legacy_paths:
                if legacy and legacy in text:
                    errors.append(
                        f"{label}: REFERENCE asset depends on LEGACY path {legacy}")
            for legacy in legacy_paths:
                if legacy and (path == legacy or path.startswith(legacy.rstrip("/") + "/")):
                    errors.append(
                        f"{label}: REFERENCE path falls inside LEGACY path {legacy}")
    return errors


def self_check() -> list[str]:
    failures = []
    with tempfile.TemporaryDirectory(prefix="verification-tiers-self-") as tmp:
        root = Path(tmp)
        _write(root / "tests/unit/a.c", "int a;\n")
        _write(root / "legacy/golden.bin", "x")
        _write(root / "legacy/check.py", "")
        doc = root / "tiers.md"
        base = (
            "| 资产 | 路径 | 档位 | 依赖/说明 |\n"
            "| --- | --- | --- | --- |\n"
            "| shared | `tests/unit` | REFERENCE | shared unit tests |\n"
            "| golden | `legacy/golden.bin` | LEGACY | legacy bytes |\n")
        _write(doc, base)
        rows, errors = parse_doc(doc)
        if errors or validate(root, rows):
            failures.append(f"valid tiers rejected: {errors} {validate(root, rows)}")
        _write(doc, base + "| dup | `tests/unit` | REFERENCE | duplicate |\n")
        rows, _ = parse_doc(doc)
        if not any("duplicate path" in error for error in validate(root, rows)):
            failures.append("duplicate path accepted")
        _write(doc, base + "| missing | `tests/missing.c` | REFERENCE | x |\n")
        rows, _ = parse_doc(doc)
        if not any("path does not exist" in error for error in validate(root, rows)):
            failures.append("missing path accepted")
        _write(doc, base + "| bad | `legacy/check.py` | OTHER | x |\n")
        rows, _ = parse_doc(doc)
        if not any("tier must be" in error for error in validate(root, rows)):
            failures.append("bad tier accepted")
        _write(doc, base + "| ref-dep | `tests/unit` | REFERENCE | needs legacy/golden.bin |\n")
        rows, _ = parse_doc(doc)
        # duplicate path also fires; require the LEGACY dependency error.
        if not any("depends on LEGACY path" in error for error in validate(root, rows)):
            failures.append("REFERENCE depending on LEGACY path accepted")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    failures = self_check()
    if failures:
        for failure in failures:
            print(f"verification-tiers self-check: {failure}", file=sys.stderr)
        return 1
    print("verification-tiers self-check ok: valid tiers pass; duplicate path, "
          "missing path, bad tier and REFERENCE->LEGACY dependency reject")
    root = args.root.resolve()
    rows, errors = parse_doc(root / "docs" / "verification-tiers.md")
    errors.extend(validate(root, rows))
    for error in errors:
        print(f"verification-tiers: {error}", file=sys.stderr)
    if errors:
        return 1
    reference = sum(1 for row in rows if row["tier"] == "REFERENCE")
    legacy = sum(1 for row in rows if row["tier"] == "LEGACY")
    print(f"verification tiers ok ({len(rows)} assets: REFERENCE={reference}, "
          f"LEGACY={legacy}; all paths exist, no cross-tier dependency)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
