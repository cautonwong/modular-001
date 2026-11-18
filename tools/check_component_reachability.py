#!/usr/bin/env python3
"""Fail when a product selects a component that nothing calls.

For every component selected by a product.yaml: when the component ships C
sources, at least one public nd_*_create/nd_*_init entry point must have a
call site in a .c file outside the component's paths. Header-only components
and components without such an entry point are reported and skipped.

--self-check builds a throwaway tree with a dead component, proves the
check fails, adds a consumer, and proves it passes.
"""
from __future__ import annotations

import argparse
import io
import os
import re
import sys
import tempfile
from contextlib import redirect_stdout
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import check_components

ROOT = Path(__file__).resolve().parent.parent
ENTRY = re.compile(r"\b(nd_[A-Za-z0-9_]+_(?:create|init))\s*\(")
COMMENTS = re.compile(r"/\*.*?\*/|//[^\n]*", re.DOTALL)
SKIP_DIRS = {"build", "backupfiles", ".git", "__pycache__"}


def calls(text, entries):
    text = COMMENTS.sub(lambda match: "\n" * match.group(0).count("\n"), text)
    for match in ENTRY.finditer(text):
        name = match.group(1)
        if name not in entries:
            continue
        start = text.rfind("\n", 0, match.start()) + 1
        end = text.find("\n", match.end())
        line = text[start:end if end != -1 else len(text)].strip()
        if line.startswith(("extern ", "static ")) and line.endswith(";"):
            continue
        return name
    return None


def read_sources(root):
    texts = {}
    for dirpath, dirs, files in os.walk(root):
        dirs[:] = [name for name in dirs if name not in SKIP_DIRS]
        for name in files:
            if name.endswith(".c"):
                path = Path(dirpath) / name
                texts[path] = path.read_text(encoding="utf-8", errors="replace")
    return texts


def public_entries(root, component):
    entries = set()
    for owned in component.get("paths", []):
        base = root / owned
        headers = list(base.glob("*.h")) + list((base / "include").rglob("*.h"))
        for header in headers:
            text = header.read_text(encoding="utf-8", errors="replace")
            entries.update(match.group(1) for match in ENTRY.finditer(text))
    return sorted(entries)


def owned_by(path, owned):
    return any(path == base or base in path.parents for base in owned)


def check(root):
    root = Path(root).resolve()
    components = {c["name"]: c for c in check_components.discover(root)}
    selected = {}
    for product in sorted((root / "products").glob("*/product.yaml")):
        data = check_components.parse_manifest(product)
        for name in data.get("components", []):
            selected.setdefault(name, []).append(product.parent.name)

    texts = read_sources(root)
    errors = []
    checked = skipped = 0
    for name in sorted(selected):
        component = components.get(name)
        if component is None:
            continue  # check_components reports unknown selections
        products = ", ".join(selected[name])
        owned = [(root / path).resolve() for path in component.get("paths", [])]
        if not any(owned_by(path, owned) for path in texts):
            print(f"skip {name} (no C sources; selected by {products})")
            skipped += 1
            continue
        entries = public_entries(root, component)
        if not entries:
            print(f"skip {name} (no nd_*_create/nd_*_init entry; selected by {products})")
            skipped += 1
            continue

        hit = None
        entry_set = set(entries)
        for path, text in texts.items():
            if owned_by(path, owned):
                continue
            called = calls(text, entry_set)
            if called:
                hit = (called, path)
                break
        if hit is None:
            errors.append(
                f"{name}: selected by {products}, but no call site outside "
                f"{component.get('paths')} for {', '.join(entries)}")
            continue
        print(f"ok {name}: {hit[0]} -> {hit[1].relative_to(root)}")
        checked += 1

    for error in errors:
        print(error)
    print(f"component reachability: {checked} checked, {skipped} skipped")
    return errors


def self_check():
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        (root / "components/demo/dead/include").mkdir(parents=True)
        (root / "products/demo").mkdir(parents=True)
        (root / "components/demo/dead/component.yaml").write_text(
            "name: demo.dead\n"
            "version: 0.1.0\n"
            "layer: protocol\n"
            "paths: [components/demo/dead]\n"
            "dependencies: []\n"
            "legacy: false\n", encoding="utf-8")
        (root / "components/demo/dead/include/nd_dead.h").write_text(
            "void *nd_dead_create(void);\n", encoding="utf-8")
        (root / "components/demo/dead/nd_dead.c").write_text(
            '#include "include/nd_dead.h"\n'
            "void *nd_dead_create(void) { return 0; }\n", encoding="utf-8")
        (root / "products/demo/product.yaml").write_text(
            "name: demo\ncomponents: [demo.dead]\n", encoding="utf-8")

        with redirect_stdout(io.StringIO()):
            errors = check(root)
        if not errors or "nd_dead_create" not in errors[0]:
            print("self-check failed: dead component was not rejected")
            return 1

        (root / "targets/demo").mkdir(parents=True)
        (root / "targets/demo/main.c").write_text(
            "void *nd_dead_create(void);\n"
            "int main(void) { return nd_dead_create() != 0; }\n", encoding="utf-8")
        with redirect_stdout(io.StringIO()):
            errors = check(root)
        if errors:
            print("self-check failed: consumed component was rejected")
            return 1
        print("self-check ok: dead component rejected, consumed component accepted")
        return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-check", action="store_true")
    args = parser.parse_args()
    if args.self_check:
        return self_check()
    if self_check() != 0:
        return 1
    return 1 if check(ROOT) else 0


if __name__ == "__main__":
    sys.exit(main())
