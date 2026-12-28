#!/usr/bin/env python3
"""Verify the <32 KiB examples/minimal_sensor_node profile and host test."""
from __future__ import annotations

import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TOOLS = ROOT / "tools"
sys.path.insert(0, str(TOOLS))
sys.path.insert(0, str(TOOLS / "lib"))
import check_mutable_globals
import config_solver
import modules
import product_manifest

EXAMPLE = ROOT / "examples" / "minimal_sensor_node"
MAX_ROM = 32768
MAX_RAM = 8192
ALLOC = re.compile(r"\b(malloc|calloc|realloc|free|strdup)\s*\(")
CONDITIONAL = re.compile(r"^\s*#\s*(if|ifdef|ifndef|elif)\b")


def validate_manifest(root: Path, manifest: Path) -> list[str]:
    errors: list[str] = []
    try:
        data = product_manifest.load_product(manifest)
    except product_manifest.ProductError as error:
        return [str(error)]
    if data.get("schema_version", 1) != 2:
        errors.append(f"{manifest}: expected schema_version = 2")
    if "order" in data["selection"]:
        errors.append(f"{manifest}: hand-written order is forbidden")
    units, unit_errors = modules.load(root)
    errors.extend(unit_errors)
    index = {unit["name"]: unit for unit in units}
    selected = []
    for key in ("domains", "profiles", "components"):
        selected.extend(data["selection"].get(key, []))
    solved, solver_errors = config_solver.solve(
        selected, index, config_solver.load_allowlist(root))
    errors.extend(solver_errors)
    if not solved:
        errors.append(f"{manifest}: empty solved closure")
    for image, budget in data["budgets"].items():
        if budget["rom_bytes"] > MAX_ROM:
            errors.append(
                f"{manifest}: {image} rom_bytes {budget['rom_bytes']} exceeds "
                f"{MAX_ROM} (<32 KiB profile required)")
        if budget["ram_bytes"] > MAX_RAM:
            errors.append(
                f"{manifest}: {image} ram_bytes {budget['ram_bytes']} exceeds "
                f"{MAX_RAM}")
    return errors


def source_errors(source: Path) -> list[str]:
    errors: list[str] = []
    text = source.read_text(encoding="utf-8", errors="replace")
    for number, line in enumerate(text.splitlines(), 1):
        if ALLOC.search(line):
            errors.append(f"{source}:{number}: heap allocation is forbidden")
        if CONDITIONAL.match(line):
            errors.append(f"{source}:{number}: conditional SoC branch is forbidden")
    for kind, name, number in check_mutable_globals.mutable(text):
        errors.append(f"{source}:{number}: mutable global {name!r} ({kind})")
    return errors


def compile_run(root: Path) -> list[str]:
    cc = shutil.which("cc") or shutil.which("gcc")
    if cc is None:
        return ["no host cc/gcc available"]
    with tempfile.TemporaryDirectory(prefix="minimal-example-") as tmp:
        binary = Path(tmp) / "test_minimal_sensor"
        command = [
            cc, "-std=c11", "-Wall", "-Wextra", "-Werror",
            "-I", str(root / "examples" / "minimal_sensor_node"),
            str(root / "examples/minimal_sensor_node/app/app_core.c"),
            str(root / "examples/minimal_sensor_node/tests/test_minimal_sensor.c"),
            "-o", str(binary),
        ]
        build = subprocess.run(command, capture_output=True, text=True)
        if build.returncode != 0:
            return [f"cc failed: {build.stderr.strip()}"]
        run = subprocess.run([str(binary)], capture_output=True, text=True)
        if run.returncode != 0:
            return [f"minimal example test failed rc={run.returncode}"]
    return []


def self_check() -> list[str]:
    failures: list[str] = []
    with tempfile.TemporaryDirectory(prefix="minimal-example-self-") as tmp:
        root = Path(tmp)
        (root / "modules/nd-core").mkdir(parents=True)
        (root / "modules/nd-core/module.cmake").write_text(
            "hfp_module_unit(core.types core)\n"
            "hfp_module_source(core.types components/core/types/types.h)\n",
            encoding="utf-8")
        (root / "components/core/types").mkdir(parents=True)
        (root / "components/core/types/types.h").write_text("", encoding="utf-8")
        bad = root / "bad.toml"
        bad.write_text(
            'schema_version = 2\nname = "bad"\nversion = "0.1.0"\n'
            'line = "examples"\ntarget = "bad"\n[platform]\nsoc = "v/s"\n'
            'runtimes = ["baremetal"]\n[selection]\ndomains = []\n'
            'profiles = []\ncomponents = ["core.types"]\n'
            '[budgets.bad]\nrom_bytes = 40000\nram_bytes = 8192\n'
            'stack_bytes = 1024\nwcet_us = 1000\n', encoding="utf-8")
        errors = validate_manifest(root, bad)
        if not any("exceeds 32768" in error for error in errors):
            failures.append(f"over-32KiB manifest was accepted: {errors}")
        bad_source = root / "bad.c"
        bad_source.write_text(
            "static int leaked;\n#include <stdlib.h>\n"
            "void f(void) { void *p = malloc(4); (void)p; }\n"
            "#ifdef STM32\n#endif\n", encoding="utf-8")
        src_errors = source_errors(bad_source)
        for needle in ("mutable global", "heap allocation", "conditional SoC"):
            if not any(needle in error for error in src_errors):
                failures.append(f"bad source fixture missed {needle}: {src_errors}")
    return failures


def main() -> int:
    failures = self_check()
    if failures:
        for failure in failures:
            print(f"minimal-example self-check: {failure}", file=sys.stderr)
        return 1
    print("minimal-example self-check ok: over-32KiB, heap, mutable global and "
          "#ifdef SoC negatives rejected")
    errors = validate_manifest(ROOT, EXAMPLE / "product.toml")
    errors.extend(source_errors(EXAMPLE / "app" / "app_core.c"))
    if not (EXAMPLE / "board" / "board_pins.h").is_file():
        errors.append("examples/minimal_sensor_node/board/board_pins.h missing")
    errors.extend(compile_run(ROOT))
    for error in errors:
        print(f"minimal-example: {error}", file=sys.stderr)
    if errors:
        return 1
    print("minimal example ok: schema v2 <32 KiB (ROM 24576 / RAM 8192), "
          "host cc -std=c11 -Wall -Wextra -Werror test passed, zero heap/globals/ifdef")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
