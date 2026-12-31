#!/usr/bin/env python3
"""Delivery KPI and honest 3-tier enforcement gate for C69/C86/C87/C90.

Every invocation first runs the embedded fixture self-check, then scans the
real repository:

* multi-industry proof: at least 5 product lines and 8 products discovered
  from targets/*/*/product.toml with 0 center-whitelist edits;
* C86 branchless toolkit: affected CI, release-tag evidence, customer overlay
  boundary, branch policy and nd new scaffold assets exist;
* C87 honest 3-tier record: docs/delivery-kpi.md carries Tier 1/2/3 budgets,
  measured drill records for bldc_pump and env_monitor, states the G5
  pending_hil boundary and never claims hardware HIL is done while status.json
  G5 is not pass.
"""
from __future__ import annotations

import argparse
import json
import re
import sys
import tempfile
from pathlib import Path

try:
    import tomllib
except ModuleNotFoundError:  # Python 3.10
    import tomli as tomllib

ROOT = Path(__file__).resolve().parents[2]
C86_TOOLS = (
    "tools/lib/affected.py",
    "tools/lib/release_tag.py",
    "tools/lib/scaffold.py",
    "tools/checks/check_customer_overlay.py",
    "tools/checks/check_branch_policy.py",
)
DISCOVERY_SOURCES = ("tools/lib/modules.py", "tools/product_manifest.py")
DELIVERY_DOC = "docs/delivery-kpi.md"
STATUS = "status.json"
MIN_PRODUCT_LINES = 5
MIN_PRODUCTS = 8
HIL_CLAIM = re.compile(
    r"HIL[-_ ]DONE|HIL\s*(?:已完成|已通过)|硬件\s*HIL\s*(?:已完成|已通过)", re.I)


def discover_products(root: Path) -> list[tuple[str, str, str]]:
    products: list[tuple[str, str, str]] = []
    for manifest in sorted(root.glob("targets/*/*/product.toml")):
        try:
            data = tomllib.loads(manifest.read_text(encoding="utf-8"))
        except (OSError, tomllib.TOMLDecodeError):
            continue
        line = data.get("line")
        target = data.get("target")
        if isinstance(line, str) and isinstance(target, str):
            products.append((line, target, manifest.relative_to(root).as_posix()))
    return products


def multi_industry_errors(root: Path) -> list[str]:
    errors: list[str] = []
    products = discover_products(root)
    lines = {line for line, _target, _rel in products}
    if len(lines) < MIN_PRODUCT_LINES:
        errors.append(
            f"multi-industry KPI: only {len(lines)} product lines discovered "
            f"({', '.join(sorted(lines))}); need >= {MIN_PRODUCT_LINES}")
    if len(products) < MIN_PRODUCTS:
        errors.append(
            f"multi-industry KPI: only {len(products)} products discovered; "
            f"need >= {MIN_PRODUCTS}")
    for _line, _target, relative in products:
        manifest = root / relative
        if not (manifest.parent / "module.cmake").is_file():
            errors.append(f"{relative}: missing module.cmake next to product.toml")
    for source in DISCOVERY_SOURCES:
        path = root / source
        if not path.is_file():
            errors.append(f"{source}: missing auto-discovery source")
            continue
        text = path.read_text(encoding="utf-8", errors="replace")
        if "targets/*/*/product.toml" not in text:
            errors.append(
                f"{source}: products must be auto-discovered from "
                "targets/*/*/product.toml without a center whitelist")
    return errors


def c86_toolkit_errors(root: Path) -> list[str]:
    errors: list[str] = []
    for relative in C86_TOOLS:
        path = root / relative
        if not path.is_file() or not path.read_text(
                encoding="utf-8", errors="replace").strip():
            errors.append(f"{relative}: missing C86 branchless toolkit asset")
    return errors


def g5_status(root: Path) -> str:
    status_path = root / STATUS
    if not status_path.is_file():
        return "missing_status"
    try:
        data = json.loads(status_path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError):
        return "corrupt_status"
    for gate in data.get("gates", []):
        if isinstance(gate, dict) and gate.get("id") == "G5":
            return str(gate.get("status", "missing_g5"))
    return "missing_g5"


def delivery_doc_errors(root: Path) -> list[str]:
    errors: list[str] = []
    path = root / DELIVERY_DOC
    if not path.is_file():
        return [f"{DELIVERY_DOC}: missing honest 3-tier delivery record"]
    text = path.read_text(encoding="utf-8", errors="replace")
    for tier in ("Tier 1", "Tier 2", "Tier 3"):
        if tier not in text:
            errors.append(f"{DELIVERY_DOC}: missing {tier} record")
    if "< 1 day" not in text:
        errors.append(f"{DELIVERY_DOC}: Tier 1 budget (< 1 day) is missing")
    if "< 3 days" not in text:
        errors.append(f"{DELIVERY_DOC}: Tier 2 budget (< 3 days) is missing")
    for drill in ("bldc_pump", "env_monitor"):
        if drill not in text:
            errors.append(
                f"{DELIVERY_DOC}: missing measured drill record for {drill}")
    if "pending_hil" not in text and "HIL-PENDING" not in text:
        errors.append(
            f"{DELIVERY_DOC}: must state the G5 HIL pending_hil boundary "
            "honestly")
    status = g5_status(root)
    if status != "pass" and HIL_CLAIM.search(text):
        errors.append(
            f"{DELIVERY_DOC}: claims hardware HIL is done while status.json "
            f"G5 is {status}")
    return errors


def evaluate(root: Path) -> list[str]:
    errors: list[str] = []
    errors.extend(multi_industry_errors(root))
    errors.extend(c86_toolkit_errors(root))
    errors.extend(delivery_doc_errors(root))
    return errors


FIXTURE_DOC = """# Delivery KPI

Tier 1: config/overlay change, budget < 1 day.
Tier 2: new board/driver, budget < 3 days.
Tier 3: new industry/SoC, measured drills bldc_pump and env_monitor.
Hardware G5 bench status stays pending_hil until real bench evidence exists.
"""


def _write(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def _fixture(root: Path, lines: tuple[tuple[str, int], ...],
             doc: str = FIXTURE_DOC, drop_tool: str | None = None) -> None:
    index = 0
    for line, count in lines:
        for _ in range(count):
            index += 1
            target = f"t{index}"
            base = root / "targets" / line / target
            _write(base / "product.toml",
                   f'line = "{line}"\ntarget = "{target}"\n')
            _write(base / "module.cmake", "")
    for relative in C86_TOOLS:
        if relative == drop_tool:
            continue
        _write(root / relative, "# fixture tool\n")
    for relative in DISCOVERY_SOURCES:
        _write(root / relative,
               'def product_paths(root):\n'
               '    return sorted(root.glob("targets/*/*/product.toml"))\n')
    _write(root / STATUS, json.dumps({
        "gates": [{"id": "G5", "status": "pending_hil", "sub_items": []}]}))
    _write(root / DELIVERY_DOC, doc)


def self_check() -> list[str]:
    failures: list[str] = []
    valid_lines = (("metering", 2), ("energy_control", 2), ("edge_ai", 2),
                   ("drive", 1), ("sensor", 1))
    with tempfile.TemporaryDirectory(prefix="delivery-kpi-self-") as tmp:
        root = Path(tmp)
        _fixture(root, valid_lines)
        errors = evaluate(root)
        if errors:
            failures.append(f"valid 3-tier fixture rejected: {errors}")

        root = Path(tmp) / "missing-tier"
        _fixture(root, valid_lines, doc=FIXTURE_DOC.replace("Tier 2", "level B"))
        if not any("missing Tier 2 record" in error for error in evaluate(root)):
            failures.append("missing tier record was accepted")

        root = Path(tmp) / "hil-claim"
        _fixture(root, valid_lines, doc=FIXTURE_DOC + "\nHIL-DONE\n")
        if not any("claims hardware HIL is done" in error
                   for error in evaluate(root)):
            failures.append("HIL-DONE claim while G5 pending_hil was accepted")

        root = Path(tmp) / "few-lines"
        _fixture(root, (("metering", 2), ("energy_control", 2),
                        ("edge_ai", 2), ("drive", 1)))
        if not any("product lines" in error for error in evaluate(root)):
            failures.append("<5 product lines was accepted")

        root = Path(tmp) / "missing-tool"
        _fixture(root, valid_lines, drop_tool="tools/lib/release_tag.py")
        if not any("C86 branchless toolkit" in error for error in evaluate(root)):
            failures.append("missing C86 tool was accepted")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    failures = self_check()
    if failures:
        for failure in failures:
            print(f"delivery-kpi self-check: {failure}", file=sys.stderr)
        return 1
    print("delivery-kpi self-check ok: valid 3-tier record passes; missing "
          "tier, HIL-DONE claim while G5 pending_hil, <5 product lines and "
          "missing C86 tool reject")
    root = args.root.resolve()
    errors = evaluate(root)
    for error in errors:
        print(f"delivery-kpi: {error}", file=sys.stderr)
    if errors:
        return 1
    products = discover_products(root)
    lines = {line for line, _target, _rel in products}
    print(f"delivery-kpi ok: {len(lines)} product lines / {len(products)} "
          f"products auto-discovered, C86 toolkit complete, honest 3-tier "
          f"record present (G5 {g5_status(root)})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
