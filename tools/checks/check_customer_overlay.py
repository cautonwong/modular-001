#!/usr/bin/env python3
"""Guard customer overlay boundaries and controlled pure-C overlay fixtures."""
from __future__ import annotations

import argparse
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
REQUIRED_FIXTURES = (
    "tests/fixtures/idis_order_overlay/overlay_check.c",
    "tests/fixtures/sg698_order_overlay/overlay_check.c",
)
SHARED_ROOTS = ("domains", "components/core")
MARKERS = re.compile(r"CUSTOMER_OVERLAY|CLIENT_OVERLAY|CUSTOMER_PATCH|"
                     r"CLIENT_PATCH|客户定制")
BAD_NAME = re.compile(r"(customer|client|客户).*(overlay|patch)|"
                      r"(overlay|patch).*(customer|client|客户)",
                      re.IGNORECASE)


def _write(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def validate(root: Path, require_fixtures: bool = True) -> list[str]:
    root = Path(root).resolve()
    errors: list[str] = []
    if require_fixtures:
        for relative in REQUIRED_FIXTURES:
            if not (root / relative).is_file():
                errors.append(f"{relative}: controlled pure-C overlay fixture missing")
    for base in SHARED_ROOTS:
        directory = root / base
        if not directory.is_dir():
            continue
        for path in sorted(directory.rglob("*")):
            if not path.is_file():
                continue
            relative = path.relative_to(root).as_posix()
            lowered = path.name.lower()
            if ("overlay" in lowered or BAD_NAME.search(path.name)
                    or any("overlay" in part.lower()
                           for part in path.relative_to(root).parts[:-1])):
                errors.append(f"{relative}: customer overlay asset forbidden "
                              "in shared layer")
                continue
            if path.suffix not in (".c", ".h"):
                continue
            try:
                text = path.read_text(encoding="utf-8", errors="replace")
            except OSError:
                continue
            match = MARKERS.search(text)
            if match:
                errors.append(f"{relative}: customer overlay/patch marker "
                              f"{match.group(0)!r} in shared layer")
    return errors


def self_check() -> list[str]:
    failures = []
    with tempfile.TemporaryDirectory(prefix="customer-overlay-self-") as tmp:
        root = Path(tmp)
        _write(root / "tests/fixtures/idis_order_overlay/overlay_check.c",
               "int overlay_ok;\n")
        _write(root / "tests/fixtures/sg698_order_overlay/overlay_check.c",
               "int overlay_ok;\n")
        _write(root / "domains/common/a.c", "int a;\n")
        errors = validate(root)
        if errors:
            failures.append(f"clean overlay layout rejected: {errors}")
        _write(root / "domains/common/acme_overlay.c", "int bad;\n")
        if not any("overlay asset forbidden" in error
                   for error in validate(root)):
            failures.append("overlay file in domains/ was accepted")
        (root / "domains/common/acme_overlay.c").unlink()
        _write(root / "components/core/customer_patch.c", "int bad;\n")
        if not any("overlay asset forbidden" in error
                   for error in validate(root)):
            failures.append("customer patch in components/core/ was accepted")
        (root / "components/core/customer_patch.c").unlink()
        _write(root / "domains/common/leak.c", "/* 客户定制 */\n")
        if not any("customer overlay/patch marker" in error
                   for error in validate(root)):
            failures.append("customer marker in shared source was accepted")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    failures = self_check()
    if failures:
        for failure in failures:
            print(f"customer-overlay self-check: {failure}", file=sys.stderr)
        return 1
    print("customer-overlay self-check ok: clean fixtures pass; overlay in "
          "domains/, customer patch in components/core/ and marker reject")
    root = args.root.resolve()
    errors = validate(root)
    for error in errors:
        print(f"customer-overlay: {error}", file=sys.stderr)
    if errors:
        return 1
    overlay_files = sorted(path.relative_to(root).as_posix()
                           for path in root.rglob("*")
                           if path.is_file() and "overlay" in path.name.lower())
    print(f"customer overlay ok ({len(REQUIRED_FIXTURES)} controlled pure-C "
          f"fixtures; {len(overlay_files)} overlay-named files outside shared "
          "domains/components/core)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
