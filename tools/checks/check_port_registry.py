#!/usr/bin/env python3
"""Verify every shared-layer consumer port is registered in docs/port-registry.md."""
from __future__ import annotations

import argparse
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HEADER = ["端口类型", "定义头文件", "消费者", "函数指针数",
          "形态(1静态/>=2表/POD)", "时限约束"]
STRUCT = re.compile(
    r"typedef\s+struct\s*(?:\w+)?\s*\{([^{}]*)\}\s*(\w+)\s*;", re.S)
ALIAS = re.compile(
    r"typedef\s+[A-Za-z_][A-Za-z0-9_\s\*]*\(\s*\*\s*(\w+)\s*\)\s*\([^;]*\)\s*;",
    re.S)
INLINE_FN = re.compile(r"\(\s*\*\s*\w+\s*\)\s*\(")


def _clean(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def discover_ports(root: Path) -> dict[str, dict]:
    root = Path(root).resolve()
    headers: dict[Path, str] = {}
    for base in ("domains", "components"):
        directory = root / base
        if directory.is_dir():
            for path in sorted(directory.rglob("*.h")):
                headers[path] = _clean(
                    path.read_text(encoding="utf-8", errors="replace"))
    aliases: set[str] = set()
    for text in headers.values():
        aliases.update(ALIAS.findall(text))
    ports: dict[str, dict] = {}
    for path, text in headers.items():
        relative = path.relative_to(root).as_posix()
        for match in STRUCT.finditer(text):
            body, name = match.group(1), match.group(2)
            if not name.endswith(("_port_t", "_ops_t")):
                continue
            count = len(INLINE_FN.findall(body))
            for segment in body.split(";"):
                segment = segment.strip()
                if not segment:
                    continue
                first = re.match(r"^(?:const\s+)?([A-Za-z_]\w*)", segment)
                if first and first.group(1) in aliases:
                    count += 1
            if count <= 0:
                continue
            if name in ports:
                ports[name]["duplicate_header"] = relative
                continue
            ports[name] = {"header": relative, "fps": count}
    return ports


def parse_registry(path: Path) -> tuple[list[dict], list[str]]:
    errors: list[str] = []
    if not path.is_file():
        return [], [f"{path}: missing port registry"]
    lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
    header_at = None
    for index, line in enumerate(lines):
        if not line.strip().startswith("|"):
            continue
        cells = [cell.strip() for cell in line.strip().strip("|").split("|")]
        if cells == HEADER:
            header_at = index
            break
    if header_at is None:
        return [], [f"{path}: missing port registry table header"]
    rows = []
    for number, line in enumerate(lines[header_at + 1:], header_at + 2):
        if not line.strip().startswith("|"):
            break
        cells = [cell.strip() for cell in line.strip().strip("|").split("|")]
        if all(re.fullmatch(r":?-{2,}:?", cell) for cell in cells if cell):
            continue
        if len(cells) != len(HEADER):
            errors.append(f"{path}:{number}: expected {len(HEADER)} cells")
            continue
        rows.append({
            "type": cells[0].strip("`"),
            "header": cells[1].strip("`"),
            "consumer": cells[2],
            "fps": cells[3],
            "form": cells[4],
            "deadline": cells[5],
            "line": number,
        })
    return rows, errors


def validate(actual: dict[str, dict], rows: list[dict]) -> list[str]:
    errors: list[str] = []
    seen: set[str] = set()
    by_type = {}
    for row in rows:
        name = row["type"]
        if not name:
            errors.append(f"line {row['line']}: empty port type")
            continue
        if name in seen:
            errors.append(f"{name}: duplicate registry entry")
            continue
        seen.add(name)
        by_type[name] = row
        for field in ("header", "consumer", "fps", "form", "deadline"):
            if not row[field]:
                errors.append(f"{name}: empty {field}")
        try:
            fps = int(row["fps"])
        except ValueError:
            errors.append(f"{name}: function pointer count is not an integer")
            continue
        if name not in actual:
            errors.append(f"{name}: phantom registry entry (no shared port found)")
            continue
        if fps != actual[name]["fps"]:
            errors.append(
                f"{name}: function pointer count drift (registry {fps}, "
                f"header {actual[name]['fps']})")
        if row["header"] != actual[name]["header"]:
            errors.append(
                f"{name}: header drift (registry {row['header']}, "
                f"actual {actual[name]['header']})")
        if fps > 4 and "历史" not in row["form"]:
            errors.append(
                f"{name}: new port has {fps} function pointers (> 4) without "
                "historical annotation")
    for name in sorted(set(actual) - set(by_type)):
        errors.append(f"{name}: unregistered shared port "
                      f"({actual[name]['header']})")
    return errors


def self_check() -> list[str]:
    failures = []
    actual = {"nd_demo_port_t": {"header": "components/demo/demo.h", "fps": 2}}
    header = "| " + " | ".join(HEADER) + " |\n| --- | --- | --- | --- | --- | --- |\n"
    good_row = ("| `nd_demo_port_t` | `components/demo/demo.h` | `components/demo` | "
                "2 | >=2表 | <= 2 ms |\n")
    with tempfile.TemporaryDirectory(prefix="port-registry-self-") as tmp:
        path = Path(tmp) / "port-registry.md"
        path.write_text(header + good_row, encoding="utf-8")
        rows, errors = parse_registry(path)
        if errors or validate(actual, rows):
            failures.append(f"valid registry rejected: {errors} {validate(actual, rows)}")
        path.write_text(header + good_row.replace(
            "| `nd_demo_port_t` | `components/demo/demo.h` | `components/demo` | 2",
            "| `nd_demo_port_t` | `components/demo/demo.h` | `components/demo` | 3"),
            encoding="utf-8")
        rows, _ = parse_registry(path)
        if not any("function pointer count drift" in error
                   for error in validate(actual, rows)):
            failures.append("function pointer count drift was accepted")
        path.write_text(header, encoding="utf-8")
        rows, _ = parse_registry(path)
        if not any("unregistered shared port" in error
                   for error in validate(actual, rows)):
            failures.append("missing port was accepted")
        phantom = actual.copy()
        phantom["nd_ghost_port_t"] = {"header": "components/ghost.h", "fps": 1}
        path.write_text(
            header + good_row
            + "| `nd_ghost_port_t` | `components/ghost.h` | `components/ghost` | "
              "1 | 1静态 | <= 2 ms |\n", encoding="utf-8")
        rows, _ = parse_registry(path)
        # actual lacks nd_ghost_port_t -> phantom must be rejected
        if not any("phantom registry entry" in error
                   for error in validate(actual, rows)):
            failures.append("phantom port entry was accepted")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    failures = self_check()
    if failures:
        for failure in failures:
            print(f"port-registry self-check: {failure}", file=sys.stderr)
        return 1
    print("port-registry self-check ok: valid entry passes; missing port, "
          "function pointer drift and phantom entry reject")
    root = args.root.resolve()
    actual = discover_ports(root)
    rows, errors = parse_registry(root / "docs" / "port-registry.md")
    errors.extend(validate(actual, rows))
    for error in errors:
        print(f"port-registry: {error}", file=sys.stderr)
    if errors:
        return 1
    max_fps = max((item["fps"] for item in actual.values()), default=0)
    print(f"port registry ok ({len(actual)} shared ports registered, "
          f"0 missing/phantom, max function pointers {max_fps})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
