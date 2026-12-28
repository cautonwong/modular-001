#!/usr/bin/env python3
"""Scaffold a module descriptor that already follows the module standard.

A module is a delivery boundary: `modules/<name>/hfp-module.yml` carries the
Zephyr-standard metadata and `module.cmake` lists its units. New industry
modules are discovered from disk (`nd-<category>-<name>`); there is no fixed
module whitelist to edit.
"""
from __future__ import annotations

import argparse
import re
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "lib"))
import modules

ROOT = Path(__file__).resolve().parents[2]
NAME = re.compile(r"^nd-[a-z0-9-]+$")


def generate(root: Path, name: str, depends: list[str] | None = None) -> tuple[int, str]:
    depends = sorted(set(depends or []))
    if not NAME.match(name):
        return 1, "module name must match ^nd-[a-z0-9-]+$"
    directory = root / "modules" / name
    if directory.exists():
        return 1, f"modules/{name} already exists"
    discovered = set(modules.discover_modules(root))
    for dependency in depends:
        if dependency == name:
            return 1, f"{name} may not depend on itself"
        if dependency not in discovered:
            return 1, f"{name} -> {dependency}: unknown dependency"
    directory.mkdir(parents=True)
    lines = [f"name: {name}", "build:",
             f"  cmake: modules/{name}/module.cmake"]
    if depends:
        lines.append("  depends:")
        lines.extend(f"    - {dependency}" for dependency in depends)
    (directory / "hfp-module.yml").write_text("\n".join(lines) + "\n",
                                              encoding="utf-8")
    (directory / "module.cmake").write_text(
        f"# {name}: one hfp_module_unit per delivery unit.\n", encoding="utf-8")
    return 0, (f"created modules/{name}/; add units, then run "
               "python3 tools/checks/check_modules.py")


def _write(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def self_check() -> bool:
    with tempfile.TemporaryDirectory(prefix="new-module-self-") as tmp:
        root = Path(tmp)
        for core in modules.CORE_MODULES:
            _write(root / "modules" / core / "hfp-module.yml",
                   f"name: {core}\nbuild:\n  cmake: modules/{core}/module.cmake\n")
            _write(root / "modules" / core / "module.cmake", "")
        code, message = generate(root, "nd-domain-drive", ["nd-core"])
        if code != 0:
            print(f"new_module self-check failed: valid module rejected: {message}")
            return False
        manifest = root / "modules/nd-domain-drive/hfp-module.yml"
        descriptor = root / "modules/nd-domain-drive/module.cmake"
        if not manifest.is_file() or not descriptor.is_file():
            print("new_module self-check failed: generated files missing")
            return False
        errors = modules.module_errors(root)
        if errors:
            print("new_module self-check failed: generated module did not "
                  f"pass module_errors: {errors}")
            return False
        for bad_name in ("drive-module", "nd-", "nd-Domain"):
            code, _ = generate(root, bad_name)
            if code == 0:
                print(f"new_module self-check failed: bad name accepted: {bad_name}")
                return False
        code, _ = generate(root, "nd-domain-drive")
        if code == 0 or "already exists" not in _:
            print("new_module self-check failed: duplicate module accepted")
            return False
        code, message = generate(root, "nd-domain-extra", ["nd-missing"])
        if code == 0 or "unknown dependency" not in message:
            print("new_module self-check failed: unknown dependency accepted")
            return False
    print("new_module self-check ok: nd-domain-drive generated and accepted by "
          "module_errors; bad name, duplicate and unknown dependency rejected")
    return True


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("name", nargs="?")
    parser.add_argument("--depends", action="append", default=[],
                        help="module this one depends on; repeatable")
    parser.add_argument("--self-check", action="store_true")
    args = parser.parse_args()
    if args.self_check:
        return 0 if self_check() else 1
    if not args.name:
        parser.error("name is required unless --self-check is used")
    code, message = generate(ROOT, args.name, args.depends)
    print(message, file=sys.stdout if code == 0 else sys.stderr)
    return code


if __name__ == "__main__":
    sys.exit(main())
