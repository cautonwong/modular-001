#!/usr/bin/env python3
"""Ratchet mutable file-scope statics in owned sources.

The baseline records the current debt per file. A new mutable pointer,
array, or object fails; remove it and run --update to lower the baseline.

Owned sources are domain, application, components, targets and infra.
infra/third_party, infra/soc and infra/security/crypto are vendor trees,
tests are not shipped, and build/backupfiles directories are generated, so
the scan skips them. Functions, const objects, and const pointers are not
counted. Static locals count the same way as file-scope statics; there is
no function-scope parser.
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

SELF_CHECK = (
    ("static int count;", 1),
    ("static uint8_t buffer[16];", 1),
    ("static const int *bound;", 1),
    ("static int *const fixed = &value;", 0),
    ("static const int limit = 3;", 0),
    ("static const uint8_t table[2] = {1, 2};", 0),
    ("static int helper(void) { return 0; }", 0),
    ("    static int local;", 1),
)


def strip_comments(text: str) -> str:
    return COMMENTS.sub(lambda match: "\n" * match.group(0).count("\n"), text)


def statement(text: str, start: int) -> str | None:
    """Return the static declaration at start, or None for a function."""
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


def declared(stmt: str) -> tuple[str, str] | None:
    """Classify a static declaration as a mutable pointer, array, or object."""
    decl = stmt.split("=", 1)[0]
    if "(" in decl:
        return None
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
    names = [name for name in IDENT.findall(flat) if name not in QUALIFIERS]
    if not names:
        return None
    name = names[-1]
    position = flat.rfind(name)
    star = flat.rfind("*", 0, position)
    if star != -1:
        if "const" in flat[star + 1:position].split():
            return None
        return "pointer", name
    if "const" in flat[:position].split():
        return None
    return ("array" if "[" in decl else "object"), name


def mutable(text: str) -> list[tuple[str, str]]:
    text = strip_comments(text)
    found = []
    for match in STATIC.finditer(text):
        stmt = statement(text, match.start())
        if stmt is not None:
            kind = declared(stmt)
            if kind is not None:
                found.append(kind)
    return found


def counts() -> dict[str, int]:
    found: dict[str, int] = {}
    for base in BASES:
        for path in sorted((ROOT / base).rglob("*.c")):
            rel = path.relative_to(ROOT)
            if any(rel.parts[:len(prefix)] == prefix for prefix in VENDOR):
                continue
            if any(part in SKIP_DIRS for part in rel.parts):
                continue
            number = len(mutable(path.read_text(encoding="utf-8", errors="replace")))
            if number:
                found[rel.as_posix()] = number
    return found


def load() -> dict[str, int]:
    baseline: dict[str, int] = {}
    for line in BASELINE.read_text(encoding="utf-8").splitlines():
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        path, number = line.rsplit(None, 1)
        baseline[path] = int(number)
    return baseline


def self_check() -> bool:
    for text, expected in SELF_CHECK:
        found = len(mutable(text))
        if found != expected:
            print(f"mutable globals self-check failed: {text!r} counted {found}, "
                  f"expected {expected}")
            return False
    return True


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--update", action="store_true")
    args = parser.parse_args()

    if not self_check():
        return 1

    current = counts()
    if args.update:
        lines = ["# file mutable statics",
                 *[f"{path} {n}" for path, n in current.items()]]
        BASELINE.write_text("\n".join(lines) + "\n", encoding="utf-8")
        print(f"mutable globals baseline updated: {sum(current.values())} statics")
        return 0

    baseline = load()
    failures = 0
    for path, number in sorted(current.items()):
        allowed = baseline.get(path, 0)
        if number > allowed:
            print(f"{path}: {number} mutable statics, baseline {allowed}")
            failures += 1
    for path in sorted(set(baseline) - set(current)):
        print(f"{path}: baseline entry is stale")
        failures += 1
    if failures:
        return 1
    print(f"mutable globals ok ({sum(current.values())} statics, {len(current)} files)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
