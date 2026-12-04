#!/usr/bin/env python3
"""DWARF attribution helpers.

An LTO link moves the writable data of every translation unit into temporary
/tmp/cc*.ltrans*.o objects, so the linker map no longer names the defining
object. The debug info still records DW_AT_decl_file for each variable and the
DW_TAG_inlined_subroutine tree for code that was inlined, which are the only
durable attributions left. readelf is used because pyelftools is not
available in CI.
"""
from __future__ import annotations

import posixpath
import re
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LTO_OBJECT = re.compile(r"(?:^|/)cc[^/]*\.ltrans\d*\.ltrans\.o$")
RENAME = re.compile(r"\.(?:lto_priv|isra|constprop|part)\.\d+")
CU = re.compile(r"^\s*Compilation Unit @ offset 0x[0-9a-f]+:")
DIE = re.compile(r"^\s*<[0-9a-f]+><[0-9a-f]+>:\s+Abbrev Number:")
STMT = re.compile(r"DW_AT_stmt_list\s*:\s*(0x[0-9a-f]+)")
NAME = re.compile(r"DW_AT_name\s*:\s*(?:\(.*?\):\s*)?(.*)$")
DECL = re.compile(r"DW_AT_decl_file\s*:\s*(\d+)")
PROGRAM = re.compile(r"^  Offset:\s+0x([0-9a-f]+)")
INDIRECT = re.compile(r"^\(indirect line string, offset: 0x[0-9a-f]+\):\s*")
# The build's include-view symlink is not a source identity: two DWARF paths
# for one file (view path and repo path) must collapse to the repo path.
VIEW = re.compile(r"^.*/include-views/[^/]+/")

_CACHE: dict[str, dict[str, set[str]]] = {}
_INLINE_CACHE: dict[str, tuple[set[str], set[tuple[str, str]]]] = {}
DIE = re.compile(
    r"^\s*<(\d+)><([0-9a-f]+)>:\s+Abbrev Number: \d+ \(([^)]+)\)")
ATTR = re.compile(
    r"^\s*<[0-9a-f]+>\s+DW_AT_(\w+)\s*:\s*(?:\(.*?\):\s*)?(.*)$")


def is_lto_object(owner: str) -> bool:
    return LTO_OBJECT.search(owner) is not None


def canonical(symbol: str) -> str:
    return RENAME.sub("", symbol)


def _readelf(flag: str, elf: Path) -> str:
    result = subprocess.run(["readelf", flag, str(elf)], capture_output=True,
                            text=True, errors="replace")
    if result.returncode != 0:
        raise RuntimeError(f"readelf {flag} {elf} failed: {result.stderr}")
    return result.stdout


def _line_tables(text: str) -> dict[int, tuple[dict, dict]]:
    tables: dict[int, tuple[dict, dict]] = {}
    program = None
    mode = None
    for line in text.splitlines():
        match = PROGRAM.match(line)
        if match:
            program = int(match.group(1), 16)
            tables[program] = ({}, {})
            mode = None
            continue
        if program is None:
            continue
        if "The Directory Table" in line:
            mode = "dirs"
            continue
        if "The File Name Table" in line:
            mode = "files"
            continue
        if line and not line.startswith(" "):
            mode = None
            continue
        if mode is None:
            continue
        fields = line.strip().split("\t")
        if mode == "dirs" and len(fields) == 2 and fields[0].isdigit():
            tables[program][0][int(fields[0])] = \
                INDIRECT.sub("", fields[1])
        elif mode == "files" and len(fields) >= 3 and fields[0].isdigit():
            tables[program][1][int(fields[0])] = (
                int(fields[1]), INDIRECT.sub("", fields[-1]))
    return tables


def _variables(elf: Path) -> dict[str, set[str]]:
    info = _readelf("--debug-dump=info", elf)
    tables = _line_tables(_readelf("--debug-dump=rawline", elf))
    found: dict[str, set[str]] = {}
    stmt = None
    name = None
    decl = None
    is_var = False

    def flush() -> None:
        nonlocal name, decl
        if is_var and name and decl is not None and stmt in tables:
            dirs, files = tables[stmt]
            if decl in files:
                index, filename = files[decl]
                base = dirs.get(index, "")
                path = filename if filename.startswith("/") else \
                    posixpath.join(base, filename)
                path = posixpath.normpath(path)
                path = VIEW.sub("", path)
                prefix = str(ROOT) + "/"
                if path.startswith(prefix):
                    path = path[len(prefix):]
                found.setdefault(name, set()).add(path)
        name = decl = None

    for line in info.splitlines():
        if CU.match(line):
            flush()
            stmt = None
            continue
        if DIE.match(line):
            flush()
            is_var = "DW_TAG_variable" in line
            continue
        match = STMT.search(line)
        if match and not is_var:
            stmt = int(match.group(1), 16)
            continue
        if not is_var:
            continue
        match = NAME.search(line)
        if match and name is None:
            name = match.group(1).strip()
            continue
        match = DECL.search(line)
        if match and name is not None:
            decl = int(match.group(1))
    flush()
    return found


def sources(elf: Path, symbol: str) -> set[str]:
    key = str(Path(elf).resolve())
    if key not in _CACHE:
        _CACHE[key] = _variables(Path(elf))
    return _CACHE[key].get(canonical(symbol), set())


def pick(elf: Path, symbol: str, allowed) -> str | None:
    """The defining source, or None when DWARF is missing or ambiguous.

    Renamed LTO symbols (.lto_priv.N and friends) resolve by their canonical
    name. Several declarations may share a name; if every candidate is
    allowed the choice cannot change the verdict, otherwise fail closed.
    """
    candidates = sources(elf, symbol)
    if len(candidates) == 1:
        return next(iter(candidates))
    if candidates and all(allowed(source) for source in candidates):
        return sorted(candidates)[0]
    return None


def inlined(elf: Path) -> list[tuple[str, str, str | None]]:
    """(root, callee, caller) for every inlined subroutine instance.

    LTO removes the out-of-line symbol and the direct call when it inlines a
    service; the DW_TAG_inlined_subroutine tree still records both. The
    caller is the nearest enclosing subprogram or inlined subroutine, which
    is the function that contains the call in the source. The root is the
    outermost real subprogram; callers must check it survived gc-sections,
    because DWARF of discarded functions can remain in the debug info.
    """
    key = str(Path(elf).resolve())
    if key in _INLINE_CACHE:
        return _INLINE_CACHE[key]
    text = _readelf("--debug-dump=info", Path(elf))
    dies: list[dict] = []
    stack: list[dict] = []
    current = None
    for line in text.splitlines():
        match = DIE.match(line)
        if match:
            level = int(match.group(1))
            while stack and stack[-1]["level"] >= level:
                stack.pop()
            current = {"level": level, "offset": int(match.group(2), 16),
                       "tag": match.group(3), "attrs": {},
                       "parent": stack[-1]["index"] if stack else None,
                       "index": len(dies)}
            dies.append(current)
            stack.append(current)
            continue
        match = ATTR.match(line)
        if match is None or current is None:
            continue
        attr = match.group(1)
        if attr not in ("name", "abstract_origin", "specification"):
            continue
        value = match.group(2).strip()
        if attr != "name":
            value = int(value.strip("<>"), 16)
        current["attrs"][attr] = value
    by_offset = {die["offset"]: die for die in dies}

    def name(die, seen: tuple = ()) -> str | None:
        if die is None or die["offset"] in seen:
            return None
        if "name" in die["attrs"]:
            return die["attrs"]["name"]
        for attr in ("abstract_origin", "specification"):
            if attr in die["attrs"]:
                found = name(by_offset.get(die["attrs"][attr]),
                             seen + (die["offset"],))
                if found:
                    return found
        return None

    records: list[tuple[str, str, str | None]] = []
    for die in dies:
        if die["tag"] != "DW_TAG_inlined_subroutine":
            continue
        callee = name(die)
        if not callee:
            continue
        caller = None
        root = None
        parent = die["parent"]
        while parent is not None:
            ancestor = dies[parent]
            if ancestor["tag"] == "DW_TAG_subprogram":
                root = name(ancestor)
                if caller is None:
                    caller = root
                break
            if caller is None and ancestor["tag"] == \
                    "DW_TAG_inlined_subroutine":
                caller = name(ancestor)
            parent = ancestor["parent"]
        if root:
            records.append((root, callee, caller))
    _INLINE_CACHE[key] = records
    return records
