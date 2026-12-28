#!/usr/bin/env python3
"""Generate deterministic CycloneDX 1.5 SBOM and SOUP license inventory.

Third-party and vendor components without an explicit LICENSE/COPYING file are
honestly marked UNVERIFIED-LICENSE; no SPDX identifier is invented.
"""
from __future__ import annotations

import argparse
import difflib
import hashlib
import json
import re
import subprocess
import sys
import tempfile
import uuid
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SOUP_DOC = Path("docs/security/soup-inventory.md")
SBOM_DOC = Path("docs/security/sbom.cdx.json")
SBOM_SPEC = "1.5"
UNVERIFIED = "UNVERIFIED-LICENSE"
LICENSE_NAMES = ("license", "license.txt", "license.md", "licence",
                 "licence.txt", "copying", "copying.txt", "copyright",
                 "notice")


def _license_spdx(text: str) -> str | None:
    lowered = text.lower()
    if "mit license" in lowered or "permission is hereby granted, free of charge" in lowered:
        return "MIT"
    if "apache license" in lowered and ("version 2.0" in lowered or "version 2" in lowered):
        return "Apache-2.0"
    if "redistribution and use in source and binary forms" in lowered:
        if "neither the name" in lowered or "may not be used to endorse" in lowered:
            return "BSD-3-Clause"
        return "BSD-2-Clause"
    if "gnu general public license" in lowered:
        if "version 3" in lowered:
            return "GPL-3.0-only"
        if "version 2" in lowered:
            return "GPL-2.0-only"
    return None


def _tracked_files(root: Path) -> set[str] | None:
    if not (root / ".git").exists():
        return None
    result = subprocess.run(
        ["git", "-C", str(root), "ls-files"],
        capture_output=True, text=True)
    if result.returncode != 0:
        return None
    return {line.strip() for line in result.stdout.splitlines() if line.strip()}


def _component_files(root: Path, path: Path, tracked: set[str] | None) -> list[Path]:
    if tracked is None:
        return sorted(item for item in path.rglob("*") if item.is_file())
    prefix = path.relative_to(root).as_posix().rstrip("/") + "/"
    return [root / rel for rel in sorted(tracked)
            if rel.startswith(prefix) and (root / rel).is_file()]


def discover_components(root: Path) -> list[dict]:
    root = Path(root).resolve()
    tracked = _tracked_files(root)
    groups: list[tuple[str, Path]] = []
    third_party = root / "infra" / "third_party"
    if third_party.is_dir():
        for path in sorted(third_party.glob("*/*")):
            if path.is_dir() and _component_files(root, path, tracked):
                groups.append((path.relative_to(root).as_posix(), path))
    for path in sorted(root.glob("infra/soc/**/vendor")):
        if path.is_dir() and _component_files(root, path, tracked):
            groups.append((path.relative_to(root).as_posix(), path))
    for base in (root / "tests" / "third_party", root / "tests" / "unity"):
        if base.is_dir():
            for path in sorted(base.iterdir()):
                if path.is_dir() and _component_files(root, path, tracked):
                    groups.append((path.relative_to(root).as_posix(), path))
            if base.name == "unity" and _component_files(root, base, tracked):
                groups.append((base.relative_to(root).as_posix(), base))
    components = []
    seen = set()
    for name, path in sorted(groups):
        if name in seen:
            continue
        seen.add(name)
        files = _component_files(root, path, tracked)
        license_file = None
        for item in files:
            if item.name.lower() in LICENSE_NAMES:
                license_file = item
                break
        spdx = UNVERIFIED
        license_status = "missing_license_file"
        if license_file is not None:
            try:
                text = license_file.read_text(encoding="utf-8", errors="replace")
            except OSError:
                text = ""
            detected = _license_spdx(text)
            if detected:
                spdx = detected
                license_status = "detected"
            else:
                license_status = "unrecognized_license_file"
        components.append({
            "name": name,
            "path": name,
            "files": len(files),
            "license": spdx,
            "license_file": license_file.relative_to(root).as_posix() if license_file else None,
            "license_status": license_status,
        })
    return sorted(components, key=lambda item: item["path"])


def build_sbom(root: Path = ROOT) -> dict:
    components = discover_components(root)
    names = "|".join(f"{item['path']}:{item['files']}:{item['license']}"
                     for item in components)
    serial = uuid.uuid5(uuid.NAMESPACE_URL, "modular-001-sbom:" + names)
    cdx_components = []
    for item in components:
        if item["license"] == UNVERIFIED:
            licenses = [{"license": {"name": UNVERIFIED}}]
        else:
            licenses = [{"license": {"id": item["license"]}}]
        cdx_components.append({
            "type": "library",
            "bom-ref": item["path"],
            "name": item["name"],
            "version": "vendored",
            "licenses": licenses,
            "properties": [
                {"name": "modular-001:path", "value": item["path"]},
                {"name": "modular-001:file-count", "value": str(item["files"])},
                {"name": "modular-001:license-status", "value": item["license_status"]},
                {"name": "modular-001:license-file", "value": item["license_file"] or ""},
            ],
        })
    return {
        "bomFormat": "CycloneDX",
        "specVersion": SBOM_SPEC,
        "serialNumber": f"urn:uuid:{serial}",
        "version": 1,
        "metadata": {
            "timestamp": "2026-12-28T00:00:00Z",
            "tools": [{"vendor": "modular-001", "name": "gen_sbom.py",
                       "version": "1.0"}],
        },
        "components": cdx_components,
    }


def soup_markdown(root: Path = ROOT) -> str:
    components = discover_components(root)
    unverified = [item for item in components if item["license"] == UNVERIFIED]
    lines = [
        "<!-- generated by tools/generators/gen_sbom.py; do not edit by hand -->\n\n",
        "# SOUP Inventory\n\n",
        f"Components: {len(components)}; verified SPDX: "
        f"{len(components) - len(unverified)}; {UNVERIFIED}: {len(unverified)}.\n\n",
        "Licenses are detected only from an explicit LICENSE/COPYING/COPYRIGHT/NOTICE "
        "file in the component directory; missing or unrecognized licenses are marked "
        f"`{UNVERIFIED}` and never guessed.\n\n",
        "| Component | Path | Files | License | License file |\n",
        "| --- | --- | ---: | --- | --- |\n",
    ]
    for item in components:
        license_file = f"`{item['license_file']}`" if item["license_file"] else "missing"
        lines.append(
            f"| `{item['name']}` | `{item['path']}` | {item['files']} | "
            f"`{item['license']}` | {license_file} |\n")
    lines.append(f"\n## {UNVERIFIED}\n\n")
    if unverified:
        for item in unverified:
            lines.append(f"- `{item['path']}` ({item['files']} files): "
                         f"{item['license_status']}\n")
    else:
        lines.append("(none)\n")
    return "".join(lines)


def generate_outputs(root: Path = ROOT) -> tuple[dict, str, str]:
    sbom = build_sbom(root)
    sbom_text = json.dumps(sbom, indent=2, sort_keys=True) + "\n"
    soup_text = soup_markdown(root)
    return sbom, sbom_text, soup_text


def write_outputs(root: Path = ROOT, output: Path | None = None) -> list[Path]:
    sbom, sbom_text, soup_text = generate_outputs(root)
    written = []
    soup_path = root / SOUP_DOC
    soup_path.parent.mkdir(parents=True, exist_ok=True)
    soup_path.write_text(soup_text, encoding="utf-8")
    written.append(soup_path)
    sbom_path = Path(output) if output else root / SBOM_DOC
    sbom_path.parent.mkdir(parents=True, exist_ok=True)
    sbom_path.write_text(sbom_text, encoding="utf-8")
    written.append(sbom_path)
    return written


def check_outputs(root: Path = ROOT) -> list[str]:
    _, sbom_text, soup_text = generate_outputs(root)
    errors = []
    for relative, expected in ((SOUP_DOC, soup_text), (SBOM_DOC, sbom_text)):
        path = root / relative
        if not path.is_file():
            errors.append(f"{relative}: missing generated file")
            continue
        actual = path.read_text(encoding="utf-8", errors="replace")
        if actual != expected:
            diff = list(difflib.unified_diff(
                actual.splitlines(), expected.splitlines(),
                fromfile=str(relative), tofile="generated", lineterm=""))
            errors.append(f"{relative}: drift:\n" + "\n".join(diff[:15]))
    return errors


def _write(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def self_check() -> list[str]:
    failures: list[str] = []
    with tempfile.TemporaryDirectory(prefix="sbom-self-") as tmp:
        root = Path(tmp)
        _write(root / "infra/third_party/vendor/mitlib/LICENSE",
               "MIT License\n\nPermission is hereby granted, free of charge...\n")
        _write(root / "infra/third_party/vendor/mitlib/mitlib.c", "int x;\n")
        _write(root / "infra/third_party/other/nolicense/a.c", "int y;\n")
        _write(root / "tests/third_party/unity/LICENSE.txt", "MIT License\n")
        _write(root / "tests/third_party/unity/src/unity.c", "int z;\n")
        sbom, sbom_text, soup_text = generate_outputs(root)
        if sbom.get("bomFormat") != "CycloneDX" or sbom.get("specVersion") != "1.5":
            failures.append("CycloneDX 1.5 metadata missing")
        by_path = {item["path"]: item for item in discover_components(root)}
        if by_path.get("infra/third_party/vendor/mitlib", {}).get("license") != "MIT":
            failures.append(f"MIT component not detected: {by_path}")
        if (by_path.get("infra/third_party/other/nolicense", {}).get("license")
                != UNVERIFIED):
            failures.append(f"missing license not marked UNVERIFIED: {by_path}")
        if UNVERIFIED not in soup_text or UNVERIFIED not in sbom_text:
            failures.append("UNVERIFIED-LICENSE missing from generated outputs")
        json.loads(sbom_text)
        write_outputs(root)
        if check_outputs(root):
            failures.append(f"write -> check failed: {check_outputs(root)}")
        path = root / SOUP_DOC
        path.write_text(path.read_text(encoding="utf-8") + "x", encoding="utf-8")
        if not check_outputs(root):
            failures.append("one-byte soup tamper was not detected")
        # restore and tamper the SBOM JSON instead
        write_outputs(root)
        path = root / SBOM_DOC
        path.write_text(path.read_text(encoding="utf-8") + " ", encoding="utf-8")
        if not check_outputs(root):
            failures.append("one-byte sbom tamper was not detected")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write", action="store_true")
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--output", type=Path)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    root = args.root.resolve()
    if args.check:
        failures = self_check()
        if failures:
            for failure in failures:
                print(f"sbom self-check: {failure}", file=sys.stderr)
            return 1
        print("sbom self-check ok: MIT detected, missing license marked "
              "UNVERIFIED-LICENSE, write/check byte-identical, tamper rejected")
        errors = check_outputs(root)
        for error in errors:
            print(error, file=sys.stderr)
        if errors:
            return 1
        print("sbom/soup ok: docs/security/soup-inventory.md and "
              "docs/security/sbom.cdx.json byte-identical (CycloneDX 1.5)")
        return 0
    if args.write:
        for path in write_outputs(root, args.output):
            print(f"wrote {path}")
        return 0
    if args.output:
        _, sbom_text, _ = generate_outputs(root)
        args.output.write_text(sbom_text, encoding="utf-8")
        print(f"wrote {args.output}")
        return 0
    parser.error("use --write, --check or --output")
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
