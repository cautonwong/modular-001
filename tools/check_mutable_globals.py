#!/usr/bin/env python3
"""Ratchet mutable file-scope globals in owned sources.

The baseline records every mutable name as one line per path and name. A new
name fails even when the same file removes an old name; a stale entry fails
until --update, which rewrites the current names.

The scan covers static declarations, function-local statics included, and
non-static file-scope declarations that start at column 0 and live at brace
depth 0. Function-local non-statics are indented or inside braces, so they do
not count. const objects, const pointers, extern declarations, typedefs,
prototypes and function definitions are not counted.

Owned sources are domain, application, components, targets and infra.
infra/third_party, infra/soc and infra/security/crypto are vendor trees,
tests are not shipped, and build/backupfiles directories are generated, so
the scan skips them. Headers, declarations produced by macros, and
overlapping #if branches are not parsed.
"""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BASELINE = ROOT / "tools" / "mutable_globals_baseline.txt"
BASES = ("domain", "application", "components", "targets", "infra")
SKIP_DIRS = {"build", "backupfiles", ".git", "__pycache__", "tests"}
VENDOR = {("infra", "third_party"), ("infra", "soc"), ("infra", "security", "crypto")}
COMMENTS = re.compile(r"/\*.*?\*/|//[^\n]*", re.DOTALL)
STATIC = re.compile(r"^[ \t]*static\b", re.MULTILINE)
IDENT = re.compile(r"[A-Za-z_]\w*")
QUALIFIERS = {"const", "volatile", "static", "inline", "struct", "union",
              "enum", "register", "extern"}
STATEMENT_KEYWORDS = {"return", "goto", "if", "else", "while", "for",
                      "switch", "case", "default", "do", "break", "continue",
                      "sizeof", "asm", "__asm", "typedef"}

SELF_CHECK = (
    # static declarations, including function-local statics
    ("static int count;", ["count"]),
    ("static uint8_t buffer[16];", ["buffer"]),
    ("static const int *bound;", ["bound"]),
    ("static int *const fixed = &value;", []),
    ("static const int limit = 3;", []),
    ("static const uint8_t table[2] = {1, 2};", []),
    ("static int helper(void) { return 0; }", []),
    ("    static int local;", ["local"]),
    ("static int first, *second;", ["first", "second"]),
    # non-static file-scope globals
    ("uint8_t *p;", ["p"]),
    ("unsigned char table[4];", ["table"]),
    ("struct foo value;", ["value"]),
    ("const int limit = 3;", []),
    ("extern int shared;", []),
    ("int helper(void);", []),
    ("int helper(void) { return 0; }", []),
    ("void run(void) {\n    int local;\n}", []),
    ("void run(void) {\nint unindented;\n}", []),
)


def strip_comments(text: str) -> str:
    return COMMENTS.sub(lambda match: "\n" * match.group(0).count("\n"), text)


def statement(text: str, start: int) -> str | None:
    """Return the declaration at start, or None for a function definition."""
    brace = paren = 0
    for position in range(start, len(text)):
        char = text[position]
        if char == "(":
            paren += 1
        elif char == ")":
            paren -= 1
        elif char == "{":
            if brace == 0 and paren == 0 and ")" in text[start:position]:
                return None
            brace += 1
        elif char == "}":
            brace -= 1
        elif char == ";" and brace == 0 and paren == 0:
            return text[start:position]
    return None


def strip_braces(stmt: str) -> str:
    """Drop struct, enum and initializer bodies, keeping the declarators."""
    kept = []
    depth = 0
    for char in stmt:
        if char == "{":
            depth += 1
        elif char == "}":
            depth = max(0, depth - 1)
        elif depth == 0:
            kept.append(char)
    return "".join(kept)


def fragments(stmt: str) -> list[str]:
    """Split a declaration at top-level commas, including initializers."""
    parts: list[str] = []
    current: list[str] = []
    depth = 0
    for char in stmt:
        if char in "([{":
            depth += 1
        elif char in ")]}":
            depth = max(0, depth - 1)
        if char == "," and depth == 0:
            parts.append("".join(current))
            current = []
        else:
            current.append(char)
    parts.append("".join(current))
    return parts


def declared(stmt: str) -> list[tuple[str, str]]:
    """Classify every declarator in a declaration as a mutable pointer,
    array, or object."""
    found: list[tuple[str, str]] = []
    base_const = False
    for index, fragment in enumerate(fragments(strip_braces(stmt))):
        decl = fragment.split("=", 1)[0]
        if "(" in decl:
            continue
        bare = []
        depth = 0
        for char in decl:
            if char == "[":
                depth += 1
            elif char == "]":
                depth = max(0, depth - 1)
            elif depth == 0:
                bare.append(char)
        flat = "".join(bare)
        tokens = IDENT.findall(flat)
        if any(token in STATEMENT_KEYWORDS for token in tokens):
            continue
        names = [token for token in tokens if token not in QUALIFIERS]
        if not names or (index == 0 and len(names) < 2):
            continue
        name = names[-1]
        position = flat.rfind(name)
        star = flat.rfind("*", 0, position)
        if star != -1:
            if "const" in flat[star + 1:position].split():
                continue
            found.append(("pointer", name))
            if index == 0:
                base_const = "const" in flat[:star].split()
        else:
            if index == 0:
                base_const = "const" in flat[:position].split()
            if base_const or "const" in flat[:position].split():
                continue
            found.append(("array" if "[" in decl else "object", name))
    return found


def depth_zero_lines(text: str) -> list[int]:
    """Return line-start offsets whose brace depth is zero."""
    offsets = []
    depth = 0
    in_string = in_char = False
    escape = False
    line_start = True
    for index, char in enumerate(text):
        if line_start:
            if depth == 0 and not in_string and not in_char:
                offsets.append(index)
            line_start = False
        if in_string or in_char:
            if escape:
                escape = False
            elif char == "\\":
                escape = True
            elif in_string and char == '"':
                in_string = False
            elif in_char and char == "'":
                in_char = False
            elif char == "\n":
                in_string = in_char = escape = False
        else:
            if char == '"':
                in_string = True
            elif char == "'":
                in_char = True
            elif char == "{":
                depth += 1
            elif char == "}":
                depth = max(0, depth - 1)
        if char == "\n":
            line_start = True
    return offsets


def mutable(text: str) -> list[tuple[str, str]]:
    text = strip_comments(text)
    found: list[tuple[str, str]] = []
    for match in STATIC.finditer(text):
        stmt = statement(text, match.start())
        if stmt is not None:
            found.extend(declared(stmt))
    for offset in depth_zero_lines(text):
        if not text[offset].isalpha() and text[offset] != "_":
            continue
        stmt = statement(text, offset)
        if stmt is None or re.match(r"\s*(static|extern|typedef)\b", stmt):
            continue
        found.extend(declared(stmt))
    return found


def names() -> dict[str, set[str]]:
    found: dict[str, set[str]] = {}
    for base in BASES:
        for path in sorted((ROOT / base).rglob("*.c")):
            rel = path.relative_to(ROOT)
            if any(rel.parts[:len(prefix)] == prefix for prefix in VENDOR):
                continue
            if any(part in SKIP_DIRS for part in rel.parts):
                continue
            declared_names = {name for _, name in mutable(path.read_text(
                encoding="utf-8", errors="replace"))}
            if declared_names:
                found[rel.as_posix()] = declared_names
    return found


def load() -> dict[str, set[str]]:
    baseline: dict[str, set[str]] = {}
    for line in BASELINE.read_text(encoding="utf-8").splitlines():
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        path, name = line.rsplit(None, 1)
        baseline.setdefault(path, set()).add(name)
    return baseline


def diff(baseline: dict[str, set[str]],
         current: dict[str, set[str]]) -> list[str]:
    failures = []
    for path in sorted(current):
        for name in sorted(current[path] - baseline.get(path, set())):
            failures.append(f"{path}: new mutable global {name!r} is not in the baseline")
    for path in sorted(baseline):
        for name in sorted(baseline[path] - current.get(path, set())):
            failures.append(f"{path}: baseline entry {name!r} is stale")
    return failures


def self_check() -> bool:
    for text, expected in SELF_CHECK:
        got = [name for _, name in mutable(text)]
        if got != expected:
            print(f"mutable globals self-check failed: {text!r} counted "
                  f"{got}, expected {expected}")
            return False
    probes = (
        ("a new name fails when the same file drops an old one",
         {"f.c": {"old"}}, {"f.c": {"new"}}, 2),
        ("an unchanged name passes",
         {"f.c": {"keep"}}, {"f.c": {"keep"}}, 0),
        ("--update makes the current names pass",
         {"f.c": {"new"}}, {"f.c": {"new"}}, 0),
        ("a removed name is stale",
         {"f.c": {"a", "b"}}, {"f.c": {"a"}}, 1),
    )
    for label, baseline, current, expected in probes:
        failures = diff(baseline, current)
        if len(failures) != expected:
            print(f"mutable globals self-check failed: {label}, got "
                  f"{failures}, expected {expected} failures")
            return False
    return True


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--update", action="store_true")
    args = parser.parse_args()

    if not self_check():
        return 1

    current = names()
    if args.update:
        lines = ["# path name"]
        for path in sorted(current):
            for name in sorted(current[path]):
                lines.append(f"{path} {name}")
        BASELINE.write_text("\n".join(lines) + "\n", encoding="utf-8")
        total = sum(len(found) for found in current.values())
        print(f"mutable globals baseline updated: {total} names in "
              f"{len(current)} files")
        return 0

    failures = diff(load(), current)
    for failure in failures:
        print(failure)
    if failures:
        return 1
    total = sum(len(found) for found in current.values())
    print(f"mutable globals ok ({total} names, {len(current)} files)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
