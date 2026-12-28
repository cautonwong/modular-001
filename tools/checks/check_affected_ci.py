#!/usr/bin/env python3
"""Embedded self-check + real repository graph check for --affected CI.

Every invocation first runs six fixture classes (docs-only, single target,
shared component, domain change, conservative full fallback, branch age),
then validates the six live product recipes and the nd check plan JSON.
"""
from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TOOLS = ROOT / "tools"
sys.path.insert(0, str(TOOLS))
sys.path.insert(0, str(TOOLS / "lib"))
import affected
import modules
import product_manifest


def _plan(changed_files: list[str]) -> dict:
    return affected.compute_plan(ROOT, changed_files=changed_files).to_dict()


def self_check() -> list[str]:
    failures: list[str] = []

    def check(condition: bool, message: str) -> None:
        if not condition:
            failures.append(message)

    # 1. docs-only change: affected, no targets, no heavy L0 build.
    docs = _plan(["docs/design/context-map.md"])
    check(docs["mode"] == "affected", f"docs mode: {docs['mode']}")
    check(docs["affected_targets"] == [], f"docs targets: {docs['affected_targets']}")
    check(any("check_doc_evidence" in item for item in docs["l0_checks"]),
          "docs L0 missing check_doc_evidence")
    check(all("cmake" not in item and "ctest" not in item
              and "check_elf_budgets" not in item for item in docs["l0_checks"]),
          f"docs L0 contains a heavy build: {docs['l0_checks']}")

    # 2. single target change: only metering/idis_single.
    single = _plan(["targets/metering/idis_single/app/wiring_comm.c"])
    check(single["mode"] == "affected", f"single target mode: {single['mode']}")
    check(single["affected_targets"] == ["metering/idis_single"],
          f"single target closure: {single['affected_targets']}")

    # 3. shared component change: DLMS hits IDIS, not RNC406.
    dlms = _plan(["components/protocol/dlms/src/nd_dlms_apdu.c"])
    check(dlms["mode"] == "affected", f"dlms mode: {dlms['mode']}")
    check("metering/idis_single" in dlms["affected_targets"],
          f"dlms missing IDIS: {dlms['affected_targets']}")
    check("edge_ai/rnc406_ref" not in dlms["affected_targets"],
          f"dlms falsely hit RNC406: {dlms['affected_targets']}")

    # 4. domain change: all targets whose closure includes domain.metering.
    domain = _plan(["domains/metering/metering.c"])
    expected = ["edge_ai/arc_diag_node",
                "energy_control/bms_pcs_dualcore",
                "energy_control/rn8615_dualcore",
                "metering/idis_single",
                "metering/stategrid_single"]
    check(domain["mode"] == "affected", f"domain mode: {domain['mode']}")
    check(domain["affected_targets"] == expected,
          f"domain closure: {domain['affected_targets']} != {expected}")

    # 5. graph metadata / common core / unmapped non-doc paths force full mode.
    for path in ("tools/lib/modules.py", "CMakeLists.txt", "domains/common/clock.c",
                 "tools/elf_budgets.toml", "modules/nd-core/module.cmake",
                 "status.json"):
        full = _plan([path])
        check(full["mode"] == "full", f"{path} did not force full: {full['mode']}")
        check(bool(full["full_reasons"]), f"{path} has empty full_reasons")

    # 5b. shared infra/soc/<vendor>/common path hits every target of that vendor.
    vendor_common = _plan(["infra/soc/renergy/common/threadx_trap_entry.inc"])
    check(vendor_common["mode"] == "affected",
          f"vendor common mode: {vendor_common['mode']}")
    for target in ("energy_control/rn8615_dualcore", "edge_ai/rnc406_ref"):
        check(target in vendor_common["affected_targets"],
              f"vendor common missed {target}: {vendor_common['affected_targets']}")
    unknown_soc = _plan(["infra/soc/unknownvendor/foo.c"])
    check(unknown_soc["mode"] == "full",
          f"unknown vendor soc did not force full: {unknown_soc['mode']}")
    check(bool(unknown_soc["full_reasons"]), "unknown vendor soc empty full_reasons")

    # 5c. shell checks must not be wrapped with python3.
    for sample in (docs, single, dlms, domain, _plan(["tools/elf_budgets.toml"])):
        for key in ("l0_checks", "l1_checks", "l2_checks", "l3_checks"):
            for command in sample[key]:
                check(not re.search(r"python3\s+\S+\.sh\b", command),
                      f"{key} wraps a shell script with python3: {command}")

    # 6. branch age fixtures: 1-day passes, 5-day exceeds >3-day threshold.
    branch_failures = affected.branch_self_check()
    failures.extend(branch_failures)
    return failures


def real_repo_check() -> list[str]:
    errors: list[str] = []
    units, unit_errors = modules.load(ROOT)
    errors.extend(unit_errors)
    index = {unit["name"]: unit for unit in units}
    manifests = product_manifest.product_paths(ROOT)
    if len(manifests) < 6:
        errors.append(f"expected at least 6 product.toml files, found {len(manifests)}")
    for manifest in manifests:
        try:
            data = product_manifest.load_product(manifest)
        except Exception as error:  # noqa: BLE001 - report parse failures
            errors.append(f"{manifest}: parse failed: {error}")
            continue
        relative = manifest.relative_to(ROOT).as_posix()
        selection = data["selection"]
        selected = list(selection.get("order") or
                        [*selection.get("domains", []),
                         *selection.get("profiles", []),
                         *selection.get("components", [])])
        for name in selected:
            if name not in index:
                errors.append(f"{relative}: unknown component {name}")
        closure, closure_errors = product_manifest.closure(manifest, index)
        if closure_errors:
            errors.extend(closure_errors)
        if not closure:
            errors.append(f"{relative}: empty dependency closure")
        for name in closure:
            for dependency in index.get(name, {}).get("dependencies", []):
                if dependency not in index:
                    errors.append(f"{relative}: {name} -> missing {dependency}")

    plan = subprocess.run(
        [sys.executable, str(TOOLS / "nd.py"), "check", "--affected",
         "--plan", "--json"], cwd=ROOT, capture_output=True, text=True)
    if plan.returncode != 0:
        errors.append(f"nd check --affected --plan --json failed: {plan.stderr.strip()}")
    else:
        try:
            data = json.loads(plan.stdout)
        except json.JSONDecodeError as error:
            errors.append(f"nd plan output is not JSON: {error}")
        else:
            required = ("mode", "full_reasons", "affected_modules",
                        "affected_targets", "affected_unit_tests",
                        "l0_checks", "l1_checks", "l2_checks", "l3_checks")
            for key in required:
                if key not in data:
                    errors.append(f"nd plan missing key {key}")
            if data.get("mode") not in ("affected", "full"):
                errors.append(f"nd plan bad mode {data.get('mode')!r}")
    return errors


def main() -> int:
    global ROOT, TOOLS
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    ROOT = args.root.resolve()
    TOOLS = ROOT / "tools"
    failures = self_check()
    if failures:
        for failure in failures:
            print(f"check_affected_ci self-check: {failure}", file=sys.stderr)
        return 1
    print("check_affected_ci self-check ok: docs-only, single target, shared "
          "component, domain closure, full fallback and branch age fixtures")
    errors = real_repo_check()
    if errors:
        for error in errors:
            print(f"check_affected_ci: {error}", file=sys.stderr)
        return 1
    print("affected ci ok: 6 product graphs parsed, closures linked, "
          "nd check --affected --plan --json valid")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
