#!/usr/bin/env python3
"""Enforce the safety boundary between Core1/power control and the AI stack.

Every target Core1 tree (targets/*/*/core1 or targets/*/core1) and every
domain power-control source must carry zero AI dependency: no include of
components/ai/, no AI path reference, and no nd_ai_/nd_model_/nd_npu_ symbol
or ND_AI_/ND_MODEL_/ND_NPU_ macro. The self-check proves a clean tree passes
and that an AI include or symbol in either guarded tree is rejected.
"""
from __future__ import annotations

import argparse
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
AI_INCLUDE = re.compile(r'^\s*#\s*include\s*[<"][^>"]*components/ai/', re.M)
AI_SYMBOL = re.compile(
    r"\b(?:nd_ai|nd_model|nd_npu)_[A-Za-z0-9_]+"
    r"|\b(?:ND_AI|ND_MODEL|ND_NPU)_[A-Za-z0-9_]+")
AI_PATH = re.compile(r"components/ai/")
SOURCE_SUFFIXES = (".c", ".h", ".inc", ".S", ".s")


def guarded_files(root: Path) -> list[Path]:
    files: list[Path] = []
    targets = root / "targets"
    if targets.is_dir():
        for path in sorted(targets.rglob("*")):
            if not path.is_file() or path.suffix not in SOURCE_SUFFIXES:
                continue
            relative = path.relative_to(root)
            if any(part == "core1" for part in relative.parts):
                files.append(path)
    power = root / "domains" / "power_control"
    if power.is_dir():
        for path in sorted(power.rglob("*")):
            if path.is_file() and path.suffix in SOURCE_SUFFIXES:
                files.append(path)
    return files


def scan(root: Path) -> list[str]:
    failures: list[str] = []
    for path in guarded_files(root):
        text = path.read_text(encoding="utf-8", errors="replace")
        relative = path.relative_to(root)
        for match in AI_INCLUDE.finditer(text):
            line = text.count("\n", 0, match.start()) + 1
            failures.append(f"{relative}:{line}: forbidden AI include")
        if AI_PATH.search(text) and not AI_INCLUDE.search(text):
            failures.append(f"{relative}: references components/ai/")
        seen = set()
        for match in AI_SYMBOL.finditer(text):
            token = match.group(0)
            if token in seen:
                continue
            seen.add(token)
            line = text.count("\n", 0, match.start()) + 1
            failures.append(f"{relative}:{line}: forbidden AI symbol {token}")
    return failures


def self_check() -> list[str]:
    failures: list[str] = []
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        target_core1 = root / "targets" / "demo" / "core1"
        power = root / "domains" / "power_control"
        target_core1.mkdir(parents=True)
        power.mkdir(parents=True)
        clean_target = target_core1 / "gate.c"
        clean_power = power / "gate.c"
        clean_text = (
            '#include "targets/demo/board.h"\n'
            "int protection_step(void) { return 0; }\n")
        clean_target.write_text(clean_text, encoding="utf-8")
        clean_power.write_text(clean_text, encoding="utf-8")
        if scan(root):
            failures.append("self-check: clean guarded tree reported AI hits")

        clean_target.write_text(
            '#include "components/ai/runner/ai.h"\n', encoding="utf-8")
        if not any("forbidden AI include" in item for item in scan(root)):
            failures.append("self-check: AI include not detected")
        clean_target.write_text(clean_text, encoding="utf-8")

        clean_power.write_text(
            "int f(void) { return nd_ai_step(0, 0); }\n", encoding="utf-8")
        if not any("forbidden AI symbol nd_ai_step" in item for item in scan(root)):
            failures.append("self-check: AI symbol not detected")
        clean_power.write_text(
            "#define X ND_AI_RUNNER_STORAGE_BYTES\n", encoding="utf-8")
        if not any("ND_AI_RUNNER_STORAGE_BYTES" in item for item in scan(root)):
            failures.append("self-check: AI macro not detected")
        clean_power.write_text(clean_text, encoding="utf-8")
        if scan(root):
            failures.append("self-check: clean tree still fails after reset")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-check", action="store_true",
                        help="run only the positive/negative fixtures")
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    root = args.root.resolve()
    failures = self_check()
    if not args.self_check:
        failures.extend(scan(root))
    for failure in failures:
        print(f"FAIL {failure}")
    if failures:
        return 1
    if args.self_check:
        print("safety-ai boundary self-check ok")
    else:
        print(f"safety-ai boundary ok ({len(guarded_files(root))} guarded files, "
              "zero AI dependency)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
