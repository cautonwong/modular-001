#!/usr/bin/env python3
"""Check the stategrid metadata budget counts against the compile-time layout.

ram_budget.h records the compile-time device and block counts for the unified
State Grid storage/arena layout (retired resource_tool.c -> sg_param_store.c):

  STG_RAM_METADATA_DEVICES  RES_DEV_* devices handled by get_device_used()
  STG_RAM_METADATA_BLOCKS   compile-time RAM/EEPROM/Flash blocks across
                            ram_budget.h (STG_RAM_OFF_*),
                            sg_param_store.h (SG_EE_OFF_*), and
                            sg_param_store.c (SG_FL_SEC_*, excluding END)

The scan also checks targets/metering/stategrid_single/app/*.c so legacy
dynamic registration calls stay gone.
"""
from __future__ import annotations

import argparse
import re
import shutil
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
BUDGET = Path("targets/metering/stategrid_single/app/ram_budget.h")
APP = Path("targets/metering/stategrid_single/app")
PARAM_STORE_H = Path("targets/metering/stategrid_single/app/sg_param_store.h")
PARAM_STORE_C = Path("targets/metering/stategrid_single/app/sg_param_store.c")

COMMENT = re.compile(r"/\*.*?\*/|//[^\n]*", re.S)
STRING = re.compile(r'"(?:\\.|[^"\\])*"')
DEFINE = re.compile(r"#\s*define\s+(STG_RAM_METADATA_(?:BLOCKS|DEVICES))\s+(\d+)[uU]?\b")
LEGACY = re.compile(r"\b(add_device|register_map|add_block|add_inside_block|register_parameter|register_log)\s*\(")

RAM_BLOCK = re.compile(r"^\s*#\s*define\s+(STG_RAM_OFF_[A-Z0-9_]+)\b", re.M)
EE_BLOCK = re.compile(r"^\s*#\s*define\s+(SG_EE_OFF_[A-Z0-9_]+)\b", re.M)
FL_BLOCK = re.compile(r"^\s*#\s*define\s+(SG_FL_SEC_[A-Z0-9_]+)\b", re.M)
DEV_CHECK = re.compile(r"\bdevice_name\s*==\s*(RES_DEV_[A-Z0-9_]+)\b")


def strip(text: str) -> str:
    return STRING.sub('""', COMMENT.sub(" ", text))


def collect(root: Path) -> tuple[dict[str, int], int, int, int]:
    budget: dict[str, int] = {}
    budget_src = strip((root / BUDGET).read_text(encoding="utf-8", errors="replace"))
    for name, value in DEFINE.findall(budget_src):
        budget[name] = int(value)
    for name in ("STG_RAM_METADATA_BLOCKS", "STG_RAM_METADATA_DEVICES"):
        if name not in budget:
            raise SystemExit(f"{root / BUDGET}: missing {name}")

    store_h = strip((root / PARAM_STORE_H).read_text(encoding="utf-8", errors="replace"))
    store_c = strip((root / PARAM_STORE_C).read_text(encoding="utf-8", errors="replace"))

    ram_blocks = set(RAM_BLOCK.findall(budget_src))
    ee_blocks = set(EE_BLOCK.findall(store_h))
    fl_blocks = {name for name in FL_BLOCK.findall(store_c) if name != "SG_FL_SEC_END"}
    devices = set(DEV_CHECK.findall(store_c))
    blocks = len(ram_blocks) + len(ee_blocks) + len(fl_blocks)

    legacy = 0
    for path in sorted((root / APP).rglob("*.c")):
        legacy += len(LEGACY.findall(strip(path.read_text(encoding="utf-8", errors="replace"))))
    return budget, blocks, len(devices), legacy


def run(root: Path, quiet: bool = False) -> int:
    budget, blocks, devices, legacy = collect(root)
    failures = []
    if blocks != budget["STG_RAM_METADATA_BLOCKS"]:
        failures.append(f"STG_RAM_METADATA_BLOCKS is {budget['STG_RAM_METADATA_BLOCKS']}"
                        f" but the storage layout has {blocks} blocks")
    if devices != budget["STG_RAM_METADATA_DEVICES"]:
        failures.append(f"STG_RAM_METADATA_DEVICES is {budget['STG_RAM_METADATA_DEVICES']}"
                        f" but get_device_used handles {devices} devices")
    if legacy:
        failures.append(f"legacy registration calls remain in app sources: {legacy}")
    if not quiet:
        print(f"ram_budget.h: STG_RAM_METADATA_BLOCKS={budget['STG_RAM_METADATA_BLOCKS']}"
              f" STG_RAM_METADATA_DEVICES={budget['STG_RAM_METADATA_DEVICES']}")
        print(f"storage layout: devices={devices} blocks={blocks} legacy_calls={legacy}")
        for failure in failures:
            print(failure, file=sys.stderr)
    return 1 if failures else 0


def self_check(root: Path) -> int:
    if run(root, quiet=True) != 0:
        print("self-check: the current tree does not pass", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory() as tmp:
        tmp_root = Path(tmp)
        store_c = (root / PARAM_STORE_C).read_text(encoding="utf-8")

        extra = tmp_root / "extra"
        shutil.copytree(root / BUDGET.parent, extra / BUDGET.parent, dirs_exist_ok=True)
        marker = "#define SG_FL_SEC_PUBLIC"
        if marker not in store_c:
            print("self-check: missing SG_FL_SEC_PUBLIC marker", file=sys.stderr)
            return 1
        (extra / PARAM_STORE_C).write_text(
            store_c.replace(marker, "#define SG_FL_SEC_EXTRA 0u\n" + marker, 1),
            encoding="utf-8")
        if run(extra, quiet=True) == 0:
            print("self-check: one extra block was accepted", file=sys.stderr)
            return 1

        missing = tmp_root / "missing"
        shutil.copytree(root / BUDGET.parent, missing / BUDGET.parent, dirs_exist_ok=True)
        lines = store_c.splitlines(keepends=True)
        for index, line in enumerate(lines):
            if line.lstrip().startswith("#define SG_FL_SEC_PUBLIC"):
                del lines[index]
                break
        else:
            print("self-check: no SG_FL_SEC_PUBLIC line to drop", file=sys.stderr)
            return 1
        (missing / PARAM_STORE_C).write_text("".join(lines), encoding="utf-8")
        if run(missing, quiet=True) == 0:
            print("self-check: one missing block was accepted", file=sys.stderr)
            return 1

    print("self-check ok")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path,
                        help="repository root; defaults to this script's parent's parent")
    parser.add_argument("--self-check", action="store_true")
    args = parser.parse_args()
    root = args.root or ROOT
    return self_check(root) if args.self_check else run(root)


if __name__ == "__main__":
    raise SystemExit(main())
