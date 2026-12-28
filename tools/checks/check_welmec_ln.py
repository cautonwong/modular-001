#!/usr/bin/env python3
"""WELMEC 7.2 L/N frozen-region SHA-256 checker.

Products declaring [safety] welmec_l_units must keep the legal (L) unit source
set isolated from non-L private implementation. N-region changes never move the
L-region hash.
"""
from __future__ import annotations

import argparse
import hashlib
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TOOLS = ROOT / "tools"
sys.path.insert(0, str(TOOLS))
sys.path.insert(0, str(TOOLS / "lib"))
import modules
import product_manifest

INCLUDE = re.compile(r'^\s*#\s*include\s*["<]([^">]+)[">]')
FORBIDDEN_L_LAYERS = {"infra", "platform", "product", "legacy"}
FORBIDDEN_L_ROOTS = ("infra/", "targets/", "tests/", "formal/", "tools/")


def _write(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def _unit_files(root: Path, unit: dict) -> list[Path]:
    files: list[Path] = []
    for entry in unit.get("paths", []):
        path = root / entry
        if path.is_file() and path.suffix in (".c", ".h"):
            files.append(path)
        elif path.is_dir():
            files.extend(sorted(p for p in path.rglob("*")
                                if p.is_file() and p.suffix in (".c", ".h")))
    return sorted(set(files))


def _owner_map(index: dict) -> list[tuple[str, str]]:
    owners = []
    for name, unit in index.items():
        for entry in unit.get("paths", []):
            owners.append((entry.rstrip("/"), name))
    owners.sort(key=lambda item: len(item[0]), reverse=True)
    return owners


def _owner_for(relative: str, owners: list[tuple[str, str]]) -> str | None:
    for prefix, name in owners:
        if relative == prefix or relative.startswith(prefix + "/"):
            return name
    return None


def hash_report(root: Path, spec: str) -> dict:
    root = Path(root).resolve()
    product_file = product_manifest.find_product(spec, root)
    data = product_manifest.load_product(product_file)
    safety = data.get("safety", {})
    l_units = list(safety.get("welmec_l_units", []))
    target = f"{data['line']}/{data['target']}"
    units, load_errors = modules.load(root)
    index = {unit["name"]: unit for unit in units}
    owners = _owner_map(index)
    errors = list(load_errors)
    l_set = set(l_units)
    files: set[Path] = set()
    for name in l_units:
        unit = index.get(name)
        if unit is None:
            errors.append(f"{target}: unknown welmec_l_units entry {name}")
            continue
        if unit.get("layer") in FORBIDDEN_L_LAYERS:
            errors.append(f"{target}: L unit {name} layer {unit.get('layer')!r} "
                          "is not a legal metrology unit")
        for dependency in unit.get("dependencies", []):
            if dependency not in l_set:
                errors.append(f"{target}: L unit {name} depends on non-L unit "
                              f"{dependency}")
        for path in _unit_files(root, unit):
            relative = path.relative_to(root).as_posix()
            if relative.startswith(FORBIDDEN_L_ROOTS):
                errors.append(f"{target}: L unit {name} file escapes legal "
                              f"region: {relative}")
            files.add(path)
            text = path.read_text(encoding="utf-8", errors="replace")
            for raw in text.splitlines():
                match = INCLUDE.match(raw)
                if not match:
                    continue
                included = match.group(1)
                if included.startswith(("domains/", "components/", "infra/",
                                        "targets/")):
                    resolved_rel = included
                else:
                    resolved = (path.parent / included).resolve()
                    try:
                        resolved_rel = resolved.relative_to(root).as_posix()
                    except ValueError:
                        continue
                owner = _owner_for(resolved_rel, owners)
                if owner is not None and owner not in l_set:
                    errors.append(
                        f"{target}: L unit {name} includes non-L unit "
                        f"{owner} file {included}")
    lines = []
    file_hashes = []
    for path in sorted(files, key=lambda item: item.relative_to(root).as_posix()):
        relative = path.relative_to(root).as_posix()
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        lines.append(f"{digest}  {relative}\n")
        file_hashes.append({"path": relative, "sha256": digest})
    combined = hashlib.sha256("".join(lines).encode("utf-8")).hexdigest()
    return {
        "target": target,
        "welmec_l_units": sorted(l_units),
        "files": file_hashes,
        "sha256": combined,
        "errors": errors,
    }


def _synthetic_root(root: Path) -> Path:
    _write(root / "modules/nd-test/module.cmake",
           "hfp_module_unit(domain.legal_l domain)\n"
           "hfp_module_source(domain.legal_l domains/legal/l.c)\n"
           "hfp_module_source(domain.legal_l domains/legal/l.h)\n"
           "hfp_module_unit(domain.n_private domain)\n"
           "hfp_module_source(domain.n_private domains/other/n.c)\n"
           "hfp_module_source(domain.n_private domains/other/n.h)\n"
           "hfp_module_unit(infra.leak platform)\n"
           "hfp_module_source(infra.leak infra/leak/bad.c)\n")
    _write(root / "domains/legal/l.c", '#include "domains/legal/l.h"\nint l = 1;\n')
    _write(root / "domains/legal/l.h", "int l;\n")
    _write(root / "domains/other/n.c", "int n = 1;\n")
    _write(root / "domains/other/n.h", "int n;\n")
    _write(root / "infra/leak/bad.c", "int bad;\n")
    _write(root / "tools/elf_budgets.toml", "[settings]\n")
    product = root / "targets/line/prod/product.toml"
    _write(product,
           'schema_version = 2\nname = "line_prod"\nversion = "0.1.0"\n'
           'line = "line"\ntarget = "prod"\n[platform]\nsoc = "v/s"\n'
           'runtimes = ["baremetal"]\n[selection]\ndomains = ["domain.legal_l"]\n'
           'profiles = []\ncomponents = []\n[safety]\ntier = "L1"\n'
           'market = "eu"\nwelmec_l_units = ["domain.legal_l"]\n'
           '[budgets.img]\nrom_bytes = 100\nram_bytes = 200\n'
           'stack_bytes = 10\nwcet_us = 1000\n')
    return product


def self_check() -> list[str]:
    failures: list[str] = []
    with tempfile.TemporaryDirectory(prefix="welmec-ln-self-") as tmp:
        root = Path(tmp)
        product = _synthetic_root(root)
        base = hash_report(root, "line/prod")
        if base["errors"]:
            failures.append(f"clean L fixture rejected: {base['errors']}")
            return failures
        # N-region change must not move the L-region hash.
        (root / "domains/other/n.c").write_text("int n = 2;\n", encoding="utf-8")
        after_n = hash_report(root, "line/prod")
        if after_n["sha256"] != base["sha256"]:
            failures.append("N-region change moved the L-region hash")
        # L-region 1-byte change must move the hash.
        (root / "domains/legal/l.c").write_text(
            '#include "domains/legal/l.h"\nint l = 2;\n', encoding="utf-8")
        after_l = hash_report(root, "line/prod")
        if after_l["sha256"] == base["sha256"]:
            failures.append("L-region change did not move the L-region hash")
        # Restore L file and add an illegal dependency on N.
        (root / "domains/legal/l.c").write_text(
            '#include "domains/legal/l.h"\nint l = 1;\n', encoding="utf-8")
        descriptor = root / "modules/nd-test/module.cmake"
        original = descriptor.read_text(encoding="utf-8")
        descriptor.write_text(original + "hfp_module_uses(domain.legal_l "
                                          "domain.n_private)\n", encoding="utf-8")
        dep = hash_report(root, "line/prod")
        if not any("depends on non-L" in error for error in dep["errors"]):
            failures.append(f"L -> N dependency not rejected: {dep['errors']}")
        descriptor.write_text(original, encoding="utf-8")
        # L source directly includes N private header without declaration.
        (root / "domains/legal/l.c").write_text(
            '#include "domains/legal/l.h"\n'
            '#include "domains/other/n.h"\nint l = 1;\n', encoding="utf-8")
        inc = hash_report(root, "line/prod")
        if not any("includes non-L" in error for error in inc["errors"]):
            failures.append(f"L include of N not rejected: {inc['errors']}")
        (root / "domains/legal/l.c").write_text(
            '#include "domains/legal/l.h"\nint l = 1;\n', encoding="utf-8")
        # L unit cannot be an infra/platform unit.
        text = product.read_text(encoding="utf-8").replace(
            'welmec_l_units = ["domain.legal_l"]',
            'welmec_l_units = ["infra.leak"]')
        product.write_text(text, encoding="utf-8")
        bad_unit = hash_report(root, "line/prod")
        if not any("not a legal metrology unit" in error for error in bad_unit["errors"]):
            failures.append(f"infra L unit accepted: {bad_unit['errors']}")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--print-hash", metavar="LINE/PRODUCT")
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    failures = self_check()
    if failures:
        for failure in failures:
            print(f"welmec-ln self-check: {failure}", file=sys.stderr)
        return 1
    print("welmec-ln self-check ok: L hash stable on N change, moves on L change; "
          "L->N dependency/include and illegal L layer rejected")
    root = args.root.resolve()
    if args.print_hash:
        report = hash_report(root, args.print_hash)
        if report["errors"]:
            for error in report["errors"]:
                print(error, file=sys.stderr)
            return 1
        print(report["sha256"])
        return 0
    checked = 0
    errors: list[str] = []
    for manifest in sorted(root.glob("targets/*/*/product.toml")):
        data = product_manifest.load_product(manifest)
        units = data.get("safety", {}).get("welmec_l_units", [])
        if not units:
            continue
        checked += 1
        target = f"{data['line']}/{data['target']}"
        report = hash_report(root, target)
        errors.extend(report["errors"])
        if not report["errors"]:
            print(f"WELMEC L/N {target}: sha256={report['sha256']} "
                  f"({len(report['files'])} files)")
    for error in errors:
        print(f"welmec-ln: {error}", file=sys.stderr)
    if errors:
        return 1
    print(f"welmec-ln ok (self-check passed; {checked} product(s) declare "
          "welmec_l_units)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
