#!/usr/bin/env python3
"""Require deterministic bounds on every hand-written SoC wait loop.

Every `for`/`while` loop under infra/soc (excluding the imported vendor SDK
tree) must either carry an explicit counter bound or match one of three narrow
whitelists:

- startup `.data`/`.bss` copy loops;
- length-decrement copy loops;
- explicit fault halts (`wfi` or an empty infinite loop in a fault/reset
  handler).

The self-check fixtures run on every invocation; `--self-check` exits after
running them. See docs/guides/device-driver.md for the driver-side rules.
"""
from __future__ import annotations

import argparse
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import c_loop_guard

ROOT = Path(__file__).resolve().parents[2]


def scan_text(root: Path) -> tuple[list[str], int, int]:
    errors: list[str] = []
    loops = 0
    files = 0
    soc = root / "infra" / "soc"
    if not soc.is_dir():
        return [f"{soc}: missing infra/soc tree"], 0, 0
    for path in sorted(soc.rglob("*.c")):
        if "vendor" in path.relative_to(soc).parts:
            continue
        files += 1
        rel = path.relative_to(root).as_posix()
        text = path.read_text(encoding="utf-8", errors="replace")
        for loop in c_loop_guard.find_loops(text):
            loops += 1
            if c_loop_guard.loop_is_bounded(loop):
                continue
            errors.append(
                f"{rel}:{loop.line}: unbounded {loop.kind} loop in "
                f"{loop.function or '<file scope>'} (condition: "
                f"{' '.join(loop.condition.split())[:80]})")
    return errors, files, loops


def self_check() -> list[str]:
    failures: list[str] = []
    clean = (
        "static void copy_data(unsigned *dst)\n"
        "{\n"
        "    while (dst < &_edata) { *dst++ = *src++; }\n"
        "}\n"
        "static int count_down(unsigned length)\n"
        "{\n"
        "    while (length > 0u) { length--; }\n"
        "    return 0;\n"
        "}\n"
        "void Default_Handler(void) { for (;;) { } }\n"
        "static void fault(void) { for (;;) { __asm volatile(\"wfi\"); } }\n"
        "static int bounded(unsigned count)\n"
        "{\n"
        "    for (unsigned i = 0u; i < count; i++) { }\n"
        "    return 0;\n"
        "}\n"
        "static int wait_ready(void)\n"
        "{\n"
        "    for (unsigned spins = 0u; spins < 1000u; spins++) {\n"
        "        if (ready()) { return 1; }\n"
        "    }\n"
        "    return 0;\n"
        "}\n"
    )
    reject = {
        "register while": (
            "static int wait_reg(void)\n"
            "{\n"
            "    while ((*reg & 1u) != 0u) { }\n"
            "    return 0;\n"
            "}\n"
        ),
        "normal function infinite for": (
            "static int spin(void)\n"
            "{\n"
            "    for (;;) { }\n"
            "    return 0;\n"
            "}\n"
        ),
        "normal function while one": (
            "static int spin(void)\n"
            "{\n"
            "    while (1) { }\n"
            "    return 0;\n"
            "}\n"
        ),
        "unbounded do-while": (
            "static int spin(int flag)\n"
            "{\n"
            "    do { } while (flag);\n"
            "    return 0;\n"
            "}\n"
        ),
    }
    with tempfile.TemporaryDirectory(prefix="soc-bounded-waits-") as temporary:
        root = Path(temporary)
        soc = root / "infra" / "soc" / "fixture"
        soc.mkdir(parents=True)
        (soc / "clean.c").write_text(clean, encoding="utf-8")
        errors, _, _ = scan_text(root)
        if errors:
            failures.append(f"clean fixture rejected: {errors}")
        (soc / "clean.c").unlink()
        for name, text in reject.items():
            (soc / "bad.c").write_text(text, encoding="utf-8")
            errors, _, _ = scan_text(root)
            if not errors:
                failures.append(f"{name} was not rejected")
            (soc / "bad.c").unlink()
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--self-check", action="store_true")
    args = parser.parse_args()
    failures = self_check()
    if failures:
        for failure in failures:
            print(f"check_soc_bounded_waits self-check: {failure}",
                  file=sys.stderr)
        return 1
    if args.self_check:
        print("check_soc_bounded_waits self-check ok")
        return 0
    root = args.root.resolve()
    errors, files, loops = scan_text(root)
    for error in errors:
        print(f"error: {error}")
    if errors:
        print("soc bounded waits: FAILED")
        return 1
    print(f"soc bounded waits ok ({files} files, {loops} loops bounded)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
