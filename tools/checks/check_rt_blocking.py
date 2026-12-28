#!/usr/bin/env python3
"""Reject unregistered blocking calls in main-loop hot paths (C50/C54)."""
from __future__ import annotations

import argparse
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CHECKLIST = Path("docs/rt-blocking-checklist.md")
BLOCKING = re.compile(
    r"\b(delay_ms|delay_us|mcu_delay_us|vTaskDelay|tx_thread_sleep|k_sleep|"
    r"usleep|sleep|nd_eeprom_write|nd_mx25l3206e_write)\s*\(")
HOT_SUFFIXES = ("_step", "_poll", "_isr")
COLD = re.compile(r"(?:^|_)(init|boot|cold|poweroff)(?:_|$)", re.IGNORECASE)
COMMENTS = re.compile(r"/\*.*?\*/|//[^\n]*", re.S)
STRINGS = re.compile(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'')
SKIP_PARTS = {".git", "build", "third_party", "vendor", "__pycache__"}
# No hot-path exception is registered today. Cold/poweroff functions are
# whitelisted by name; any future exception must add a reviewed tuple here.
ALLOWLIST: set[tuple[str, str, str]] = set()


def _strip(text: str) -> str:
    text = COMMENTS.sub(lambda m: "\n" * m.group(0).count("\n"), text)
    text = STRINGS.sub(lambda m: " " * len(m.group(0)), text)
    return "\n".join("" if line.lstrip().startswith("#") else line
                     for line in text.splitlines())


def _functions(text: str):
    cleaned = _strip(text)
    pattern = re.compile(r"\b([A-Za-z_]\w*)\s*\([^;{}]*\)\s*\{")
    for match in pattern.finditer(cleaned):
        name = match.group(1)
        if name in {"if", "for", "while", "switch", "sizeof", "return"}:
            continue
        start = match.end() - 1
        depth = 0
        end = None
        for index in range(start, len(cleaned)):
            if cleaned[index] == "{":
                depth += 1
            elif cleaned[index] == "}":
                depth -= 1
                if depth == 0:
                    end = index
                    break
        if end is None:
            continue
        yield name, start + 1, cleaned[start:end]


def _is_cold(name: str) -> bool:
    if name.endswith(HOT_SUFFIXES):
        return False
    return COLD.search(name) is not None


def _in_shared(relative: str) -> bool:
    return relative.startswith(("components/core/", "domains/"))


def _in_scope(relative: str) -> bool:
    return relative.startswith(("components/", "domains/", "infra/", "targets/"))


def scan(root: Path) -> tuple[list[str], int, int]:
    errors: list[str] = []
    scanned_files = 0
    scanned_functions = 0
    for path in sorted(root.rglob("*")):
        if not path.is_file() or path.suffix not in (".c", ".h"):
            continue
        relative = path.relative_to(root).as_posix()
        if any(part in SKIP_PARTS for part in path.relative_to(root).parts):
            continue
        if not _in_scope(relative):
            continue
        shared = _in_shared(relative)
        app_core = path.name == "app_core.c"
        if not shared and not app_core and not relative.startswith(("infra/", "targets/", "components/", "domains/")):
            continue
        text = path.read_text(encoding="utf-8", errors="replace")
        original_lines = text.splitlines()
        cleaned = _strip(text)
        cleaned_lines = cleaned.splitlines()
        if len(cleaned_lines) < len(original_lines):
            cleaned_lines += [""] * (len(original_lines) - len(cleaned_lines))
        file_used = False
        for name, offset, body in _functions(text):
            hot = name.endswith(HOT_SUFFIXES) or app_core
            if not shared and not hot:
                continue
            if _is_cold(name):
                continue
            file_used = True
            scanned_functions += 1
            line_base = cleaned[:offset].count("\n")
            for match in BLOCKING.finditer(body):
                call = match.group(1)
                line = line_base + body[:match.start()].count("\n") + 1
                if (relative, name, call) in ALLOWLIST:
                    continue
                errors.append(f"{relative}:{line}: {name} calls blocking "
                              f"{call}() without cold/poweroff registration")
        if file_used:
            scanned_files += 1
    return errors, scanned_files, scanned_functions


def checklist_errors(root: Path) -> list[str]:
    path = root / CHECKLIST
    if not path.is_file():
        return [f"{CHECKLIST}: missing 24-row blocking self-check table"]
    rows = set()
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        if not line.strip().startswith("|"):
            continue
        cells = [cell.strip() for cell in line.strip().strip("|").split("|")]
        if cells and cells[0].isdigit():
            rows.add(int(cells[0]))
    missing = [number for number in range(1, 25) if number not in rows]
    if missing:
        return [f"{CHECKLIST}: checklist rows missing {missing}"]
    return []


def _checklist_text() -> str:
    lines = ["| 编号 | 卡顿点 | 典型写法 | 处理 |",
             "| ---: | --- | --- | --- |"]
    for number in range(1, 25):
        lines.append(f"| {number} | stall | call | async |")
    return "\n".join(lines) + "\n"


def self_check() -> list[str]:
    failures = []
    with tempfile.TemporaryDirectory(prefix="rt-blocking-self-") as tmp:
        root = Path(tmp)
        (root / "docs").mkdir(parents=True)
        (root / CHECKLIST).write_text(_checklist_text(), encoding="utf-8")
        (root / "components/core/demo").mkdir(parents=True)
        (root / "domains/common").mkdir(parents=True)
        clean = root / "components/core/demo/clean.c"
        clean.write_text(
            "void sensor_step(void) { work(); }\n"
            "void PowerOff_Save_data(void) { delay_ms(5); }\n"
            "void board_init(void) { delay_us(10); }\n", encoding="utf-8")
        errors, _, _ = scan(root)
        if errors or checklist_errors(root):
            failures.append(f"clean hot/cold layout rejected: {errors}")
        cases = [
            ("vTaskDelay", "void sensor_step(void) { vTaskDelay(1u); }\n"),
            ("delay_ms", "void sensor_step(void) { delay_ms(2u); }\n"),
            ("nd_eeprom_write", "void sensor_step(void) { nd_eeprom_write(0, 0, 0, 0); }\n"),
            ("usleep", "void shared_entry(void) { usleep(1u); }\n"),
        ]
        for call, text in cases:
            if call == "usleep":
                target = root / "domains/common/bad.c"
            else:
                target = clean
            target.write_text(text, encoding="utf-8")
            errors, _, _ = scan(root)
            if not any(f"calls blocking {call}()" in error for error in errors):
                failures.append(f"blocking {call} in hot/shared path was accepted")
            if call == "usleep":
                target.unlink()
        clean.write_text("void sensor_step(void) { work(); }\n", encoding="utf-8")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    failures = self_check()
    if failures:
        for failure in failures:
            print(f"rt-blocking self-check: {failure}", file=sys.stderr)
        return 1
    print("rt-blocking self-check ok: clean hot path passes; vTaskDelay, "
          "delay_ms, nd_eeprom_write and shared usleep reject; cold "
          "PowerOff_Save_data/init pass")
    root = args.root.resolve()
    errors = checklist_errors(root)
    scan_errors, files, functions = scan(root)
    errors.extend(scan_errors)
    for error in errors:
        print(f"rt-blocking: {error}", file=sys.stderr)
    if errors:
        return 1
    print(f"rt blocking ok (24-row checklist; scanned {files} hot files, "
          f"{functions} functions; 0 unregistered blocking calls)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
