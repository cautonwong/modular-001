#!/usr/bin/env python3
"""C71: tracked-only third-party license and SBOM SOUP gate (fail-closed GPL)."""
from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SBOM = "docs/security/sbom.cdx.json"
COPYLEFT = re.compile(r"\b(A?L?GPL|GPL[-0-9.]*|AGPL[-0-9.]*|LGPL[-0-9.]*)\b", re.I)
LICENSE_NAMES = ("license", "license.txt", "license.md", "licence",
                 "licence.txt", "copying", "copying.txt", "notice")
GPL_TEXT = re.compile(
    r"gnu\s+(?:lesser\s+|affero\s+)?general\s+public\s+license", re.I)
SPDX_COPYLEFT = re.compile(
    r"SPDX-License-Identifier:.*\b(?:A?L?GPL|GPL|AGPL|LGPL)\b", re.I)
PERMISSIVE = {"MIT", "Apache-2.0", "BSD-2-Clause", "BSD-3-Clause", "ISC"}


def tracked_files(root: Path) -> list[str] | None:
    try:
        out = subprocess.check_output(
            ["git", "-C", str(root), "ls-files", "-z"], stderr=subprocess.DEVNULL)
    except (OSError, subprocess.CalledProcessError):
        return None
    return [item for item in out.decode("utf-8", "replace").split("\0") if item]


def _component_path(component: dict) -> str:
    for prop in component.get("properties", []):
        if prop.get("name") == "modular-001:path" and prop.get("value"):
            return str(prop["value"])
    return str(component.get("bom-ref") or component.get("name") or "")


def analyze(root: Path) -> tuple[list[str], dict[str, int]]:
    errors: list[str] = []
    stats = {"permissive": 0, "unverified": 0, "copyleft": 0}
    tracked = tracked_files(root)
    if tracked is None:
        return ["git ls-files unavailable; cannot scan tracked-only third-party files"], stats
    sbom_path = root / SBOM
    if not sbom_path.is_file():
        return [f"{SBOM}: missing SBOM"], stats
    try:
        sbom = json.loads(sbom_path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as error:
        return [f"{SBOM}: cannot parse: {error}"], stats
    registered: set[str] = set()
    for component in sbom.get("components", []):
        path = _component_path(component)
        if path:
            registered.add(path.rstrip("/"))
        licenses = []
        for entry in component.get("licenses", []):
            lic = entry.get("license", {}) if isinstance(entry, dict) else {}
            name = lic.get("id") or lic.get("name") or ""
            if name:
                licenses.append(str(name))
        if not licenses:
            errors.append(f"{SBOM}: component {path or '?'} has no license field")
        for name in licenses:
            if COPYLEFT.search(name):
                stats["copyleft"] += 1
                errors.append(f"{SBOM}: copyleft license {name!r} rejected for "
                              f"{path or '?'}")
            elif name == "UNVERIFIED-LICENSE":
                stats["unverified"] += 1
            elif name in PERMISSIVE or name == "MIT" or name.startswith("MIT"):
                stats["permissive"] += 1
            else:
                errors.append(f"{SBOM}: unrecognized license policy {name!r} for "
                              f"{path or '?'}")
    third_party = [rel for rel in tracked if rel.startswith("infra/third_party/")]
    for rel in third_party:
        if not any(rel == path or rel.startswith(path + "/") for path in registered):
            errors.append(f"{rel}: unregistered under infra/third_party/ in {SBOM}")
        path = root / rel
        if not path.is_file():
            continue
        text = path.read_text(encoding="utf-8", errors="replace")
        if SPDX_COPYLEFT.search(text):
            stats["copyleft"] += 1
            errors.append(f"{rel}: copyleft SPDX-License-Identifier rejected")
        if path.name.lower() in LICENSE_NAMES and (
                GPL_TEXT.search(text) or COPYLEFT.search(text)):
            stats["copyleft"] += 1
            errors.append(f"{rel}: GPL/AGPL/LGPL license text rejected")
    for path in sorted(registered):
        if path.startswith("infra/third_party/"):
            if not any(rel.startswith(path + "/") for rel in third_party):
                errors.append(f"{SBOM}: phantom third-party component {path}")
    return errors, stats


def _write(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def _git(root: Path, *args: str) -> None:
    subprocess.run(["git", "-C", str(root), *args], check=True,
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def self_check() -> list[str]:
    failures = []
    with tempfile.TemporaryDirectory(prefix="soup-license-self-") as tmp:
        root = Path(tmp)
        _git(root, "init", "-q")
        _write(root / "infra/third_party/vendor/mitlib/LICENSE", "MIT License\n")
        _write(root / "infra/third_party/vendor/mitlib/mitlib.c", "int x;\n")
        sbom = {
            "bomFormat": "CycloneDX",
            "components": [{
                "name": "infra/third_party/vendor/mitlib",
                "bom-ref": "infra/third_party/vendor/mitlib",
                "licenses": [{"license": {"id": "MIT"}}],
                "properties": [{"name": "modular-001:path",
                                "value": "infra/third_party/vendor/mitlib"}],
            }],
        }
        _write(root / SBOM, json.dumps(sbom))
        _git(root, "add", "-A")
        errors, stats = analyze(root)
        if errors or stats["permissive"] != 1 or stats["unverified"] != 0:
            failures.append(f"valid tracked MIT fixture rejected: {errors} {stats}")
        sbom["components"][0]["licenses"] = [{"license": {"id": "GPL-3.0-only"}}]
        _write(root / SBOM, json.dumps(sbom))
        errors, _ = analyze(root)
        if not any("copyleft" in error for error in errors):
            failures.append("GPL license accepted")
        sbom["components"][0]["licenses"] = [{"license": {"id": "MIT"}}]
        _write(root / SBOM, json.dumps(sbom))
        _write(root / "infra/third_party/vendor/mitlib/spdx.c",
               "/* SPDX-License-Identifier: LGPL-2.1-only */\nint z;\n")
        _git(root, "add", "-A")
        errors, _ = analyze(root)
        if not any("copyleft SPDX-License-Identifier" in error for error in errors):
            failures.append("copyleft SPDX header accepted")
        (root / "infra/third_party/vendor/mitlib/spdx.c").unlink()
        _write(root / "infra/third_party/vendor/unlisted/x.c", "int y;\n")
        _git(root, "add", "-A")
        errors, _ = analyze(root)
        if not any("unregistered under infra/third_party" in error for error in errors):
            failures.append("unregistered third-party directory accepted")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    failures = self_check()
    if failures:
        for failure in failures:
            print(f"soup-license self-check: {failure}", file=sys.stderr)
        return 1
    print("soup-license self-check ok: tracked MIT passes; GPL and unregistered "
          "third-party directory reject")
    errors, stats = analyze(args.root.resolve())
    for error in errors:
        print(f"soup-license: {error}", file=sys.stderr)
    if errors:
        return 1
    print(f"soup license ok (tracked-only; MIT/permissive={stats['permissive']}, "
          f"UNVERIFIED-LICENSE={stats['unverified']}, copyleft={stats['copyleft']}; "
          "all infra/third_party tracked files registered)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
