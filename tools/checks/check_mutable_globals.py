#!/usr/bin/env python3
"""Ratchet mutable file-scope globals in owned sources and headers.

The baseline records every mutable declaration as one line per path, name and
line. The line keeps two same-named globals in one file distinct: removing one
and adding another at a different line fails. Moving a declaration to another
line also fails until --update rewrites the current set. --update accepts line
drift and removals; a new (path, name) or a higher count for one needs
--allow-raise "<reason>", which is written into the baseline header.

The scan covers .c and .h files. It counts static declarations, function-local
statics included, and non-static file-scope declarations that start at column 0
and live at brace depth 0. Function-local non-statics are indented or inside
braces, so they do not count. const objects, const pointers, extern
declarations, typedefs, prototypes and function definitions are not counted.
IAR @ placement is dropped before the declarator name is read. Anonymous
struct, union and enum objects are counted through their declarator name.
Function-pointer declarators are counted unless the pointer itself is const,
and __attribute__/__declspec clauses are stripped before parsing. Function
prototypes, including ones with function-pointer parameters or a pointer
return, are not variables and are skipped.

Owned sources are domain, application, components, targets, infra and the
unit sources that live under tests/. Test-only fixtures recorded in
tools/module_test_owners.txt are not shipped and stay out of the ratchet, so a
source cannot escape it by moving under tests/ while the module registry still
owns it as a unit source. infra/third_party, infra/soc/**/vendor and
tests/third_party are vendor trees, and build/backupfiles directories are
generated, so the scan skips them. Declarations produced by macros are expanded
from the
`#define` bodies in the scanned tree before parsing: object-like and
function-like macros, including token pasting and multi-line bodies, count at
the invocation line. Overlapping #if branches are still not parsed.
"""
from __future__ import annotations

import argparse
import re
import sys
import tempfile
from datetime import date
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
BASELINE = ROOT / "tools" / "mutable_globals_baseline.txt"
FROZEN = ROOT / "tools" / "mutable_globals_frozen.txt"
EXCEPTIONS = ROOT / "tools" / "mutable_globals_exceptions.txt"
BASES = ("domains", "components", "targets", "infra", "tests")
SKIP_DIRS = {"build", "backupfiles", ".git", "__pycache__"}
VENDOR = {("infra", "third_party"), ("tests", "third_party")}
COMMENTS = re.compile(r"/\*.*?\*/|//[^\n]*", re.DOTALL)
STATIC = re.compile(r"^[ \t]*static\b", re.MULTILINE)
DEFINE = re.compile(
    r"^\s*#\s*define\s+(?P<name>[A-Za-z_]\w*)"
    r"(?:\((?P<args>[^)]*)\))?\s+(?P<body>.*)$")
IDENT = re.compile(r"[A-Za-z_]\w*")
FUNCTION_POINTER = re.compile(r"\(\s*\*(?P<const>const\s+)?(?P<name>[A-Za-z_]\w*)")
ATTRIBUTE = re.compile(r"__attribute__|__declspec|\b_Alignas\b")
AGGREGATE_KEYWORD = re.compile(r"\b(?:struct|union|enum)\b")
QUALIFIERS = {"const", "volatile", "static", "inline", "struct", "union",
              "enum", "register", "extern"}
STATEMENT_KEYWORDS = {"return", "goto", "if", "else", "while", "for",
                      "switch", "case", "default", "do", "break", "continue",
                      "sizeof", "asm", "__asm", "typedef"}

SELF_CHECK = (
    # static declarations, including function-local statics
    ("static int count;", [("count", 1)]),
    ("static uint8_t buffer[16];", [("buffer", 1)]),
    ("static const int *bound;", [("bound", 1)]),
    ("static int *const fixed = &value;", []),
    ("static const int limit = 3;", []),
    ("static const uint8_t table[2] = {1, 2};", []),
    ("static int helper(void) { return 0; }", []),
    ("    static int local;", [("local", 1)]),
    ("static int first, *second;", [("first", 1), ("second", 1)]),
    # anonymous aggregates: the brace body hides the type, so the single
    # declarator name is the first fragment's last identifier
    ("static struct { int x; } state;", [("state", 1)]),
    ("static union { int x; uint8_t b[4]; } *shared;", [("shared", 1)]),
    ("static enum { A, B } mode;", [("mode", 1)]),
    ("static struct { int x; } first, *second;",
     [("first", 1), ("second", 1)]),
    ("static const struct { int x; } fixed = {0};", []),
    ("static struct { int x; } *const pinned = 0;", []),
    ("struct { int x; } value;", [("value", 1)]),
    ("void run(void) {\n    static struct { int x; } local;\n}",
     [("local", 2)]),
    ("static struct named { int x; } tagged;", [("tagged", 1)]),
    # function pointers and attribute clauses
    ("static void (*handler)(void);", [("handler", 1)]),
    ("static void (*const handler)(void);", []),
    ("static int (*handlers[2])(void);", [("handlers", 1)]),
    ("int filter(int (*callback)(void *), void *ctx);", []),
    ("uint32_t (*get_ptr(void *instance))[2];", []),
    ("static int x = f(1);", [("x", 1)]),
    ("static int aligned_buf[4] __attribute__((aligned(4)));",
     [("aligned_buf", 1)]),
    ("static struct { int x; } state __attribute__((aligned(4)));",
     [("state", 1)]),
    ("static struct __attribute__((packed)) { int x; } packed;",
     [("packed", 1)]),
    # R2: a parenthesized array dimension and C11 _Alignas are part of the
    # declarator, not a prototype; misreading them silently exempted globals.
    ("static uint8_t s_buf[sizeof(int)];", [("s_buf", 1)]),
    ("static uint8_t s_stack[STACK_SIZE(512)];", [("s_stack", 1)]),
    ("static _Alignas(16) int s_aligned;", [("s_aligned", 1)]),
    ("int foo(int x);", []),
    ("int (*bar(int))(void);", []),
    # two same-named statics in one file stay distinct
    ("void a(void) {\n    static int state;\n}\n"
     "void b(void) {\n    static int state;\n}",
     [("state", 2), ("state", 5)]),
    # non-static file-scope globals
    ("uint8_t *p;", [("p", 1)]),
    ("unsigned char table[4];", [("table", 1)]),
    ("struct foo value;", [("value", 1)]),
    ("__root __no_init volatile uint32_t AppRun @ 0x20000000;",
     [("AppRun", 1)]),
    ("const int limit = 3;", []),
    ("extern int shared;", []),
    ("int helper(void);", []),
    ("int helper(void) { return 0; }", []),
    ("void run(void) {\n    int local;\n}", []),
    ("void run(void) {\nint unindented;\n}", []),
    # macros expanding to file-scope declarations
    ("#define HOLD static int counter\nHOLD;", [("counter", 2)]),
    ("#define DECL(name) static uint8_t name[4]\nDECL(buffer);",
     [("buffer", 2)]),
    ("#define DECL(name) static int *name\nDECL(cursor);", [("cursor", 2)]),
    ("#define PIN static int *const\nPIN fixed;", []),
    ("#define PASTE(a, b) static int a##b\nPASTE(shared, _count);",
     [("shared_count", 2)]),
    ("#define HOLD \\\n    static int counter\nHOLD;", [("counter", 3)]),
)


def strip_comments(text: str) -> str:
    return COMMENTS.sub(lambda match: "\n" * match.group(0).count("\n"), text)


def join_continuations(text: str) -> str:
    return re.sub(r"\\\n", " ", text)


def collect_macros(text: str) -> dict[str, tuple[list[str] | None, str]]:
    macros: dict[str, tuple[list[str] | None, str]] = {}
    for line in join_continuations(strip_comments(text)).splitlines():
        match = DEFINE.match(line)
        if match is None:
            continue
        name, arglist, body = match.group("name"), match.group("args"), match.group("body")
        params = None
        if arglist is not None:
            params = [param.strip() for param in arglist.split(",") if param.strip()]
        macros[name] = (params, body.strip())
    return macros


def matching_paren(text: str, start: int) -> int | None:
    depth = 0
    for position in range(start, len(text)):
        if text[position] == "(":
            depth += 1
        elif text[position] == ")":
            depth -= 1
            if depth == 0:
                return position
    return None


def split_args(text: str) -> list[str]:
    parts: list[str] = []
    depth = 0
    current: list[str] = []
    for char in text:
        if char in "([{":
            depth += 1
        elif char in ")]}":
            depth = max(0, depth - 1)
        if char == "," and depth == 0:
            parts.append("".join(current).strip())
            current = []
        else:
            current.append(char)
    if current or parts:
        parts.append("".join(current).strip())
    return parts


def expand(text: str, macros: dict[str, tuple[list[str] | None, str]],
           active: frozenset[str] = frozenset(), depth: int = 0) -> str:
    if depth > 8:
        return text
    for _ in range(64):
        for match in IDENT.finditer(text):
            name = match.group(0)
            if name not in macros or name in active:
                continue
            params, body = macros[name]
            if body.startswith("#") and not body.startswith("##"):
                continue
            if params is None:
                replacement = expand(body, macros, active | {name}, depth + 1)
                text = text[:match.start()] + replacement + text[match.end():]
                break
            position = match.end()
            while position < len(text) and text[position].isspace():
                position += 1
            if position >= len(text) or text[position] != "(":
                continue
            end = matching_paren(text, position)
            if end is None:
                continue
            args = [expand(arg, macros, active | {name}, depth + 1)
                    for arg in split_args(text[position + 1:end])]
            if len(args) != len(params):
                continue
            replacement = body
            for param, arg in zip(params, args):
                replacement = re.sub(rf"\b{re.escape(param)}\b", arg, replacement)
            replacement = re.sub(r"\s*##\s*", "", replacement)
            replacement = expand(replacement, macros, active | {name}, depth + 1)
            text = text[:match.start()] + replacement + text[end + 1:]
            break
        else:
            return text
    return text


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


def strip_attributes(stmt: str) -> str:
    """Drop __attribute__/__declspec clauses, which may contain parentheses."""
    out = []
    position = 0
    while True:
        match = ATTRIBUTE.search(stmt, position)
        if match is None:
            out.append(stmt[position:])
            return "".join(out)
        out.append(stmt[position:match.start()])
        start = match.end()
        while start < len(stmt) and stmt[start].isspace():
            start += 1
        if start >= len(stmt) or stmt[start] != "(":
            position = match.end()
            continue
        depth = 0
        end = start
        for index in range(start, len(stmt)):
            if stmt[index] == "(":
                depth += 1
            elif stmt[index] == ")":
                depth -= 1
                if depth == 0:
                    end = index + 1
                    break
        out.append(" " + "\n" * stmt[match.start():end].count("\n"))
        position = end


def strip_brackets(stmt: str) -> str:
    """Drop balanced [...] array dimensions, which may contain parentheses
    (e.g. s_buf[sizeof(foo)]), so a dimension cannot look like a prototype."""
    out = []
    depth = 0
    for char in stmt:
        if char == "[":
            depth += 1
        elif char == "]":
            depth = max(0, depth - 1)
        elif depth == 0:
            out.append(char)
    return "".join(out)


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


def anonymous_aggregate(stmt: str) -> bool:
    """True when the declaration's first aggregate keyword is followed by the
    brace body, so the single declarator name is the declaration's last
    identifier. Nested anonymous members in a named tag do not count."""
    match = AGGREGATE_KEYWORD.search(stmt)
    if match is None:
        return False
    return stmt[match.end():].lstrip().startswith("{")


def is_prototype(stmt: str) -> bool:
    """True for a function prototype, including one returning a pointer."""
    head = strip_brackets(strip_braces(stmt)).split("=", 1)[0]
    match = re.search(r"\(", head)
    if match is None:
        return False
    if head[match.end():].lstrip().startswith("*"):
        pointer = FUNCTION_POINTER.search(head)
        return bool(pointer is not None
                    and head[pointer.end():].lstrip().startswith("("))
    before = head[:match.start()].rstrip()
    return bool(before and (before[-1].isalnum() or before[-1] == "_"))


def declared(stmt: str) -> list[tuple[str, str]]:
    """Classify every declarator in a declaration as a mutable pointer,
    array, or object."""
    found: list[tuple[str, str]] = []
    stmt = strip_attributes(stmt)
    if is_prototype(stmt):
        return found
    anonymous = anonymous_aggregate(stmt)
    base_const = False
    for index, fragment in enumerate(fragments(strip_braces(stmt))):
        decl = fragment.split("@", 1)[0].split("=", 1)[0]
        pointer = FUNCTION_POINTER.search(decl)
        if pointer is not None:
            if pointer.group("const") is None:
                found.append(("pointer", pointer.group("name")))
            if index == 0:
                base_const = "const" in decl[:pointer.start()].split()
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
        if "(" in flat:
            continue
        tokens = IDENT.findall(flat)
        if any(token in STATEMENT_KEYWORDS for token in tokens):
            continue
        names = [token for token in tokens if token not in QUALIFIERS]
        if not names or (index == 0 and len(names) < 2 and not anonymous):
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


def mask_defines(text: str) -> str:
    """Blank macro definitions, keeping line numbers, so a body line is not
    mistaken for a declaration where it is written."""
    out: list[str] = []
    in_define = False
    for line in text.splitlines(keepends=True):
        stripped = line.rstrip("\n")
        if in_define or re.match(r"\s*#\s*define\b", line):
            out.append("\n" if line.endswith("\n") else "")
            in_define = stripped.endswith("\\")
            continue
        out.append(line)
    return "".join(out)


def mutable(text: str,
            macros: dict[str, tuple[list[str] | None, str]] | None = None
            ) -> list[tuple[str, str, int]]:
    text = strip_comments(text)
    if macros is None:
        macros = collect_macros(text)
    text = strip_attributes(mask_defines(text))
    found: list[tuple[str, str, int]] = []
    for match in STATIC.finditer(text):
        stmt = statement(text, match.start())
        if stmt is not None:
            line = text.count("\n", 0, match.start()) + 1
            found.extend((kind, name, line) for kind, name in declared(stmt))
    for offset in depth_zero_lines(text):
        if not text[offset].isalpha() and text[offset] != "_":
            continue
        first = IDENT.match(text, offset)
        if first is not None and first.group(0) in macros:
            stmt = statement(text, offset)
            if stmt is None:
                newline = text.find("\n", offset)
                invocation = text[offset:newline if newline >= 0 else len(text)]
            else:
                invocation = stmt
            expanded = expand(invocation, macros)
            if expanded.strip() != invocation.strip():
                line = text.count("\n", 0, offset) + 1
                for segment in expanded.split(";"):
                    if segment.strip():
                        found.extend(
                            (kind, name, line)
                            for kind, name in declared(segment))
                continue
        stmt = statement(text, offset)
        if stmt is None or re.match(r"\s*(static|extern|typedef)\b", stmt):
            continue
        line = text.count("\n", 0, offset) + 1
        found.extend((kind, name, line) for kind, name in declared(stmt))
    return found


def test_owned(root: Path) -> set[str]:
    """Paths the module registry declares as test-only fixtures.

    A test file that is also a unit source stays in the ratchet; only the
    registry's test-only entries are exempt.
    """
    path = root / "tools" / "module_test_owners.txt"
    if not path.is_file():
        return set()
    owned: set[str] = set()
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        fields = line.split("|")
        if len(fields) >= 2 and fields[1].strip():
            owned.add(fields[1].strip())
    return owned


def scanned(root: Path) -> list[tuple[str, Path]]:
    files: list[tuple[str, Path]] = []
    test_only = test_owned(root)
    for base in BASES:
        if not (root / base).is_dir():
            continue
        for path in sorted((root / base).rglob("*")):
            if path.suffix not in (".c", ".h"):
                continue
            rel = path.relative_to(root)
            if any(rel.parts[:len(prefix)] == prefix for prefix in VENDOR):
                continue
            if any(part in SKIP_DIRS for part in rel.parts):
                continue
            if rel.parts[:2] == ("infra", "soc") and "vendor" in rel.parts:
                continue
            if "tests" in rel.parts and rel.as_posix() in test_only:
                continue
            files.append((rel.as_posix(), path))
    return files


def names(root: Path = ROOT) -> dict[str, set[tuple[str, int]]]:
    files = scanned(root)
    macros: dict[str, tuple[list[str] | None, str]] = {}
    for _rel, path in files:
        for name, macro in collect_macros(
                path.read_text(encoding="utf-8", errors="replace")).items():
            macros.setdefault(name, macro)
    found: dict[str, set[tuple[str, int]]] = {}
    for rel, path in files:
        text = path.read_text(encoding="utf-8", errors="replace")
        merged = dict(macros)
        merged.update(collect_macros(text))
        entries = {(name, line) for _, name, line in mutable(text, merged)}
        if entries:
            found[rel] = entries
    return found


def parse(lines: list[str]) -> dict[str, set[tuple[str, int]]]:
    baseline: dict[str, set[tuple[str, int]]] = {}
    for line in lines:
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        path, name, number = line.rsplit(None, 2)
        baseline.setdefault(path, set()).add((name, int(number)))
    return baseline


def load(path: Path = BASELINE) -> dict[str, set[tuple[str, int]]]:
    return parse(path.read_text(encoding="utf-8").splitlines())


def render(current: dict[str, set[tuple[str, int]]],
           reason: str | None = None) -> str:
    header = "# path name line"
    if reason:
        header += f" (--allow-raise: {reason})"
    lines = [header]
    for path in sorted(current):
        for name, line in sorted(current[path],
                                 key=lambda item: (item[1], item[0])):
            lines.append(f"{path} {name} {line}")
    return "\n".join(lines) + "\n"


def update(current: dict[str, set[tuple[str, int]]],
           baseline: dict[str, set[tuple[str, int]]],
           reason: str | None) -> tuple[str | None, list[str]]:
    """Rewrite the baseline; a higher per-name count needs a reason.

    Line drift for the same path and name is allowed without one.
    """
    rejected = []
    current_counts = counts(current)
    baseline_counts = counts(baseline)
    for (path, name), number in sorted(current_counts.items()):
        allowed = baseline_counts.get((path, name), 0)
        if number > allowed:
            rejected.append(f"{path}: {name!r} {allowed} -> {number}")
    if rejected and reason is None:
        return None, rejected
    return render(current, reason), []


def summary(current: dict[str, set[tuple[str, int]]]) -> str:
    total = sum(len(found) for found in current.values())
    headers = sum(len(found) for path, found in current.items()
                  if path.endswith(".h"))
    return f"{total} entries in {len(current)} files, {headers} in headers"


def diff(baseline: dict[str, set[tuple[str, int]]],
         current: dict[str, set[tuple[str, int]]]) -> list[str]:
    failures = []
    for path in sorted(current):
        for name, line in sorted(current[path] - baseline.get(path, set()),
                                 key=lambda item: (item[1], item[0])):
            failures.append(f"{path}:{line}: new mutable global {name!r} "
                            "is not in the baseline")
    for path in sorted(baseline):
        for name, line in sorted(baseline[path] - current.get(path, set()),
                                 key=lambda item: (item[1], item[0])):
            failures.append(f"{path}:{line}: baseline entry {name!r} is stale")
    return failures


def counts(baseline: dict[str, set[tuple[str, int]]]) -> dict[tuple[str, str], int]:
    result: dict[tuple[str, str], int] = {}
    for path, entries in baseline.items():
        for name, _line in entries:
            key = (path, name)
            result[key] = result.get(key, 0) + 1
    return result


def load_frozen() -> dict[tuple[str, str], int]:
    frozen: dict[tuple[str, str], int] = {}
    for line in FROZEN.read_text(encoding="utf-8").splitlines():
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        path, name, count = line.rsplit(None, 2)
        frozen[(path, name)] = int(count)
    return frozen


def load_exceptions() -> tuple[dict[tuple[str, str], int], list[str]]:
    exceptions: dict[tuple[str, str], int] = {}
    errors: list[str] = []
    lines = EXCEPTIONS.read_text(encoding="utf-8").splitlines()
    for number, line in enumerate(lines, start=1):
        if not line.strip() or line.lstrip().startswith("#"):
            continue
        fields = line.split("\t")
        if len(fields) != 5:
            errors.append(
                f"tools/mutable_globals_exceptions.txt:{number}: expected "
                "5 tab-separated fields")
            continue
        path, name, reason, expiry, approved = (field.strip()
                                                for field in fields)
        if not reason or not approved:
            errors.append(
                f"tools/mutable_globals_exceptions.txt:{number}: reason and "
                "approved are required")
            continue
        try:
            deadline = date.fromisoformat(expiry)
        except ValueError:
            errors.append(
                f"tools/mutable_globals_exceptions.txt:{number}: expiry must "
                "be YYYY-MM-DD")
            continue
        if deadline < date.today():
            errors.append(
                f"tools/mutable_globals_exceptions.txt:{number}: exception "
                f"expired on {expiry}")
            continue
        key = (path, name)
        exceptions[key] = exceptions.get(key, 0) + 1
    return exceptions, errors


def growth_check(baseline: dict[str, set[tuple[str, int]]],
                 frozen: dict[tuple[str, str], int],
                 exceptions: dict[tuple[str, str], int]) -> list[str]:
    failures = []
    current = counts(baseline)
    for (path, name), count in sorted(current.items()):
        allowed = frozen.get((path, name), 0) + exceptions.get((path, name), 0)
        if count > allowed:
            failures.append(
                f"{path}: {name!r} has {count} mutable globals; the frozen "
                f"set plus exceptions allow {allowed}. Add a reason, expiry "
                "and approval to tools/mutable_globals_exceptions.txt, or "
                "remove the global")
    for (path, name), count in sorted(exceptions.items()):
        grown = current.get((path, name), 0) - frozen.get((path, name), 0)
        if grown <= 0:
            failures.append(
                f"{path}: exception for {name!r} is stale: no growth beyond "
                "the frozen set")
        elif count > grown:
            failures.append(
                f"{path}: {count - grown} exception line(s) for {name!r} are "
                "unused")
    return failures


def tree_check() -> bool:
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        (root / "domains").mkdir()
        (root / "domains" / "state.h").write_text(
            "static int counter;\n"
            "static uint8_t buffer[8];\n"
            "static int *cursor;\n"
            "static const int limit = 3;\n"
            "extern int shared;\n"
            "int helper(void);\n"
            "static inline int read(void) { return 0; }\n"
            "#define SHARED_STATE static int shared_state\n",
            encoding="utf-8")
        (root / "domains" / "state.c").write_text(
            "#define LOCAL_STATE static int local_state\n"
            "LOCAL_STATE;\n"
            "SHARED_STATE;\n", encoding="utf-8")
        (root / "tests").mkdir()
        (root / "tests" / "test_state.c").write_text(
            "static int test_state;\n", encoding="utf-8")
        (root / "tests" / "test_owned.c").write_text(
            "static int test_owner_state;\n", encoding="utf-8")
        (root / "tools").mkdir()
        (root / "tools" / "module_test_owners.txt").write_text(
            "nd-core|tests/test_owned.c\n", encoding="utf-8")
        (root / "infra" / "third_party").mkdir(parents=True)
        (root / "infra" / "third_party" / "vendor.h").write_text(
            "static int vendor_state;\n", encoding="utf-8")
        expected = {
            "domains/state.h": {("counter", 1), ("buffer", 2), ("cursor", 3)},
            "domains/state.c": {("local_state", 2), ("shared_state", 3)},
            "tests/test_state.c": {("test_state", 1)},
        }
        got = names(root)
        if got != expected:
            print(f"mutable globals self-check failed: scan counted {got}, "
                  f"expected {expected}")
            return False
    return True


def self_check() -> bool:
    for text, expected in SELF_CHECK:
        got = [(name, line) for _, name, line in mutable(text)]
        if got != expected:
            print(f"mutable globals self-check failed: {text!r} counted "
                  f"{got}, expected {expected}")
            return False
    probes = (
        ("two same-named globals on different lines pass",
         {"f.c": {("dup", 3), ("dup", 9)}},
         {"f.c": {("dup", 3), ("dup", 9)}}, 0),
        ("removing one same-named global and adding another at a different "
         "line fails",
         {"f.c": {("dup", 3), ("dup", 9)}},
         {"f.c": {("dup", 3), ("dup", 12)}}, 2),
        ("a removed name is stale",
         {"f.c": {("a", 1), ("b", 2)}}, {"f.c": {("a", 1)}}, 1),
        ("a moved line is stale",
         {"f.c": {("g", 3)}}, {"f.c": {("g", 4)}}, 2),
    )
    for label, baseline, current, expected in probes:
        failures = diff(baseline, current)
        if len(failures) != expected:
            print(f"mutable globals self-check failed: {label}, got "
                  f"{failures}, expected {expected} failures")
            return False
    current = {"f.c": {("dup", 3), ("dup", 9)}, "g.h": {("state", 1)}}
    with tempfile.TemporaryDirectory() as temporary:
        baseline = Path(temporary) / "baseline.txt"
        baseline.write_text(render(current), encoding="utf-8")
        if diff(load(baseline), current):
            print("mutable globals self-check failed: --update output does "
                  "not clear")
            return False
    baseline_entries = {"f.c": {("a", 1)}}
    text, rejected = update({"f.c": {("a", 1), ("b", 2)}},
                            baseline_entries, None)
    if text is not None or len(rejected) != 1 or "'b'" not in rejected[0]:
        print(f"mutable globals self-check failed: silent raise not rejected "
              f"({text!r}, {rejected})")
        return False
    text, rejected = update({"f.c": {("a", 1), ("b", 2)}},
                            baseline_entries, "self-check")
    if rejected or text is None or "--allow-raise: self-check" not in text:
        print("mutable globals self-check failed: reasoned raise not written")
        return False
    text, rejected = update({"f.c": {("a", 7)}}, baseline_entries, None)
    if rejected or text is None:
        print("mutable globals self-check failed: line drift rejected")
        return False
    return tree_check()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--update", action="store_true")
    parser.add_argument("--allow-raise", metavar="REASON")
    parser.add_argument("--self-check", action="store_true")
    args = parser.parse_args()
    if args.allow_raise is not None and not args.update:
        parser.error("--allow-raise requires --update")

    if not self_check():
        return 1
    if args.self_check:
        return 0

    current = names()
    if args.update:
        reason = args.allow_raise.strip() if args.allow_raise is not None else None
        if reason == "":
            print("--allow-raise needs a non-empty reason", file=sys.stderr)
            return 1
        text, rejected = update(current, load(), reason)
        if rejected:
            for item in rejected:
                print(f"refusing to raise the baseline: {item}",
                      file=sys.stderr)
            print("baseline not written; rerun with --update --allow-raise "
                  "\"<reason>\"", file=sys.stderr)
            return 1
        BASELINE.write_text(text, encoding="utf-8")
        print(f"mutable globals baseline updated: {summary(current)}")
        return 0

    baseline = load()
    failures = diff(baseline, current)
    if not failures:
        try:
            frozen = load_frozen()
            exceptions, errors = load_exceptions()
        except OSError as error:
            print(f"mutable globals: cannot read the frozen set or "
                  f"exceptions: {error}")
            return 1
        failures = errors + growth_check(baseline, frozen, exceptions)
    for failure in failures:
        print(failure)
    if failures:
        return 1
    print(f"mutable globals ok ({summary(current)})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
