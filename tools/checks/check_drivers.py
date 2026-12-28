#!/usr/bin/env python3
"""Enforce the device-driver boundary under infra/drivers.

Drivers talk to a bus injected by the board. They must not reach into the
legacy kernel, the target tree or a SoC header, and every driver directory is a
declared platform-layer unit in a module descriptor. See
docs/guides/device-driver.md.
"""
from __future__ import annotations

import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "lib"))
sys.path.insert(0, str(Path(__file__).resolve().parent))
import c_loop_guard
import modules

ROOT = Path(__file__).resolve().parents[2]
DRIVERS = ROOT / "infra" / "drivers"

INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]')
BANNED_INCLUDES = (
    "type_def.h",
    "target.h",
    "cpu_surport.h",
    "FreeRTOS.h",
    "zephyr.h",
    "cmsis_os2.h",
    "lib_uart.h",
    "lib_gpio.h",
)
BANNED_PREFIXES = (
    "kernel/",
    "targets/",
    "domains/",
    "components/",
)
BANNED_TOKENS = (
    "struct dev_info_t",
    "struct bus_ops_t",
    "driver_ops_t",
    "dev_driver_ops",
    "dev_bus_ops",
)


DELAY_CALL = re.compile(r"\b\w*delay\w*\s*\(")


def rule_errors(rel: str, text: str) -> list[str]:
    """Reject start/step delay calls and unbounded loops in driver sources."""
    errors: list[str] = []
    for name, body, _line in c_loop_guard.functions(text):
        if not (name.endswith("_start") or name.endswith("_step")):
            continue
        for match in DELAY_CALL.finditer(body):
            errors.append(
                f"{rel}: {name} calls delay helper {match.group(0).strip()}")
    for loop in c_loop_guard.find_loops(text):
        if not c_loop_guard.loop_is_bounded(loop):
            errors.append(
                f"{rel}:{loop.line}: unbounded {loop.kind} loop in "
                f"{loop.function or '<file scope>'}")
    return errors


def self_check() -> list[str]:
    failures: list[str] = []
    clean = (
        "static int fake_step(void *ctx, uint32_t now)\n"
        "{\n"
        "    for (uint32_t i = 0u; i < 4u; i++) { (void)now; }\n"
        "    return 0;\n"
        "}\n"
    )
    if rule_errors("clean.c", clean):
        failures.append("self-check rejected a bounded step function")
    delayed = (
        "static int fake_step(void *ctx, uint32_t now)\n"
        "{\n"
        "    bus_delay_us(10);\n"
        "    return 0;\n"
        "}\n"
    )
    if not any("delay helper" in error
               for error in rule_errors("delay.c", delayed)):
        failures.append("self-check accepted a delay call in *_step")
    unbounded = (
        "static int fake_start(void *ctx)\n"
        "{\n"
        "    while ((*reg & 1u) != 0u) { }\n"
        "    return 0;\n"
        "}\n"
    )
    if not any("unbounded while loop" in error
               for error in rule_errors("loop.c", unbounded)):
        failures.append("self-check accepted an unbounded driver loop")
    guarded = (
        "static int fake_run(void *ctx)\n"
        "{\n"
        "    for (;;) {\n"
        "        if (++guard > 1000u) { return -1; }\n"
        "    }\n"
        "}\n"
    )
    if rule_errors("guarded.c", guarded):
        failures.append("self-check rejected a guard-bounded driver loop")
    return failures


def driver_dirs(root: Path = ROOT) -> list[Path]:
    base = Path(root) / "infra" / "drivers"
    if not base.is_dir():
        return []
    return sorted(path for path in base.glob("*/*") if path.is_dir())


def main() -> int:
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    root = args.root.resolve()
    errors = self_check()
    if errors:
        for error in errors:
            print(f"driver rule self-check: {error}", file=sys.stderr)
        return 1
    files = 0
    units = modules.index(root).values()
    owner = {source: unit for unit in units for source in unit["paths"]}
    for directory in driver_dirs(root):
        sources = sorted(directory.glob("*.[ch]"))
        if not sources:
            continue
        rel = directory.relative_to(root).as_posix()
        declared = {owner[f"{rel}/{path.name}"]["name"]
                    for path in sources if f"{rel}/{path.name}" in owner}
        if not declared:
            errors.append(f"{rel}: no module unit declares this driver")
        elif len(declared) > 1:
            errors.append(f"{rel}: split across units {sorted(declared)}")
        else:
            name = declared.pop()
            unit = next(entry for entry in units if entry["name"] == name)
            if unit["layer"] != "platform":
                errors.append(f"{rel}: {name} layer must be platform")
        for path in sources:
            files += 1
            rel = path.relative_to(root)
            for number, line in enumerate(
                    path.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
                match = INCLUDE.match(line)
                if match:
                    target = match.group(1)
                    if target in BANNED_INCLUDES or target.startswith(BANNED_PREFIXES):
                        errors.append(f"{rel}:{number}: driver may not include {target}")
                for token in BANNED_TOKENS:
                    if token in line:
                        errors.append(f"{rel}:{number}: legacy token {token!r}")
            errors.extend(rule_errors(rel.as_posix(),
                                      path.read_text(encoding="utf-8",
                                                     errors="replace")))
    for error in errors:
        print(error)
    if errors:
        return 1
    print(f"driver boundary ok ({files} files in {len(driver_dirs(root))} drivers; "
          "start/step delay and unbounded-loop rules ok)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
