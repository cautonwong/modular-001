#!/usr/bin/env python3
"""Check the context map Mermaid diagram and domains/common file inventory."""
from __future__ import annotations

import argparse
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
MERMAID = re.compile(r"```mermaid\s*\n(.*?)```", re.S)
COMMON_PATH = re.compile(r"`(domains/common/[A-Za-z0-9_./-]+\.(?:c|h))`")


def _write(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def validate(root: Path) -> list[str]:
    root = Path(root).resolve()
    doc = root / "docs" / "design" / "context-map.md"
    if not doc.is_file():
        return ["docs/design/context-map.md is missing"]
    text = doc.read_text(encoding="utf-8", errors="replace")
    errors: list[str] = []
    blocks = MERMAID.findall(text)
    if not blocks or not any(("flowchart" in block or "graph" in block)
                            and block.strip() for block in blocks):
        errors.append("docs/design/context-map.md: missing valid Mermaid context block")
    common = root / "domains" / "common"
    actual: set[str] = set()
    if common.is_dir():
        for path in sorted(common.rglob("*")):
            if not path.is_file() or path.suffix not in (".c", ".h"):
                continue
            relative = path.relative_to(root)
            if "tests" in relative.parts:
                continue
            actual.add(relative.as_posix())
    registered = set(COMMON_PATH.findall(text))
    for path in sorted(actual - registered):
        errors.append(f"{path}: unregistered domains/common file "
                      "(add it to docs/design/context-map.md inventory)")
    for path in sorted(registered - actual):
        errors.append(f"{path}: ghost file in context-map inventory "
                      "(file does not exist under domains/common/)")
    return errors


def self_check() -> list[str]:
    failures = []
    with tempfile.TemporaryDirectory(prefix="context-map-self-") as tmp:
        root = Path(tmp)
        _write(root / "domains/common/a.c", "int a;\n")
        _write(root / "domains/common/a.h", "int a;\n")
        doc = root / "docs/design/context-map.md"
        base = ("# map\n\n```mermaid\nflowchart LR\n A --> B\n```\n\n"
                "| 文件 | 归属 |\n|---|---|\n"
                "| `domains/common/a.c` | keep |\n"
                "| `domains/common/a.h` | keep |\n")
        _write(doc, base)
        if validate(root):
            failures.append(f"clean context map rejected: {validate(root)}")
        _write(root / "domains/common/junk.c", "int junk;\n")
        if not any("unregistered domains/common file" in error
                   for error in validate(root)):
            failures.append("unregistered junk.c accepted")
        (root / "domains/common/junk.c").unlink()
        _write(doc, base + "| `domains/common/ghost.c` | ghost |\n")
        if not any("ghost file" in error for error in validate(root)):
            failures.append("ghost file entry accepted")
        _write(doc, "# map without diagram\n")
        if not any("Mermaid" in error for error in validate(root)):
            failures.append("missing Mermaid block accepted")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    failures = self_check()
    if failures:
        for failure in failures:
            print(f"context-map self-check: {failure}", file=sys.stderr)
        return 1
    print("context-map self-check ok: synced inventory passes; new junk file, "
          "ghost entry and missing Mermaid block reject")
    errors = validate(args.root.resolve())
    for error in errors:
        print(f"context-map: {error}", file=sys.stderr)
    if errors:
        return 1
    root = args.root.resolve()
    count = len(list((root / "domains/common").rglob("*.c"))) + \
        len(list((root / "domains/common").rglob("*.h")))
    print(f"context map ok (Mermaid block valid; {count} domains/common files "
          "all registered, 0 ghost entries)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
