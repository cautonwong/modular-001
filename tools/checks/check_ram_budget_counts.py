#!/usr/bin/env python3
"""Check the stategrid metadata budget counts against the compile-time table.

ram_budget.h sizes the stategrid_meter metadata arena from the number of
resource_device_desc_t and resource_block_desc_t entries the boot code
installs. Those entries are the static tables in
targets/metering/stategrid_single/tools/app_resource_tool/resource_tool.c:

  k_devices  one RES_DEV_RAM/EEPROM/FLASH entry per device
  k_blocks   one entry per resource block placed by the table

The scan reads the product sources under targets/metering/stategrid_single/app
and the resource table, so a table entry added without bumping ram_budget.h
fails here instead of at boot time. Legacy registration calls must stay gone.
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
TABLE = Path("targets/metering/stategrid_single/tools/app_resource_tool/resource_tool.c")

COMMENT = re.compile(r"/\*.*?\*/|//[^\n]*", re.S)
STRING = re.compile(r'"(?:\\.|[^"\\])*"')
DEFINE = re.compile(r"#\s*define\s+(STG_RAM_METADATA_(?:BLOCKS|DEVICES))\s+(\d+)[uU]?\b")
LEGACY = re.compile(r"\b(add_device|register_map|add_block|add_inside_block|register_parameter|register_log)\s*\(")

TABLE_START = re.compile(
    r"static\s+const\s+resource_(device|block)_desc_t\s+k_(devices|blocks)\[\]\s*=\s*\{"
)
ENTRY = re.compile(r"^\s*\{\s*RES_DEV_", re.M)


def strip(text: str) -> str:
    return STRING.sub('""', COMMENT.sub(" ", text))


def collect(root: Path) -> tuple[dict[str, int], int, int, int]:
    budget: dict[str, int] = {}
    text = strip((root / BUDGET).read_text(encoding="utf-8", errors="replace"))
    for name, value in DEFINE.findall(text):
        budget[name] = int(value)
    for name in ("STG_RAM_METADATA_BLOCKS", "STG_RAM_METADATA_DEVICES"):
        if name not in budget:
            raise SystemExit(f"{root / BUDGET}: missing {name}")

    table_src = strip((root / TABLE).read_text(encoding="utf-8", errors="replace"))
    counts = {"devices": 0, "blocks": 0}
    for match in TABLE_START.finditer(table_src):
        kind = match.group(1)
        end = table_src.find("};", match.end())
        if end < 0:
            raise SystemExit(f"{root / TABLE}: unterminated k_{match.group(2)}")
        body = table_src[match.end():end]
        counts[kind + "s"] = len(ENTRY.findall(body))

    legacy = 0
    for path in sorted((root / APP).rglob("*.c")):
        legacy += len(LEGACY.findall(strip(path.read_text(encoding="utf-8", errors="replace"))))
    return budget, counts["blocks"], counts["devices"], legacy


def run(root: Path, quiet: bool = False) -> int:
    budget, blocks, devices, legacy = collect(root)
    failures = []
    if blocks != budget["STG_RAM_METADATA_BLOCKS"]:
        failures.append(f"STG_RAM_METADATA_BLOCKS is {budget['STG_RAM_METADATA_BLOCKS']}"
                        f" but the resource table has {blocks} blocks")
    if devices != budget["STG_RAM_METADATA_DEVICES"]:
        failures.append(f"STG_RAM_METADATA_DEVICES is {budget['STG_RAM_METADATA_DEVICES']}"
                        f" but the resource table has {devices} devices")
    if legacy:
        failures.append(f"legacy registration calls remain in app sources: {legacy}")
    if not quiet:
        print(f"ram_budget.h: STG_RAM_METADATA_BLOCKS={budget['STG_RAM_METADATA_BLOCKS']}"
              f" STG_RAM_METADATA_DEVICES={budget['STG_RAM_METADATA_DEVICES']}")
        print(f"resource table: devices={devices} blocks={blocks} legacy_calls={legacy}")
        for failure in failures:
            print(failure, file=sys.stderr)
    return 1 if failures else 0


def self_check(root: Path) -> int:
    if run(root, quiet=True) != 0:
        print("self-check: the current tree does not pass", file=sys.stderr)
        return 1

    with tempfile.TemporaryDirectory() as tmp:
        tmp_root = Path(tmp)
        table = (root / TABLE).read_text(encoding="utf-8")

        extra = tmp_root / "extra"
        (extra / TABLE).parent.mkdir(parents=True, exist_ok=True)
        shutil.copytree(root / BUDGET.parent, extra / BUDGET.parent, dirs_exist_ok=True)
        marker = "};\n\nstatic const resource_table_t k_resource_table"
        replacement = ("    { RES_DEV_RAM, 1, 1, 0, 0, 0, NULL },\n"
                       "};\n\nstatic const resource_table_t k_resource_table")
        if marker not in table:
            print("self-check: no block table close to extend", file=sys.stderr)
            return 1
        (extra / TABLE).write_text(table.replace(marker, replacement, 1), encoding="utf-8")
        if run(extra, quiet=True) == 0:
            print("self-check: one extra block was accepted", file=sys.stderr)
            return 1

        missing = tmp_root / "missing"
        (missing / TABLE).parent.mkdir(parents=True, exist_ok=True)
        shutil.copytree(root / BUDGET.parent, missing / BUDGET.parent, dirs_exist_ok=True)
        lines = table.splitlines(keepends=True)
        for index, line in enumerate(lines):
            if line.lstrip().startswith("{ RES_DEV_FLASH, public_block_flash"):
                del lines[index]
                break
        else:
            print("self-check: no block entry to drop", file=sys.stderr)
            return 1
        (missing / TABLE).write_text("".join(lines), encoding="utf-8")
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
