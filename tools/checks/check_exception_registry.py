#!/usr/bin/env python3
"""Validate docs/exception-registry.md rows (schema, expiry and duplicates)."""
from __future__ import annotations

import argparse
import datetime
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HEADER = ["ID", "条款", "理由", "范围", "失效条件/到期日", "审批人", "状态"]
CLAUSE = re.compile(r"^C\d+[a-z]?$")
DATE = re.compile(r"^\d{4}-\d{2}-\d{2}$")


def parse_rows(path: Path) -> tuple[list[list[str]], list[str]]:
    errors: list[str] = []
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
        return [], [f"{path}: missing exception registry header"]
    rows: list[list[str]] = []
    for number, line in enumerate(lines[header_at + 1:], header_at + 2):
        if not line.strip().startswith("|"):
            if rows or line.strip():
                break
            continue
        cells = [cell.strip() for cell in line.strip().strip("|").split("|")]
        if all(re.fullmatch(r":?-{2,}:?", cell) for cell in cells if cell):
            continue
        if len(cells) != len(HEADER):
            errors.append(f"{path}:{number}: expected {len(HEADER)} cells, got {len(cells)}")
            continue
        rows.append(cells)
    return rows, errors


def validate_rows(rows: list[list[str]], today: datetime.date | None = None) -> list[str]:
    today = today or datetime.date.today()
    errors: list[str] = []
    seen: set[str] = set()
    for index, cells in enumerate(rows, 1):
        row_id = cells[0] or f"row#{index}"
        for label, value in zip(HEADER, cells):
            if not value:
                errors.append(f"{row_id}: empty {label}")
        if row_id in seen:
            errors.append(f"{row_id}: duplicate ID")
        seen.add(row_id)
        clause = cells[1]
        if clause and not all(CLAUSE.match(part.strip())
                              for part in re.split(r"[,\u3001]", clause) if part.strip()):
            errors.append(f"{row_id}: invalid clause id {clause!r}")
        expiry = cells[4]
        if expiry and not DATE.match(expiry):
            errors.append(f"{row_id}: expiry must be YYYY-MM-DD: {expiry!r}")
        elif expiry:
            due = datetime.date.fromisoformat(expiry)
            status = cells[6].strip().lower()
            if status != "closed" and due < today:
                errors.append(f"{row_id}: expired exception ({expiry}, status={cells[6]})")
    return errors


def check(root: Path) -> tuple[list[str], int]:
    path = root / "docs" / "exception-registry.md"
    if not path.is_file():
        return [f"{path.relative_to(root)}: missing exception registry"], 0
    rows, errors = parse_rows(path)
    errors.extend(validate_rows(rows))
    return errors, len(rows)


def self_check() -> list[str]:
    failures = []
    valid = [["EXC-001", "C80", "migration", "domains only", "2099-01-01",
              "@cautonwong", "active"]]
    if validate_rows(valid, datetime.date(2026, 12, 28)):
        failures.append("valid row rejected")
    for name, rows, needle in (
            ("missing reason", [["EXC-001", "C80", "", "scope", "2099-01-01",
                                 "owner", "active"]], "empty 理由"),
            ("missing scope", [["EXC-001", "C80", "reason", "", "2099-01-01",
                                "owner", "active"]], "empty 范围"),
            ("expired", [["EXC-001", "C80", "reason", "scope", "2000-01-01",
                          "owner", "active"]], "expired"),
            ("duplicate id", [
                ["EXC-001", "C80", "r", "s", "2099-01-01", "o", "active"],
                ["EXC-001", "C98", "r", "s", "2099-01-01", "o", "active"],
            ], "duplicate ID"),
            ("bad clause", [["EXC-001", "BAD", "r", "s", "2099-01-01",
                             "o", "active"]], "invalid clause")):
        errors = validate_rows(rows, datetime.date(2026, 12, 28))
        if not any(needle in error for error in errors):
            failures.append(f"{name}: expected {needle!r}, got {errors}")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    failures = self_check()
    if failures:
        for failure in failures:
            print(f"exception-registry self-check: {failure}", file=sys.stderr)
        return 1
    print("exception-registry self-check ok: valid row passes; missing reason/"
          "scope, expired, duplicate ID and bad clause reject")
    errors, count = check(args.root.resolve())
    for error in errors:
        print(error, file=sys.stderr)
    if errors:
        return 1
    print(f"exception registry ok ({count} registered rows, 0 schema/expiry errors)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
