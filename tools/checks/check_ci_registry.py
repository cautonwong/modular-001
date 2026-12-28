#!/usr/bin/env python3
"""Reject CI entries that cannot exercise their guardrail.

A checker's self-check fixtures must run on every invocation, inside the
checker, so CI cannot pass --self-check and accidentally turn a real scan into
a fixture-only run. This parses tools/ci_matrix.py and fails when:

- a check or run command passes --self-check;
- the same label appears twice;
- a str(root / "tools/...") reference names a missing file;
- more than 10 top-level .py/.sh entry points sit directly under tools/.

Parsing is AST-based so the matrix's shared (label, command) table and its
matrix.check/matrix.run calls are read the same way Python reads them.
"""
from __future__ import annotations

import argparse
import ast
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CI_MATRIX = ROOT / "tools" / "ci_matrix.py"
SELF_CHECK_IN_CI = "self-check 必须在 checker 内每次跑，不得作为 CI 参数"
MAX_TOP_LEVEL = 9


def top_level_entry_points(root: Path) -> list[str]:
    tools = root / "tools"
    return sorted(path.name for path in tools.iterdir()
                  if path.is_file() and path.suffix in (".py", ".sh"))


def commands(tree: ast.AST):
    """Yield (label node, command node) for every check or run call."""
    for node in ast.walk(tree):
        if isinstance(node, ast.For) and isinstance(node.iter, ast.List):
            targets = node.target
            if isinstance(targets, ast.Tuple) and len(targets.elts) == 2:
                for item in node.iter.elts:
                    if isinstance(item, ast.Tuple) and len(item.elts) == 2:
                        yield item.elts[0], item.elts[1]
        if (isinstance(node, ast.Call)
                and isinstance(node.func, ast.Attribute)
                and node.func.attr in ("check", "run")
                and isinstance(node.func.value, ast.Name)
                and len(node.args) >= 2):
            yield node.args[0], node.args[1]


def label_text(node: ast.AST) -> str | None:
    if isinstance(node, ast.Constant) and isinstance(node.value, str):
        return node.value
    if isinstance(node, ast.JoinedStr):
        return "".join(
            value.value if isinstance(value, ast.Constant)
            else "{}" for value in node.values)
    return None


def command_strings(node: ast.AST) -> list[str]:
    return [child.value for child in ast.walk(node)
            if isinstance(child, ast.Constant) and isinstance(child.value, str)]


def tool_paths(tree: ast.AST) -> list[str]:
    paths = []
    for node in ast.walk(tree):
        if (isinstance(node, ast.BinOp) and isinstance(node.op, ast.Div)
                and isinstance(node.left, ast.Name) and node.left.id == "root"
                and isinstance(node.right, ast.Constant)
                and isinstance(node.right.value, str)
                and node.right.value.startswith("tools/")):
            paths.append(node.right.value)
    return paths


def registry_errors(source: str, root: Path) -> list[str]:
    try:
        tree = ast.parse(source)
    except SyntaxError as error:
        return [f"ci_matrix parse failed: {error}"]
    errors = []
    labels = []
    for label_node, command_node in commands(tree):
        label = label_text(label_node)
        if isinstance(label_node, ast.Constant):
            labels.append(label_node.value)
        strings = command_strings(command_node)
        if "--self-check" in strings:
            errors.append(f"{label or '<dynamic>'}: {SELF_CHECK_IN_CI}")
    seen = set()
    for label in labels:
        if label in seen:
            errors.append(f"duplicate CI label: {label}")
        seen.add(label)
    for path in tool_paths(tree):
        if not (root / path).is_file():
            errors.append(f"CI references missing tool: {path}")
    return errors


def self_check() -> bool:
    fixtures = {
        "clean": (
            'for label, command in [\n'
            '    ("check:one", [sys.executable, str(root / "tools/present.py")]),\n'
            ']:\n'
            '    matrix.check(label, command)\n'
            'matrix.run("check:two", [str(root / "tools/present.py")])\n',
            None,
        ),
        "self-check flag": (
            'matrix.check("check:flag", ["python", "x.py", "--self-check"])\n',
            SELF_CHECK_IN_CI,
        ),
        "duplicate label": (
            'for label, command in [\n'
            '    ("check:dup", ["one"]),\n'
            '    ("check:dup", ["two"]),\n'
            ']:\n'
            '    matrix.check(label, command)\n',
            "duplicate CI label: check:dup",
        ),
        "missing tool": (
            'matrix.check("check:missing", [str(root / "tools/absent.py")])\n',
            "CI references missing tool: tools/absent.py",
        ),
    }
    failures = []
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        (root / "tools").mkdir()
        (root / "tools" / "present.py").write_text("", encoding="utf-8")
        for name, (source, expected) in fixtures.items():
            path = root / "ci_matrix.py"
            path.write_text(source, encoding="utf-8")
            errors = registry_errors(path.read_text(encoding="utf-8"), root)
            if expected is None:
                if errors:
                    failures.append(f"{name}: reported {errors}")
            elif not any(expected in error for error in errors):
                failures.append(f"{name}: did not report {expected!r}")
    # Memory-throttle self-check against the real ci_matrix helpers.
    sys.path.insert(0, str(ROOT / "tools"))
    import os
    import ci_matrix
    expected_high = min(4, os.cpu_count() or 1)
    cases = (
        ("5.8 GiB parallel", ci_matrix.compute_parallel_jobs(5.8, {}), 1),
        ("5.8 GiB batch", ci_matrix.compute_batch_workers(5.8, {}), 1),
        ("8.0 GiB parallel", ci_matrix.compute_parallel_jobs(8.0, {}), 2),
        ("8.0 GiB batch", ci_matrix.compute_batch_workers(8.0, {}), 2),
        ("16.0 GiB parallel", ci_matrix.compute_parallel_jobs(16.0, {}),
         expected_high),
        ("CI_JOBS override", ci_matrix.compute_parallel_jobs(
            5.8, {"CI_JOBS": "2"}), 2),
        ("CMAKE_BUILD_PARALLEL_LEVEL override",
         ci_matrix.compute_batch_workers(
             5.8, {"CMAKE_BUILD_PARALLEL_LEVEL": "3"}), 3),
    )
    for name, actual, wanted in cases:
        if actual != wanted:
            failures.append(f"{name}: expected {wanted}, got {actual}")
    for failure in failures:
        print(f"check_ci_registry self-check: {failure}")
    if failures:
        return False
    print("check_ci_registry self-check ok: self-check flag, duplicate label, "
          "missing tool and memory-throttle fixtures all behave")
    return True


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    root = args.root.resolve()
    if not self_check():
        return 1
    matrix = root / "tools" / "ci_matrix.py"
    errors = registry_errors(matrix.read_text(encoding="utf-8"), root)
    entries = top_level_entry_points(root)
    if len(entries) > MAX_TOP_LEVEL:
        errors.append(f"tools/ has {len(entries)} top-level entry points "
                      f"(max {MAX_TOP_LEVEL}): {', '.join(entries)}")
    for error in errors:
        print(f"error: {error}", file=sys.stderr)
    if errors:
        return 1
    print(f"ci registry ok ({len(entries)} top-level tools entries)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
