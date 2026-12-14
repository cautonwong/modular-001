#!/usr/bin/env python3
"""Extract the stategrid 698 parameter arrays into `kind: parameter_table` YAML.

`nd698_core.c` keeps two hand-written `parameter_item_t` arrays.  Their
`(paramerer_index, same, len, data)` rows are consumed by
`supply_parameter_info` / `supply_parameter_1_info`, which walk the array and
accumulate the storage address, and by the two `para_init` loops.

The extracted YAML must reproduce the lookup tuple exactly for every 16-bit id.
`hx schema` builds the returned tuple from the declared row, and the `compact`
layout matches this table exactly: `count` ids per row, `len` bytes per id,
`addr` as the prefix sum of `count*len + 2`, returned `size = count*len + 2`,
returned `offset = (id - first) * len`, returned `return_code = 1`. One source
row therefore produces one schema entry; nothing is expanded per id.

The generator is deliberately loud: any row it cannot split, resolve or place
without overlapping another id is a hard error, never a skipped row.
"""
from __future__ import annotations

import argparse
import ast
import collections
import os
import re
import subprocess
import sys
import tempfile
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DEFAULT_SOURCE = ROOT / "targets/metering/stategrid_single/protocol698/nd698_core.c"
DEFAULT_OUT = ROOT / "tools/generators/parameter_tables"

COMMENTS = re.compile(r"/\*.*?\*/|//[^\n]*", re.DOTALL)
DEFINE = re.compile(
    r"^[ \t]*#[ \t]*define[ \t]+([A-Za-z_]\w*)[ \t]+([^\n]+)$", re.MULTILINE
)
ENUM = re.compile(r"\benum\b[^{;]*\{(.*?)\}", re.DOTALL)
INT = re.compile(r"^(?:0[xX][0-9a-fA-F]+|\d+)[uUlL]*$")
IDENT = re.compile(r"^[A-Za-z_]\w*$")
CAST = re.compile(
    r"\(\s*(?:uint\d+_t|int\d+_t|uintptr_t|intptr_t|int|unsigned|long|short|char)\s*\)"
)
SIZEOF = re.compile(r"^sizeof\s*\(\s*(?:struct|union)\s+([A-Za-z_]\w*)\s*\)$")
STRUCT = re.compile(r"\b(?:struct|union)\s+([A-Za-z_]\w*)\s*\{")
DIRECTIVE = re.compile(r"^[ \t]*#[ \t]*(\w+)(.*)$")

BINARY = {
    ast.Add: lambda a, b: a + b,
    ast.Sub: lambda a, b: a - b,
    ast.Mult: lambda a, b: a * b,
    ast.FloorDiv: lambda a, b: a // b,
    ast.Mod: lambda a, b: a % b,
    ast.LShift: lambda a, b: a << b,
    ast.RShift: lambda a, b: a >> b,
    ast.BitAnd: lambda a, b: a & b,
    ast.BitOr: lambda a, b: a | b,
    ast.BitXor: lambda a, b: a ^ b,
}
UNARY = {ast.USub: lambda a: -a, ast.UAdd: lambda a: a, ast.Invert: lambda a: ~a}

# `para_init` copies these id ranges directly; every other default follows the
# length-prefixed rule (`p_data[0]` bytes from `p_data + 1`).  Keep the names in
# sync with nd698_core.c, not with the table rows.
DIRECT_RANGES = (
    ("MinuteFreeze_oad", "ZeroLineErrS_seq"),
    ("__INITFLAG2_Start", "__INITFLAG2_End"),
)
# Rows inside a direct-copy range whose factory default is a length-prefixed
# list (the first byte is the entry count) must use the prefix/repeat rule:
# copying `row->len` bytes from the short blob would read past it. The five
# 3320 report lists share `init_Report3320_empty[] = { 1, 0x00 }`, so their
# default writes one count byte and para_init stamps a valid checksum.
PREFIX_DEFAULT_IDS = ((1521, 1525),)
FULL_DOMAIN = (0, 0xFFFF)


class ParameterTableError(Exception):
    """A source row could not be represented exactly."""


@dataclass(frozen=True)
class Row:
    """One source row, expanded to one entry per covered id."""

    index: int
    same: int
    length: int
    addr: int
    data: str | None
    source_line: int

    @property
    def ids(self) -> range:
        return range(self.index, self.index + self.same)


def strip_comments(text: str) -> str:
    return COMMENTS.sub(lambda match: "\n" * match.group(0).count("\n"), text)


class Symbols:
    """Integer defines, enum members and `sizeof(struct ...)` from C headers."""

    def __init__(self, root: Path, cc: str, nm: str) -> None:
        self.root = root
        self.cc = cc
        self.nm = nm
        self.values: dict[str, list[tuple[str, str | None]]] = collections.defaultdict(list)
        self.struct_header: dict[str, str] = {}
        self._sizeof_cache: dict[str, int] = {}

    def load(self) -> None:
        for path in self._headers():
            relative = path.relative_to(self.root).as_posix()
            text = strip_comments(path.read_text(encoding="utf-8", errors="replace"))
            for match in DEFINE.finditer(text):
                name, value = match.group(1), match.group(2).strip()
                self.values[name].append((relative, value or None))
            for match in ENUM.finditer(text):
                previous = None
                for entry in match.group(1).split(","):
                    name, has_value, value = entry.strip().partition("=")
                    name = name.strip()
                    if not IDENT.match(name):
                        continue
                    if has_value:
                        self.values[name].append((relative, value.strip()))
                    elif previous is not None:
                        self.values[name].append((relative, f"{previous} + 1"))
                    previous = name
            for match in STRUCT.finditer(text):
                self.struct_header.setdefault(match.group(1), relative)
        if not self.values:
            raise ParameterTableError(f"no C symbols found under {self.root}")

    def _headers(self) -> list[Path]:
        try:
            output = subprocess.run(
                ["git", "-C", str(self.root), "ls-files", "--", "*.h"],
                check=True, capture_output=True, text=True,
            ).stdout
            paths = [self.root / line for line in output.splitlines() if line]
            if paths:
                return sorted(paths)
        except (OSError, subprocess.CalledProcessError):
            pass
        paths = []
        for folder, dirs, files in os.walk(self.root):
            dirs[:] = sorted(name for name in dirs
                             if name not in {".git", "build", "third_party"})
            paths.extend(Path(folder) / name for name in sorted(files)
                         if name.endswith(".h"))
        return paths

    def defined(self, name: str) -> bool:
        return name in self.values

    def resolve(self, expression: str, seen: tuple[str, ...] = ()) -> int | None:
        expression = self._clean(expression)
        if not expression:
            return None
        if INT.match(expression):
            return int(expression, 0)
        sizeof = SIZEOF.match(expression)
        if sizeof:
            return self._sizeof(sizeof.group(1))
        if IDENT.match(expression):
            if expression in seen:
                return None
            options = self.values.get(expression)
            if not options:
                return None
            resolved = {self.resolve(value, seen + (expression,))
                        for _path, value in options}
            resolved.discard(None)
            return resolved.pop() if len(resolved) == 1 else None
        try:
            tree = ast.parse(expression, mode="eval").body
        except SyntaxError:
            return None
        return self._eval(tree, seen)

    def _eval(self, node: ast.AST, seen: tuple[str, ...]) -> int | None:
        if isinstance(node, ast.Constant) and isinstance(node.value, int):
            return int(node.value)
        if isinstance(node, ast.Name):
            return self.resolve(node.id, seen)
        if isinstance(node, ast.BinOp) and type(node.op) in BINARY:
            left = self._eval(node.left, seen)
            right = self._eval(node.right, seen)
            if left is None or right is None:
                return None
            try:
                return BINARY[type(node.op)](left, right)
            except (ArithmeticError, ValueError):
                return None
        if isinstance(node, ast.UnaryOp) and type(node.op) in UNARY:
            value = self._eval(node.operand, seen)
            return None if value is None else UNARY[type(node.op)](value)
        return None

    @staticmethod
    def _clean(expression: str) -> str:
        expression = re.sub(r"/\*.*?\*/", "", str(expression))
        expression = re.sub(r"//[^\n]*", "", expression)
        expression = re.sub(r"\b(0[xX][0-9a-fA-F]+|\d+)[uUlL]+\b", r"\1", expression)
        return CAST.sub("", expression).strip()

    def _sizeof(self, tag: str) -> int:
        if tag in self._sizeof_cache:
            return self._sizeof_cache[tag]
        header = self.struct_header.get(tag)
        if header is None:
            raise ParameterTableError(
                f"cannot find a header defining struct/union {tag}"
            )
        with tempfile.TemporaryDirectory() as temporary:
            work = Path(temporary)
            probe = work / "probe.c"
            probe.write_text(
                f'#include "{header}"\n'
                f"const char nd_probe_sizeof[sizeof(struct {tag})];\n",
                encoding="utf-8",
            )
            obj = work / "probe.o"
            command = [self.cc, "-std=c11", "-mcpu=cortex-m0", "-mthumb",
                       "-ffreestanding", "-I", str(self.root), "-c", str(probe),
                       "-o", str(obj)]
            result = subprocess.run(command, capture_output=True, text=True)
            if result.returncode != 0:
                raise ParameterTableError(
                    f"cannot size struct {tag} through {header}: "
                    f"{result.stderr.strip()}"
                )
            symbols = subprocess.run([self.nm, "-S", str(obj)],
                                     capture_output=True, text=True, check=True).stdout
            for line in symbols.splitlines():
                parts = line.split()
                if len(parts) >= 4 and parts[-1] == "nd_probe_sizeof":
                    self._sizeof_cache[tag] = int(parts[1], 16)
                    return self._sizeof_cache[tag]
        raise ParameterTableError(f"sizeof probe for {tag} produced no symbol")


def array_body(text: str, name: str) -> tuple[str, int]:
    match = re.search(r"\b" + re.escape(name) + r"\s*\[\s*\]\s*=\s*\{", text)
    if match is None:
        raise ParameterTableError(f"array {name}[] not found in the source")
    start = match.end() - 1
    depth = 0
    for position in range(start, len(text)):
        if text[position] == "{":
            depth += 1
        elif text[position] == "}":
            depth -= 1
            if depth == 0:
                line = text.count("\n", 0, match.start()) + 1
                return text[start + 1:position], line
    raise ParameterTableError(f"array {name}[] has no closing brace")


def active_lines(body: str, symbols: Symbols, table: str) -> list[tuple[int, str]]:
    """Evaluate the #if/#ifdef/#ifndef guards inside one table body."""
    active = True
    stack: list[tuple[bool, bool]] = []
    kept: list[tuple[int, str]] = []
    for number, line in enumerate(body.splitlines(), 1):
        directive = DIRECTIVE.match(line)
        if directive is None:
            if active and line.strip():
                kept.append((number, line))
            continue
        keyword, rest = directive.group(1), directive.group(2).strip()
        if keyword in {"if", "ifdef", "ifndef"}:
            parent = active
            if keyword == "ifdef":
                condition = symbols.defined(rest)
            elif keyword == "ifndef":
                condition = not symbols.defined(rest)
            else:
                condition = _condition(rest, symbols, table, number)
            stack.append((parent, condition))
            active = parent and condition
        elif keyword == "elif":
            if not stack:
                raise ParameterTableError(f"{table}: #elif without #if at body line {number}")
            parent, taken = stack.pop()
            condition = _condition(rest, symbols, table, number)
            stack.append((parent, taken or condition))
            active = parent and not taken and condition
        elif keyword == "else":
            if not stack:
                raise ParameterTableError(f"{table}: #else without #if at body line {number}")
            parent, taken = stack.pop()
            stack.append((parent, True))
            active = parent and not taken
        elif keyword == "endif":
            if not stack:
                raise ParameterTableError(f"{table}: #endif without #if at body line {number}")
            parent, _condition_value = stack.pop()
            active = parent
        else:
            raise ParameterTableError(
                f"{table}: unsupported #{keyword} inside the table at body line {number}"
            )
    if stack:
        raise ParameterTableError(f"{table}: unterminated #if in the table body")
    return kept


def _condition(text: str, symbols: Symbols, table: str, line: int) -> bool:
    text = re.sub(
        r"defined\s*\(\s*([A-Za-z_]\w*)\s*\)",
        lambda match: "1" if symbols.defined(match.group(1)) else "0",
        text,
    )
    text = re.sub(
        r"defined\s+([A-Za-z_]\w*)",
        lambda match: "1" if symbols.defined(match.group(1)) else "0",
        text,
    )
    value = symbols.resolve(text)
    if value is None:
        raise ParameterTableError(
            f"{table}: cannot evaluate #{text!r} at body line {line}"
        )
    return value != 0


def split_fields(row: str) -> list[str]:
    fields = []
    depth = 0
    current = []
    for char in row:
        if char in "([":
            depth += 1
        elif char in ")]":
            depth -= 1
        if char == "," and depth == 0:
            fields.append("".join(current).strip())
            current = []
        else:
            current.append(char)
    fields.append("".join(current).strip())
    return [field for field in fields if field]


def parse_rows(body: str, symbols: Symbols, table: str) -> list[Row]:
    lines = active_lines(body, symbols, table)
    text = "\n".join(line for _number, line in lines)
    starts = []
    offset = 0
    for number, line in lines:
        starts.append((offset, number))
        offset += len(line) + 1
    rows: list[Row] = []
    for match in re.finditer(r"\{([^{}]*)\}", text):
        source_line = max((number for start, number in starts if start <= match.start()),
                          default=0)
        fields = split_fields(match.group(1))
        if len(fields) == 1 and fields[0] == "0":
            raise ParameterTableError(
                f"{table}: stub row {{0}} is active at source body line {source_line}"
            )
        if len(fields) != 4:
            raise ParameterTableError(
                f"{table}: expected 4 fields, found {len(fields)}: "
                f"{match.group(0)!r} at source body line {source_line}"
            )
        index_text, same_text, length_text, data_text = fields
        index = symbols.resolve(index_text)
        same = symbols.resolve(same_text)
        length = symbols.resolve(length_text)
        for label, value, raw in (("index", index, index_text),
                                  ("same", same, same_text),
                                  ("length", length, length_text)):
            if value is None:
                raise ParameterTableError(
                    f"{table}: cannot resolve {label} {raw!r} at source body line "
                    f"{source_line}"
                )
        if not 1 <= same <= 0x10000:
            raise ParameterTableError(
                f"{table}: same={same} out of range at source body line {source_line}"
            )
        if not 1 <= length <= 0xFFFF:
            raise ParameterTableError(
                f"{table}: len={length} out of range at source body line {source_line}"
            )
        if not 0 <= index <= 0xFFFF:
            raise ParameterTableError(
                f"{table}: index={index} does not fit uint16 at source body line "
                f"{source_line}"
            )
        if index + same - 1 > 0xFFFF:
            raise ParameterTableError(
                f"{table}: ids {index}..{index + same - 1} exceed uint16 at "
                f"source body line {source_line}"
            )
        if data_text == "0":
            data = None
        elif IDENT.match(data_text) and data_text.startswith("init_"):
            data = data_text
        else:
            raise ParameterTableError(
                f"{table}: unsupported data field {data_text!r} at source body line "
                f"{source_line}"
            )
        rows.append(Row(index, same, length, 0, data, source_line))
    if not rows:
        raise ParameterTableError(f"{table}: no rows found")

    addressed: list[Row] = []
    placed: dict[int, int] = {}
    addr = 0
    for row in rows:
        addressed.append(Row(row.index, row.same, row.length, addr, row.data,
                             row.source_line))
        for identifier in row.ids:
            if identifier in placed:
                raise ParameterTableError(
                    f"{table}: id {identifier} appears twice "
                    f"({placed[identifier]} and source body line {row.source_line})"
                )
            placed[identifier] = row.source_line
        addr += row.same * row.length + 2
    return addressed


def carve_out(ranges: list[tuple[int, int]],
              gaps: tuple[tuple[int, int], ...] = PREFIX_DEFAULT_IDS,
              ) -> list[tuple[int, int]]:
    """Split inclusive id ranges around gap spans (prefix-default rows)."""
    result = []
    for first, last in ranges:
        pieces = [(first, last)]
        for gap_first, gap_last in gaps:
            split = []
            for lo, hi in pieces:
                if gap_last < lo or gap_first > hi:
                    split.append((lo, hi))
                    continue
                if lo < gap_first:
                    split.append((lo, gap_first - 1))
                if gap_last < hi:
                    split.append((gap_last + 1, hi))
            pieces = split
        result.extend(pieces)
    return result


def direct_ranges(symbols: Symbols, table: str, full: bool) -> list[tuple[int, int]]:
    if full:
        return [FULL_DOMAIN]
    ranges = []
    for start_name, end_name in DIRECT_RANGES:
        start = symbols.resolve(start_name)
        end = symbols.resolve(end_name)
        if start is None or end is None or start > end:
            raise ParameterTableError(
                f"{table}: cannot resolve direct-copy range "
                f"{start_name}..{end_name} ({start}..{end})"
            )
        ranges.append((start, end))
    return carve_out(ranges)


def render(name: str, prefix: str, legacy: str, rows: list[Row],
           ranges: list[tuple[int, int]], source: Path) -> str:
    try:
        display = source.resolve().relative_to(ROOT).as_posix()
    except ValueError:
        display = source.name
    lines = [
        "# AUTO-GENERATED by tools/generators/parameter_table.py.",
        f"# Source: {display}",
        "# Compact layout: one entry per source row. `len` is bytes per id; the",
        "# schema derives `addr` as the prefix sum of `count*len + 2`, returns that",
        "# total as `size`, and returns `(id - first) * len` as `offset`.",
        "kind: parameter_table",
        f"name: {name}",
        f"prefix: {prefix}",
        f"legacy_symbol: {legacy}",
        "layout: compact",
        "capacity: 65536",
        "init_direct:",
    ]
    for first, last in ranges:
        lines.append(f"  - {{first: {first}, last: {last}}}")
    lines.append("entries:")
    for row in rows:
        fields = [
            f"ids: {{first: {row.index}, last: {row.index + row.same - 1}}}",
            f"len: {row.length}",
        ]
        if row.data is not None:
            fields.append(f"default: {row.data}")
        lines.append("  - {" + ", ".join(fields) + "}")
    return "\n".join(lines) + "\n"


def extract(source: Path, symbols: Symbols) -> list[tuple[Path, str]]:
    text = strip_comments(source.read_text(encoding="utf-8", errors="replace"))
    outputs = []
    for table, name, prefix, legacy, full in (
        ("parameter_item", "stategrid_parameter_item", "sg_parameter",
         "gen_parameter_item", False),
        ("parameter_item_1", "stategrid_parameter_item_1", "sg_parameter_1",
         "gen_parameter_item_1", True),
    ):
        body, _line = array_body(text, table)
        rows = parse_rows(body, symbols, table)
        ranges = direct_ranges(symbols, table, full)
        outputs.append((
            Path(f"{name}.yaml"),
            render(name, prefix, legacy, rows, ranges, source),
        ))
    return outputs


def self_check() -> bool:
    with tempfile.TemporaryDirectory() as temporary:
        root = Path(temporary)
        (root / "inc").mkdir()
        (root / "src").mkdir()
        (root / "inc/values.h").write_text(
            "#define BASE 100\n"
            "#define COUNT 2\n"
            "#define BYTES (3 + 1)\n"
            "enum ids { A = BASE, B, C = 300 };\n"
            "#define MinuteFreeze_oad 300\n"
            "#define ZeroLineErrS_seq 466\n"
            "#define __INITFLAG2_Start 1400\n"
            "#define __INITFLAG2_End 1999\n"
            "struct tiny_t { unsigned short a; unsigned short b; };\n",
            encoding="utf-8",
        )
        good = root / "src/good.c"
        good.write_text(
            "typedef struct { unsigned short i, n, l; const unsigned char *d; } parameter_item_t;\n"
            "const parameter_item_t parameter_item[] = {\n"
            "#ifndef WIN32\n"
            "{ A, COUNT, BYTES, init_A },\n"
            "{ C, 1, sizeof(struct tiny_t), init_C },\n"
            "#else\n"
            "{0}\n"
            "#endif\n"
            "};\n"
            "const parameter_item_t parameter_item_1[] = {\n"
            "{ C, 1, 2, 0 },\n"
            "};\n",
            encoding="utf-8",
        )
        symbols = Symbols(root, os.environ.get("CC", "arm-none-eabi-gcc"),
                          os.environ.get("NM", "arm-none-eabi-nm"))
        symbols.load()
        outputs = {path.name: text for path, text in extract(good, symbols)}
        main = outputs["stategrid_parameter_item.yaml"]
        if "ids: {first: 100, last: 101}, len: 4, default: init_A" not in main:
            print("parameter table self-check failed: first row missing")
            return False
        if "ids: {first: 300, last: 300}, len: 4, default: init_C" not in main:
            print("parameter table self-check failed: sizeof row missing")
            return False
        if "layout: compact" not in main:
            print("parameter table self-check failed: layout missing")
            return False
        if main.count("\n  - {ids:") != 2:
            print("parameter table self-check failed: expected one entry per "
                  "source row")
            return False
        if "default: init_A" not in main or "default: init_C" not in main:
            print("parameter table self-check failed: default symbol lost")
            return False
        if "  - {first: 0, last: 65535}" not in outputs["stategrid_parameter_item_1.yaml"]:
            print("parameter table self-check failed: direct range")
            return False
        take_one = root / "src/take_one.c"
        take_one.write_text(
            "const parameter_item_t parameter_item[] = {\n"
            "#if 1\n"
            "{ A, 1, 2, init_A },\n"
            "#elif 1\n"
            "{ B, 1, 2, 0 },\n"
            "#endif\n"
            "};\n"
            "const parameter_item_t parameter_item_1[] = {\n"
            "{ C, 1, 2, 0 },\n};\n",
            encoding="utf-8")
        elif_outputs = {path.name: text for path, text in extract(take_one, symbols)}
        elif_main = elif_outputs["stategrid_parameter_item.yaml"]
        if "first: 100" not in elif_main or "first: 101" in elif_main:
            print("parameter table self-check failed: a taken #if branch was "
                  "reactivated by #elif")
            return False

        cases = {
            "three fields": (
                "const parameter_item_t parameter_item[] = {\n"
                "{ A, 1, 2 },\n};\n",
                "expected 4 fields",
            ),
            "unresolved": (
                "const parameter_item_t parameter_item[] = {\n"
                "{ MISSING, 1, 2, 0 },\n};\n",
                "cannot resolve index",
            ),
            "bad data": (
                "const parameter_item_t parameter_item[] = {\n"
                "{ A, 1, 2, other },\n};\n",
                "unsupported data field",
            ),
            "overlap": (
                "const parameter_item_t parameter_item[] = {\n"
                "{ A, 2, 2, 0 },\n{ B, 1, 2, 0 },\n};\n",
                "appears twice",
            ),
            "conditional": (
                "const parameter_item_t parameter_item[] = {\n"
                "#if UNKNOWN_FLAG\n{ A, 1, 2, 0 },\n#endif\n};\n",
                "cannot evaluate",
            ),
            "missing struct": (
                "const parameter_item_t parameter_item[] = {\n"
                "{ A, 1, sizeof(struct absent_t), 0 },\n};\n",
                "cannot find a header defining",
            ),
        }
        for label, (body, needle) in cases.items():
            source = root / f"src/{label.replace(' ', '_')}.c"
            source.write_text(body + "const parameter_item_t parameter_item_1[] = {\n"
                                      "{ C, 1, 2, 0 },\n};\n", encoding="utf-8")
            try:
                extract(source, symbols)
            except ParameterTableError as error:
                if needle not in str(error):
                    print(f"parameter table self-check failed: {label} gave "
                          f"{error!r}, wanted {needle!r}")
                    return False
            else:
                print(f"parameter table self-check failed: {label} accepted")
                return False
    print("parameter table self-check ok: extraction, compact rows, sizeof, "
          "defaults, #if/#elif filtering and six negative fixtures")
    return True


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=DEFAULT_SOURCE)
    parser.add_argument("--header-root", type=Path, default=ROOT)
    parser.add_argument("--out", type=Path, default=DEFAULT_OUT)
    parser.add_argument("--cc", default=os.environ.get("CC", "arm-none-eabi-gcc"))
    parser.add_argument("--nm", default=os.environ.get("NM", "arm-none-eabi-nm"))
    parser.add_argument("--check", action="store_true",
                        help="compare the source with the committed YAML")
    parser.add_argument("--self-check", action="store_true")
    args = parser.parse_args()

    if not self_check():
        return 1
    if args.self_check:
        return 0

    symbols = Symbols(args.header_root, args.cc, args.nm)
    symbols.load()
    outputs = extract(args.source, symbols)
    if args.check:
        status = 0
        for relative, text in outputs:
            target = args.out / relative
            if not target.is_file():
                print(f"missing {target}", file=sys.stderr)
                status = 1
                continue
            if target.read_text(encoding="utf-8") != text:
                print(f"stale {target}; run parameter_table.py", file=sys.stderr)
                status = 1
        return status
    args.out.mkdir(parents=True, exist_ok=True)
    for relative, text in outputs:
        (args.out / relative).write_text(text, encoding="utf-8")
        print(f"wrote {args.out / relative}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
