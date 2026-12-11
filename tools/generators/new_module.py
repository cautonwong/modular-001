#!/usr/bin/env python3
"""Scaffold a module descriptor that already follows the module standard.

A module is a delivery boundary: `modules/<name>/hfp-module.yml` carries the
Zephyr-standard metadata and `module.cmake` lists its units. This generator
creates both, refuses an existing directory, and refuses a dependency that is
not an ADR-0009 allowed edge.
"""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "lib"))
import modules

ROOT = Path(__file__).resolve().parents[2]
NAME = re.compile(r"^[a-z][a-z0-9-]*$")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("name")
    parser.add_argument("--depends", action="append", default=[],
                        help="module this one depends on; repeatable")
    args = parser.parse_args()
    if not NAME.match(args.name):
        print("module name must match ^[a-z][a-z0-9-]*$")
        return 1
    if args.name not in modules.MODULES:
        print(f"{args.name} is not one of the twelve modules: "
              f"{', '.join(modules.MODULES)}")
        return 1
    for dependency in args.depends:
        if dependency not in modules.ALLOWED.get(args.name, set()):
            print(f"{args.name} -> {dependency} is not an allowed module edge")
            return 1
    directory = ROOT / "modules" / args.name
    if directory.exists():
        print(f"{directory.relative_to(ROOT)} already exists")
        return 1
    directory.mkdir(parents=True)
    lines = [f"name: {args.name}", "build:",
             f"  cmake: modules/{args.name}/module.cmake"]
    if args.depends:
        lines.append("  depends:")
        lines.extend(f"    - {dependency}" for dependency in sorted(args.depends))
    (directory / "hfp-module.yml").write_text("\n".join(lines) + "\n",
                                              encoding="utf-8")
    (directory / "module.cmake").write_text(
        f"# {args.name}: one hfp_module_unit per delivery unit.\n", encoding="utf-8")
    print(f"created modules/{args.name}/; add units, then run "
          "python3 tools/checks/check_modules.py")
    return 0


if __name__ == "__main__":
    sys.exit(main())
