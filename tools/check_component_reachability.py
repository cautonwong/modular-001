#!/usr/bin/env python3
"""Fail when a selected component has no production call site.

For every component selected by a product.yaml: when the component ships C
sources, at least one public nd_*_create/nd_*_init entry point must have a
call site in a .c file outside the component's paths, outside tests/ and
outside formal/. Header-only components and components without such an
entry point are reported and skipped.

tools/reachability_baseline.txt records the components whose only current
consumers are tests, with one test path each. The check fails a component
that is not in the baseline and has no production caller, and fails a
baseline entry that gained a production caller. --update rewrites the
baseline for the current tree.

--self-check builds a throwaway tree with a dead component, proves the check
fails, proves a test-only component fails, adds a production consumer, and
proves the result passes.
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
BASELINE = ROOT / "tools" / "reachability_baseline.txt"
ENTRY = re.compile(r"\b(nd_[A-Za-z0-9_]+_(?:create|init))\s*\(")
COMMENTS = re.compile(r"/\*.*?\*/|//[^\n]*", re.DOTALL)
SKIP_DIRS = {"build", "backupfiles", ".git", "__pycache__"}


def definition_at(text, match):
    """True when the match is the entry's own definition, not a consumer."""
    close = text.find(")", match.end())
    if close == -1:
        return False
    i = close + 1
    while i < len(text) and text[i].isspace():
        i += 1
    return i < len(text) and text[i] == "{"


def calls(text, entries):
    text = COMMENTS.sub(lambda match: "\n" * match.group(0).count("\n"), text)
    for match in ENTRY.finditer(text):
        name = match.group(1)
        if name not in entries:
            continue
        if definition_at(text, match):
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


def verification(path, root):
    """Tests and formal harnesses compile the code but ship nothing."""
    return bool({"tests", "formal"} & set(path.relative_to(root).parts))


def first_call(texts, owned, entries):
    entry_set = set(entries)
    for path in sorted(texts):
        if owned_by(path, owned):
            continue
        called = calls(texts[path], entry_set)
        if called:
            return called, path
    return None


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


def load_baseline(path):
    baseline = {}
    if not path.exists():
        return baseline
    for line in path.read_text(encoding="utf-8").splitlines():
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        parts = line.split()
        if len(parts) != 2:
            raise SystemExit(f"{path}: bad baseline line {line!r}")
        baseline[parts[0]] = parts[1]
    return baseline


def targets(root):
    """Resolve manifests and product selections under root."""
    root = Path(root).resolve()
    components = {c["name"]: c for c in check_components.discover(root)}
    selected = {}
    for product in sorted((root / "products").glob("*/product.yaml")):
        data = check_components.parse_manifest(product)
        for name in data.get("components", []):
            selected.setdefault(name, []).append(product.parent.name)
    return root, components, selected


def inspect(root):
    """Return one row per selected, checkable component plus skip messages."""
    root, components, selected = targets(root)
    texts = read_sources(root)
    production = {path: text for path, text in texts.items() if not verification(path, root)}
    tests = {path: text for path, text in texts.items() if verification(path, root)}
    rows = []
    skips = []
    for name in sorted(selected):
        component = components.get(name)
        if component is None:
            continue  # check_components reports unknown selections
        products = ", ".join(selected[name])
        owned = [(root / path).resolve() for path in component.get("paths", [])]
        if not any(owned_by(path, owned) for path in texts):
            skips.append(f"skip {name} (no C sources; selected by {products})")
            continue
        entries = public_entries(root, component)
        if not entries:
            skips.append(f"skip {name} (no nd_*_create/nd_*_init entry; selected by {products})")
            continue
        rows.append((name, products, entries, owned,
                     first_call(production, owned, entries),
                     first_call(tests, owned, entries)))
    return root, rows, skips


def check(root, baseline):
    root, rows, skips = inspect(root)
    errors = []
    checked = baselined = 0
    seen = set()
    for line in skips:
        print(line)
    for name, products, entries, _owned, production, test in rows:
        seen.add(name)
        if production:
            if name in baseline:
                errors.append(
                    f"{name}: baseline entry is stale; production caller "
                    f"{production[1].relative_to(root)}")
            else:
                print(f"ok {name}: {production[0]} -> {production[1].relative_to(root)}")
                checked += 1
            continue
        if name in baseline:
            recorded = baseline[name]
            actual = test[1].relative_to(root).as_posix() if test else None
            if actual == recorded:
                print(f"ok {name} (test-only): {test[0]} -> {actual}")
                baselined += 1
            else:
                errors.append(
                    f"{name}: baseline test caller {recorded} no longer calls "
                    f"{', '.join(entries)}; run --update")
            continue
        where = f"; test-only caller {test[1].relative_to(root)}" if test else ""
        errors.append(
            f"{name}: selected by {products}, but no production call site outside "
            f"{[os.path.relpath(path, root) for path in _owned]} for "
            f"{', '.join(entries)}{where}")

    for name in sorted(set(baseline) - seen):
        errors.append(f"{name}: baseline entry is stale; component is not checked")

    for error in errors:
        print(error)
    print(f"component reachability: {checked} checked, {baselined} baselined, "
          f"{len(skips)} skipped")
    return errors


def update(root, path):
    root, rows, _skips = inspect(root)
    baseline = {}
    dead = []
    for name, products, entries, _owned, production, test in rows:
        if production:
            continue
        if test:
            baseline[name] = test[1].relative_to(root).as_posix()
        else:
            dead.append(
                f"{name}: selected by {products}, but no production or test "
                f"call site for {', '.join(entries)}")
    lines = ["# component test caller",
             *[f"{name} {test}" for name, test in sorted(baseline.items())]]
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"reachability baseline updated: {len(baseline)} test-only components")
    for line in dead:
        print(line)
    return 1 if dead else 0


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
        (root / "infra").mkdir()
        (root / "infra/impl.c").write_text(
            "void *nd_dead_create(void) { return 0; }\n", encoding="utf-8")

        with redirect_stdout(io.StringIO()):
            errors = check(root, {})
        if not errors or "nd_dead_create" not in errors[0]:
            print("self-check failed: dead component was not rejected")
            return 1

        (root / "tests/unit").mkdir(parents=True)
        (root / "tests/unit/test_dead.c").write_text(
            "void *nd_dead_create(void);\n"
            "int test_dead(void) { return nd_dead_create() != 0; }\n",
            encoding="utf-8")
        with redirect_stdout(io.StringIO()):
            errors = check(root, {})
        if not errors or "test-only caller" not in errors[0]:
            print("self-check failed: test-only component was not rejected")
            return 1
        baseline_file = root / "tools/reachability_baseline.txt"
        with redirect_stdout(io.StringIO()):
            update(root, baseline_file)
        baseline = load_baseline(baseline_file)
        if baseline != {"demo.dead": "tests/unit/test_dead.c"}:
            print(f"self-check failed: baseline update wrote {baseline}")
            return 1
        with redirect_stdout(io.StringIO()):
            errors = check(root, baseline)
        if errors:
            print("self-check failed: baselined test-only component was rejected")
            return 1

        (root / "targets/demo").mkdir(parents=True)
        (root / "targets/demo/main.c").write_text(
            "void *nd_dead_create(void);\n"
            "int main(void) { return nd_dead_create() != 0; }\n", encoding="utf-8")
        with redirect_stdout(io.StringIO()):
            errors = check(root, baseline)
        if not errors or "baseline entry is stale" not in errors[0]:
            print("self-check failed: stale baseline entry was not rejected")
            return 1
        with redirect_stdout(io.StringIO()):
            errors = check(root, {})
        if errors:
            print("self-check failed: production consumer was rejected")
            return 1
        print("self-check ok: dead, definition-only, and test-only rejected; "
              "production consumer accepted; stale baseline rejected")
        return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-check", action="store_true")
    parser.add_argument("--update", action="store_true")
    args = parser.parse_args()
    if args.self_check:
        return self_check()
    if self_check() != 0:
        return 1
    if args.update:
        return update(ROOT, BASELINE)
    return 1 if check(ROOT, load_baseline(BASELINE)) else 0


if __name__ == "__main__":
    sys.exit(main())
