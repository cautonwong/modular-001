#!/usr/bin/env python3
"""Safety tier (L0-L3) and market (global/cn/eu) product gating.

Missing [safety] defaults to tier L0 / market global. The four tiers
incrementally enforce L0 baseline security gates, L1 metrology risk evidence,
L2/L3 storage-wear or formal coverage plus coverage/static-analysis assets,
and EU CRA minimum baseline for market = "eu".
"""
from __future__ import annotations

import argparse
import datetime
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TOOLS = ROOT / "tools"
sys.path.insert(0, str(TOOLS))
sys.path.insert(0, str(TOOLS / "lib"))
sys.path.insert(0, str(TOOLS / "generators"))
import config_solver
import gen_sbom
import modules
import product_manifest

TIERS = ("L0", "L1", "L2", "L3")
DATE = re.compile(r"^\d{4}-\d{2}-\d{2}$")


def _write(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def _risk_docs_errors(root: Path, today: datetime.date) -> list[str]:
    errors: list[str] = []
    proved = root / "docs" / "PROVED-NOT-PROVED.md"
    risk = root / "docs" / "risk-register.md"
    if not proved.is_file() or not proved.read_text(encoding="utf-8",
                                                     errors="replace").strip():
        errors.append("docs/PROVED-NOT-PROVED.md is missing or empty")
    if not risk.is_file():
        errors.append("docs/risk-register.md is missing")
        return errors
    for line in risk.read_text(encoding="utf-8", errors="replace").splitlines():
        if not line.startswith("| ACC-"):
            continue
        cells = [cell.strip() for cell in line.strip("|").split("|")]
        if len(cells) < 8:
            continue
        decision, due = cells[4], cells[5]
        if DATE.match(due):
            due_date = datetime.date.fromisoformat(due)
            if decision != "accept" and due_date < today:
                errors.append(f"docs/risk-register.md: {cells[0]} expired {due}")
    return errors


SIGNATURE_TOKENS = ("ota", "security", "boot", "sign", "upgrade", "ed25519",
                    "esam")


def _has_signature_entry(root: Path, data: dict) -> bool:
    selection = data.get("selection", {})
    names = set()
    for key in ("domains", "profiles", "components"):
        names.update(selection.get(key, []))
    try:
        units, _ = modules.load(root)
        index = {unit["name"]: unit for unit in units}
        solved, _ = config_solver.solve(
            list(names), index, config_solver.load_allowlist(root))
        names.update(solved)
    except Exception:
        pass
    if any(any(token in name.lower() for token in SIGNATURE_TOKENS)
           for name in names):
        return True
    target_dir = root / "targets" / str(data.get("line", "")) / str(
        data.get("target", ""))
    if target_dir.is_dir():
        for path in sorted(item for item in target_dir.rglob("*")
                           if item.is_file()):
            if any(token in path.name.lower() for token in SIGNATURE_TOKENS):
                return True
            try:
                text = path.read_text(encoding="utf-8", errors="replace").lower()
            except OSError:
                continue
            if any(token in text for token in ("signature", "verify", "ota",
                                               "boot_guard", "upgrade")):
                return True
    return False


def evaluate_product(data: dict, root: Path, baseline_ok: bool = True,
                     sbom_ok: bool = True,
                     today: datetime.date | None = None) -> list[str]:
    root = Path(root).resolve()
    today = today or datetime.date.today()
    errors: list[str] = []
    safety = data.get("safety", {})
    tier = safety.get("tier", "L0")
    market = safety.get("market", "global")
    line = data.get("line", "")
    target = f"{line}/{data.get('target', '?')}"
    if tier not in TIERS:
        errors.append(f"{target}: invalid safety tier {tier!r}")
        return errors
    welmec = safety.get("welmec_l_units", [])
    if not baseline_ok:
        errors.append(f"{target}: L0 baseline failed "
                      "(default password or constant-time comparison)")
    if tier in ("L1", "L2", "L3"):
        if (market == "eu" or line == "metering") and not welmec:
            errors.append(f"{target}: L1 requires non-empty safety.welmec_l_units "
                          "for EU or metering products")
        errors.extend(f"{target}: {error}" for error in
                      _risk_docs_errors(root, today))
    if tier in ("L2", "L3"):
        wear = data.get("storage_wear", [])
        formal = root / "formal"
        formal_evidence = formal.is_dir() and any(
            item.is_file() for item in formal.rglob("*"))
        if not wear and not formal_evidence:
            errors.append(f"{target}: {tier} requires [[storage_wear]] or formal "
                          "coverage evidence")
        coverage_assets = (
            (root / "tools/checks/check_coverage.py").is_file()
            and (root / ".github/workflows/static-analysis.yml").is_file())
        if not coverage_assets:
            errors.append(f"{target}: {tier} requires coverage gate "
                          "tools/checks/check_coverage.py and "
                          ".github/workflows/static-analysis.yml")
    if market == "eu":
        if not baseline_ok:
            errors.append(f"{target}: EU CRA requires L0 password/constant-time baseline")
        if not sbom_ok:
            errors.append(f"{target}: EU CRA requires a generatable SBOM")
        if not _has_signature_entry(root, data):
            errors.append(f"{target}: EU CRA requires a secure update/signature entry")
    return errors


def self_check() -> list[str]:
    failures: list[str] = []
    with tempfile.TemporaryDirectory(prefix="safety-tier-self-") as tmp:
        root = Path(tmp)
        _write(root / "docs/PROVED-NOT-PROVED.md", "proved\n")
        _write(root / "docs/risk-register.md",
               "| ID | 优先级 | Owner | 原因 | 决定 | 到期日 | 批准人 | 证据 |\n"
               "|---|---|---|---|---|---|---|---|\n"
               "| ACC-X-001 | P1 | firmware | demo | defer | 2099-01-01 | - | docs/PROVED-NOT-PROVED.md |\n")
        _write(root / "tools/checks/check_coverage.py", "")
        _write(root / ".github/workflows/static-analysis.yml", "name: sa\n")
        _write(root / "components/services/ota_verify/ota_verify.c", "")
        base = {
            "line": "energy_control", "target": "demo",
            "selection": {"domains": [], "profiles": [],
                          "components": ["services.ota_verify"]},
        }
        def evaluate(safety, storage_wear=None, baseline_ok=True, sbom_ok=True):
            data = dict(base)
            data["safety"] = safety
            if storage_wear is not None:
                data["storage_wear"] = storage_wear
            return evaluate_product(data, root, baseline_ok, sbom_ok)

        cases = [
            ("L0 valid", evaluate({"tier": "L0", "market": "global"}), True, None),
            ("L1 valid", evaluate({"tier": "L1", "market": "eu",
                                   "welmec_l_units": ["domain.legal"]}),
             True, None),
        ]
        metering = dict(base)
        metering["line"] = "metering"
        metering["safety"] = {"tier": "L1", "market": "cn"}
        cases.append(("L1 metering missing welmec",
                      evaluate_product(metering, root), False, "welmec_l_units"))
        wear = [{"region": "log", "device": "eeprom", "writes_per_day": 1,
                 "endurance_cycles": 1000000, "sectors": 1,
                 "design_life_years": 1}]
        cases.append(("L2 valid", evaluate({
            "tier": "L2", "market": "global"}, storage_wear=wear), True, None))
        cases.append(("L2 missing wear/formal", evaluate({
            "tier": "L2", "market": "global"}, storage_wear=[]), False,
            "storage_wear"))
        cases.append(("EU missing SBOM", evaluate({
            "tier": "L1", "market": "eu",
            "welmec_l_units": ["domain.legal"]}, sbom_ok=False), False, "SBOM"))
        cases.append(("L0 baseline fail", evaluate({
            "tier": "L0", "market": "global"}, baseline_ok=False), False,
            "L0 baseline"))
        for name, errors, should_pass, needle in cases:
            if should_pass:
                if errors:
                    failures.append(f"{name}: rejected: {errors}")
            elif not any(needle in error for error in errors):
                failures.append(f"{name}: missing {needle!r}; got {errors}")
        # EU without any signature/update entry must fail. Even when another
        # repository path contains ota_verify.c, a product that selects only
        # core.types has zero signature code in its own closure.
        clean_root = Path(tmp) / "nosig"
        _write(clean_root / "docs/PROVED-NOT-PROVED.md", "proved\n")
        _write(clean_root / "docs/risk-register.md", "no rows\n")
        _write(clean_root / "components/services/ota_verify/ota_verify.c", "")
        _write(clean_root / "modules/nd-core/module.cmake",
               "hfp_module_unit(core.types core)\n"
               "hfp_module_source(core.types components/core/types.c)\n")
        _write(clean_root / "components/core/types.c", "")
        eu = dict(base)
        eu["selection"] = {"domains": [], "profiles": [],
                           "components": ["core.types"]}
        eu["safety"] = {"tier": "L1", "market": "eu",
                        "welmec_l_units": ["domain.legal"]}
        errors = evaluate_product(eu, clean_root, baseline_ok=True, sbom_ok=True)
        if not any("signature" in error for error in errors):
            failures.append(
                "EU product selecting only core.types was accepted because "
                f"ota_verify.c exists elsewhere: {errors}")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    failures = self_check()
    if failures:
        for failure in failures:
            print(f"safety-tier self-check: {failure}", file=sys.stderr)
        return 1
    print("safety-tier self-check ok: L0/L1/L2/EU valid pass; missing welmec, "
          "wear, SBOM, baseline and signature fixtures reject")
    root = args.root.resolve()
    errors: list[str] = []
    for script, label in (
            (root / "tools/checks/check_default_password.py", "default password"),
            (root / "tools/checks/check_constant_time_compare.py",
             "constant-time compare")):
        if not script.is_file():
            errors.append(f"L0 baseline gate missing: {script.relative_to(root).as_posix()}")
            continue
        result = subprocess.run([sys.executable, str(script)], cwd=root,
                                capture_output=True, text=True)
        if result.returncode != 0:
            errors.append(f"L0 baseline gate failed ({label}): {result.stderr.strip()}")
    baseline_ok = not errors
    try:
        sbom_ok = bool(gen_sbom.build_sbom(root).get("components"))
    except Exception as error:  # noqa: BLE001
        sbom_ok = False
        errors.append(f"SBOM generation failed: {error}")
    count = 0
    for manifest in sorted(root.glob("targets/*/*/product.toml")):
        data = product_manifest.load_product(manifest)
        count += 1
        errors.extend(evaluate_product(data, root, baseline_ok, sbom_ok))
    for error in errors:
        print(f"safety-tier: {error}", file=sys.stderr)
    if errors:
        return 1
    print(f"safety tier ok ({count} products satisfy their [safety] tier and market; "
          "L0 baseline gates and SBOM generator pass)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
