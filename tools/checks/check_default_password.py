#!/usr/bin/env python3
"""Reject hardcoded default passwords in production C sources.

The firmware simulation keeps the legacy factory defaults so the acceptance
fixtures stay byte-compatible, but production builds must not ship those
plaintext credentials. Hits inside a positive ``ND_FIRMWARE_SIM`` preprocessor
branch are ignored; hits on the production path are violations.
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PRODUCTION_ROOTS = ("domains", "components", "infra", "targets")
SKIP_PARTS = {"tests", "third_party", "vendor", "build", "backupfiles",
              "__pycache__"}
PATTERNS = (
    ("literal 00000000 default password",
     re.compile(r"(?:'\s*0\s*'\s*,\s*){7}'\s*0\s*'")),
    ("02-level default password",
     re.compile(r"\b0x02\s*,\s*0x56\s*,\s*0x34\s*,\s*0x12\b", re.IGNORECASE)),
    ("04-level default password",
     re.compile(r"\b0x04\s*,\s*0x78\s*,\s*0x56\s*,\s*0x34\b", re.IGNORECASE)),
)


def strip_comments(line: str, in_block: bool) -> tuple[str, bool]:
    out = []
    i = 0
    while i < len(line):
        if in_block:
            end = line.find("*/", i)
            if end < 0:
                return "".join(out), True
            i = end + 2
            in_block = False
            continue
        start = line.find("/*", i)
        slashes = line.find("//", i)
        if slashes >= 0 and (start < 0 or slashes < start):
            out.append(line[i:slashes])
            return "".join(out), False
        if start < 0:
            out.append(line[i:])
            return "".join(out), False
        out.append(line[i:start])
        i = start + 2
        in_block = True
    return "".join(out), in_block


def sim_condition(directive: str, expression: str) -> str:
    if "ND_FIRMWARE_SIM" not in expression:
        return "none"
    if directive == "ifdef":
        return "true"
    if directive == "ifndef":
        return "invert"
    if re.search(r"!\s*defined\s*\(\s*ND_FIRMWARE_SIM\s*\)", expression):
        return "invert"
    if re.search(r"!\s*ND_FIRMWARE_SIM\b", expression):
        return "invert"
    return "true"


def in_sim_branch(stack: list[dict]) -> bool:
    return any(frame["branch_sim"] for frame in stack)


def scan_source(text: str) -> list[tuple[int, str]]:
    violations: list[tuple[int, str]] = []
    stack: list[dict] = []
    in_block = False
    for lineno, raw in enumerate(text.splitlines(), 1):
        line, in_block = strip_comments(raw, in_block)
        stripped = line.strip()
        if stripped.startswith("#"):
            match = re.match(r"#\s*(if|ifdef|ifndef|elif|else|endif)\b(.*)",
                             stripped)
            if match:
                directive, expression = match.group(1), match.group(2).strip()
                if directive in ("if", "ifdef", "ifndef"):
                    parent = in_sim_branch(stack)
                    condition = sim_condition(directive, expression)
                    branch_sim = parent or condition == "true"
                    stack.append({"condition": condition, "parent": parent,
                                  "branch_sim": branch_sim})
                elif directive in ("elif", "else") and stack:
                    top = stack[-1]
                    if directive == "else":
                        if top["condition"] == "true":
                            top["branch_sim"] = top["parent"]
                        elif top["condition"] == "invert":
                            top["branch_sim"] = True
                        else:
                            top["branch_sim"] = top["parent"]
                    else:
                        condition = sim_condition("if", expression)
                        if top["condition"] == "true":
                            top["branch_sim"] = top["parent"]
                        elif condition == "true":
                            top["branch_sim"] = True
                        else:
                            top["branch_sim"] = top["parent"]
                elif directive == "endif" and stack:
                    stack.pop()
            continue
        if in_sim_branch(stack):
            continue
        for description, pattern in PATTERNS:
            if pattern.search(line):
                violations.append((lineno, description))
    return violations


def production_files(root: Path = ROOT) -> list[tuple[Path, str]]:
    try:
        output = subprocess.check_output(
            ["git", "-C", str(root), "ls-files", "-z"],
            stderr=subprocess.DEVNULL)
        paths = [name for name in output.decode().split("\0") if name]
    except (OSError, subprocess.CalledProcessError):
        paths = []
        for base in PRODUCTION_ROOTS:
            start = root / base
            if start.is_dir():
                for path in start.rglob("*"):
                    if path.suffix in (".c", ".h"):
                        paths.append(path.relative_to(root).as_posix())
    result = []
    for relative in sorted(paths):
        if not relative.endswith((".c", ".h")):
            continue
        if not relative.startswith(tuple(base + "/" for base in PRODUCTION_ROOTS)):
            continue
        parts = set(relative.split("/"))
        if parts & SKIP_PARTS:
            continue
        result.append((root / relative, relative))
    return result


def self_check() -> list[str]:
    failures: list[str] = []
    fixtures = [
        ("unguarded literal", "const uint8_t p[] = {8, '0', '0', '0', '0', "
         "'0', '0', '0', '0'};\n", 1),
        ("unguarded 02", "const uint8_t p[] = {4, 0x02, 0x56, 0x34, 0x12};\n", 1),
        ("unguarded 04", "const uint8_t p[] = {4, 0x04, 0x78, 0x56, 0x34};\n", 1),
        ("sim literal", "#if defined(ND_FIRMWARE_SIM)\n"
         "const uint8_t p[] = {8, '0', '0', '0', '0', '0', '0', '0', '0'};\n"
         "#else\nconst uint8_t p[] = {8, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, "
         "0xFF, 0xFF};\n#endif\n", 0),
        ("sim 02/04", "#ifdef ND_FIRMWARE_SIM\n"
         "const uint8_t a[] = {4, 0x02, 0x56, 0x34, 0x12};\n"
         "const uint8_t b[] = {4, 0x04, 0x78, 0x56, 0x34};\n#endif\n", 0),
        ("production else", "#ifndef ND_FIRMWARE_SIM\n"
         "const uint8_t p[] = {4, 0x02, 0x56, 0x34, 0x12};\n#endif\n", 1),
        ("sim else literal", "#ifndef ND_FIRMWARE_SIM\n"
         "const uint8_t p[] = {8, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, "
         "0xFF};\n#else\n"
         "const uint8_t q[] = {8, '0', '0', '0', '0', '0', '0', '0', '0'};\n"
         "#endif\n", 0),
        ("comment only", "/* const uint8_t p[] = {4, 0x02, 0x56, 0x34, 0x12}; */\n",
         0),
    ]
    for name, source, expected in fixtures:
        found = scan_source(source)
        if len(found) != expected:
            failures.append(f"self-check: {name} returned {len(found)} hits, "
                            f"expected {expected}")
    return failures


def repo_violations(root: Path = ROOT) -> list[str]:
    errors: list[str] = []
    for path, relative in production_files(root):
        try:
            text = path.read_text(encoding="utf-8", errors="replace")
        except OSError as error:
            errors.append(f"{relative}: cannot read: {error}")
            continue
        for lineno, description in scan_source(text):
            errors.append(f"{relative}:{lineno}: {description}")
    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    self_failures = self_check()
    for failure in self_failures:
        print(failure, file=sys.stderr)
    if self_failures:
        return 1
    print("default password self-check ok")
    errors = repo_violations(args.root)
    for error in errors:
        print(f"error: {error}", file=sys.stderr)
    if errors:
        return 1
    print("default password check ok (0 production violations)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
