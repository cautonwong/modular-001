#!/usr/bin/env python3
"""Static hot-path call-depth gate (<= 4 hops) for drivers and components/core.

Parses C function definitions and same-component static call edges while
ignoring comments, string/char literals, preprocessor directives, control
keywords and macro invocations.
"""
from __future__ import annotations

import argparse
import re
import sys
import tempfile
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
MAX_HOPS = 4
ENTRY_SUFFIXES = ("_step", "_start", "_poll", "_isr", "_push", "_pop",
                  "_put", "_get", "_submit")
KEYWORDS = {
    "if", "else", "for", "while", "do", "switch", "case", "default",
    "return", "goto", "break", "continue", "sizeof", "_Static_assert",
    "_Alignof", "alignof", "typeof", "__typeof__", "defined",
    "__attribute__", "__asmlinkage", "asm", "__asm", "struct", "union",
    "enum", "typedef", "static", "const", "volatile", "extern", "inline",
    "void", "char", "short", "int", "long", "float", "double", "signed",
    "unsigned", "bool", "_Bool",
}
IDENT = re.compile(r"[A-Za-z_]\w*")


def strip_c(text: str) -> str:
    """Remove comments/strings/chars and preprocessor directive lines."""
    out: list[str] = []
    i = 0
    n = len(text)
    while i < n:
        char = text[i]
        nxt = text[i + 1] if i + 1 < n else ""
        if char == "/" and nxt == "/":
            i += 2
            while i < n and text[i] != "\n":
                i += 1
            continue
        if char == "/" and nxt == "*":
            i += 2
            while i + 1 < n and not (text[i] == "*" and text[i + 1] == "/"):
                out.append("\n" if text[i] == "\n" else " ")
                i += 1
            i += 2
            continue
        if char in ('"', "'"):
            quote = char
            out.append(" ")
            i += 1
            while i < n:
                if text[i] == "\\":
                    i += 2
                    continue
                if text[i] == quote:
                    i += 1
                    break
                if text[i] == "\n":
                    out.append("\n")
                i += 1
            continue
        out.append(char)
        i += 1
    cleaned = "".join(out)
    lines = cleaned.splitlines(keepends=True)
    result: list[str] = []
    skip = False
    for line in lines:
        if skip:
            skip = line.rstrip("\n").endswith("\\")
            result.append("\n")
            continue
        if line.lstrip().startswith("#"):
            skip = line.rstrip("\n").endswith("\\")
            result.append("\n")
            continue
        result.append(line)
    return "".join(result)


def _match_paren(text: str, start: int) -> int | None:
    depth = 0
    i = start
    while i < len(text):
        if text[i] == "(":
            depth += 1
        elif text[i] == ")":
            depth -= 1
            if depth == 0:
                return i
        i += 1
    return None


def _match_brace(text: str, start: int) -> int | None:
    depth = 0
    i = start
    while i < len(text):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return i
        i += 1
    return None


def parse_functions(text: str) -> dict[str, str]:
    cleaned = strip_c(text)
    functions: dict[str, str] = {}
    i = 0
    n = len(cleaned)
    while i < n:
        char = cleaned[i]
        if char == "{":
            end = _match_brace(cleaned, i)
            i = n if end is None else end + 1
            continue
        match = IDENT.match(cleaned, i)
        if not match:
            i += 1
            continue
        name = match.group(0)
        j = match.end()
        while j < n and cleaned[j].isspace():
            j += 1
        if name in KEYWORDS or j >= n or cleaned[j] != "(":
            i = match.end()
            continue
        close = _match_paren(cleaned, j)
        if close is None:
            i = match.end()
            continue
        k = close + 1
        while k < n and cleaned[k].isspace():
            k += 1
        # Skip __attribute__((...)) clauses between the signature and body.
        while cleaned.startswith("__attribute__", k):
            attr_start = cleaned.find("(", k)
            if attr_start < 0:
                break
            attr_close = _match_paren(cleaned, attr_start)
            if attr_close is None:
                break
            k = attr_close + 1
            while k < n and cleaned[k].isspace():
                k += 1
        if k < n and cleaned[k] == "{":
            end = _match_brace(cleaned, k)
            if end is None:
                break
            functions[name] = cleaned[k + 1:end]
            i = end + 1
            continue
        i = match.end()
    return functions


def extract_calls(body: str, names: set[str]) -> set[str]:
    calls: set[str] = set()
    for match in IDENT.finditer(body):
        name = match.group(0)
        if name not in names or name in KEYWORDS:
            continue
        before = body[:match.start()].rstrip()
        if before.endswith(".") or before.endswith("->"):
            continue
        j = match.end()
        while j < len(body) and body[j].isspace():
            j += 1
        if j >= len(body) or body[j] != "(":
            continue
        calls.add(name)
    return calls


def analyze_files(files: list[Path], root: Path) -> tuple[list[str], int, int, int]:
    errors: list[str] = []
    function_count = 0
    entry_count = 0
    max_depth_seen = 0
    groups: dict[Path, list[Path]] = defaultdict(list)
    for path in sorted(files):
        groups[path.parent].append(path)
    for directory, group_files in sorted(groups.items()):
        functions: dict[str, str] = {}
        file_of: dict[str, Path] = {}
        for path in group_files:
            try:
                text = path.read_text(encoding="utf-8", errors="replace")
            except OSError:
                continue
            parsed = parse_functions(text)
            for name, body in parsed.items():
                functions[name] = body
                file_of[name] = path
        function_count += len(functions)
        names = set(functions)
        edges = {name: extract_calls(body, names) for name, body in functions.items()}
        entries = sorted(name for name in names
                         if name.endswith(ENTRY_SUFFIXES))
        entry_count += len(entries)
        reported_cycles: set[tuple[str, ...]] = set()
        for entry in entries:
            # Depth memo only valid on acyclic paths; detect cycles via stack.
            memo: dict[str, int] = {}

            def walk(node: str, path: list[str]) -> int:
                if node in path:
                    start = path.index(node)
                    cycle = tuple(path[start:] + [node])
                    if cycle not in reported_cycles:
                        reported_cycles.add(cycle)
                        rel = file_of.get(entry, group_files[0]).relative_to(root).as_posix()
                        errors.append(
                            f"{rel}: recursive hot-path cycle from {entry}: "
                            + " -> ".join(cycle))
                    return 0
                if node in memo:
                    return memo[node]
                deepest = 0
                for callee in sorted(edges.get(node, set())):
                    deepest = max(deepest, 1 + walk(callee, path + [node]))
                memo[node] = deepest
                return deepest

            depth = walk(entry, [])
            max_depth_seen = max(max_depth_seen, depth)
            if depth > MAX_HOPS:
                rel = file_of.get(entry, group_files[0]).relative_to(root).as_posix()
                errors.append(
                    f"{rel}: hot-path entry {entry} reaches {depth} hops "
                    f"(> {MAX_HOPS})")
    return errors, function_count, entry_count, max_depth_seen


def scan(root: Path) -> tuple[list[str], int, int, int]:
    root = Path(root).resolve()
    files: list[Path] = []
    for base in (root / "infra" / "drivers", root / "components" / "core"):
        if base.is_dir():
            files.extend(sorted(base.rglob("*.c")))
    return analyze_files(files, root)


def _write(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def self_check() -> list[str]:
    failures: list[str] = []

    def fixture(files: dict[str, str]) -> tuple[list[str], int]:
        with tempfile.TemporaryDirectory(prefix="call-depth-self-") as tmp:
            root = Path(tmp)
            for relative, text in files.items():
                _write(root / relative, text)
            errors, _, _, max_depth = scan(root)
            return errors, max_depth

    three_hop = {
        "infra/drivers/test/good/good.c":
            "static int h3(void){return 0;}\n"
            "static int h2(void){return h3();}\n"
            "static int h1(void){return h2();}\n"
            "int good_step(void){return h1();}\n",
    }
    errors, depth = fixture(three_hop)
    if errors or depth != 3:
        failures.append(f"3-hop fixture failed: errors={errors} depth={depth}")

    five_hop = {
        "infra/drivers/test/bad/bad.c":
            "static int h5(void){return 0;}\n"
            "static int h4(void){return h5();}\n"
            "static int h3(void){return h4();}\n"
            "static int h2(void){return h3();}\n"
            "static int h1(void){return h2();}\n"
            "int bad_step(void){return h1();}\n",
    }
    errors, _ = fixture(five_hop)
    if not any("reaches 5 hops" in error for error in errors):
        failures.append(f"5-hop fixture not rejected: {errors}")

    direct_recursion = {
        "infra/drivers/test/rec/rec.c":
            "int rec_step(void){return rec_step();}\n",
    }
    errors, _ = fixture(direct_recursion)
    if not any("recursive" in error for error in errors):
        failures.append(f"direct recursion not rejected: {errors}")

    mutual_recursion = {
        "components/core/test/mut/mut.c":
            "static int b(void);\n"
            "static int a(void){return b();}\n"
            "static int b(void){return a();}\n"
            "int mut_poll(void){return a();}\n",
    }
    errors, _ = fixture(mutual_recursion)
    if not any("recursive" in error for error in errors):
        failures.append(f"mutual recursion not rejected: {errors}")

    noise = {
        "components/core/noise/noise.c":
            "#define CALL_CHAIN deep1(); deep2(); deep3(); deep4(); deep5()\n"
            "/* deep1(); deep2(); */\n"
            "static int deep5(void){return 0;}\n"
            "static int deep4(void){return deep5();}\n"
            "static int deep3(void){return deep4();}\n"
            "static int deep2(void){return deep3();}\n"
            "static int deep1(void){return deep2();}\n"
            "int noise_step(void){\n"
            "    const char *doc = \"deep1(); deep2();\";\n"
            "    (void)doc;\n"
            "    if (deep1 == 0) { for (int i = 0; i < 1; i++) { } }\n"
            "    while (0) { }\n"
            "    switch (0) { default: break; }\n"
            "    return (int)sizeof(deep1);\n"
            "}\n",
    }
    errors, _ = fixture(noise)
    if errors:
        failures.append(f"comment/string/preprocessor/macro noise rejected: {errors}")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    failures = self_check()
    if failures:
        for failure in failures:
            print(f"call-depth self-check: {failure}", file=sys.stderr)
        return 1
    print("call-depth self-check ok: 3-hop pass, 5-hop reject, direct and "
          "mutual recursion reject, comments/strings/macros/control noise ignored")
    errors, functions, entries, max_depth = scan(args.root.resolve())
    for error in errors:
        print(error, file=sys.stderr)
    if errors:
        return 1
    print(f"call depth ok ({functions} functions, {entries} hot-path entries, "
          f"max depth {max_depth} <= {MAX_HOPS})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
