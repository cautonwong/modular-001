#!/usr/bin/env python3
"""Check parameter_item table rows against compiled symbol sizes.

mapper_698.c writes a row in one of two ways. A row whose index falls in the
special ranges copies exactly len bytes from the array, so len must fit. Every
other row copies array[0] bytes from array + 1, so the first byte must fit.

The sizes come from the build's object files, not from the source, so a table
edit that outgrows its initializer fails here instead of reading adjacent
rodata at run time.
"""
from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
import tempfile
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "generators"))
from parameter_table import carve_out  # noqa: E402

COMMENT = re.compile(r"/\*.*?\*/|//[^\n]*", re.S)
ROW = re.compile(r"\{([^{}]*)\}")
INT = re.compile(r"^(?:0[xX][0-9a-fA-F]+|\d+)$")
HEX = re.compile(r"^[0-9a-fA-F]+$")


def strip_comments(text: str) -> str:
    return COMMENT.sub(" ", text)


def parse_values(path: Path) -> dict[str, object]:
    """Collect #define values and enum members, in file order."""
    values: dict[str, object] = {}
    text = strip_comments(path.read_text(errors="replace"))
    for match in re.finditer(r"#\s*define\s+(\w+)\s+(\S+)", text):
        values[match.group(1)] = match.group(2)
    for match in re.finditer(r"\benum\b[^{;]*\{(.*?)\}", text, re.S):
        nxt = 0
        for entry in match.group(1).split(","):
            name, has_value, expr = entry.strip().partition("=")
            name = name.strip()
            if not name:
                continue
            if has_value:
                values[name] = expr.strip()
                value = resolve(expr.strip(), values)
                nxt = None if value is None else value + 1
            else:
                values[name] = nxt
                nxt = None if nxt is None else nxt + 1
    return values


def resolve(name: str, values: dict[str, object], seen: tuple[str, ...] = ()) -> int | None:
    if INT.match(name):
        return int(name, 0)
    raw = values.get(name)
    if raw is None or name in seen:
        return None
    raw = str(raw).strip().strip("()")
    if INT.match(raw):
        return int(raw, 0)
    return resolve(raw, values, seen + (name,))


def parse_table(path: Path, values: dict[str, object],
                macros: dict[str, object],
                table_name: str = "parameter_item") -> tuple[list[tuple], set[str]]:
    """Return (index, index value, length, data) rows plus referenced symbols."""
    text = strip_comments(path.read_text(errors="replace"))
    pattern = re.compile(r"\b" + re.escape(table_name) + r"\s*\[[^\]]*\]\s*=")
    rows: list[tuple] = []
    refs: set[str] = set()
    for table in pattern.finditer(text):
        start = text.find("{", table.end())
        depth = 0
        for pos in range(start, len(text)):
            if text[pos] == "{":
                depth += 1
            elif text[pos] == "}":
                depth -= 1
                if depth == 0:
                    break
        for row in ROW.finditer(text[start:pos + 1]):
            fields = [field.strip() for field in row.group(1).split(",")]
            if len(fields) < 4:
                rows.append((None, None, None, None))
                continue
            index, _same, length, data = fields[:4]
            if data == "0":
                rows.append((index, None, None, 0))
                continue
            if not data.startswith("init_"):
                rows.append((index, None, None, data))
                continue
            refs.add(data)
            rows.append((index, resolve(index, values), resolve(length, macros), data))
    return rows, refs


def build_symbols(paths: list[Path]) -> dict[str, dict]:
    symbols: dict[str, dict] = {}
    for path in paths:
        out = subprocess.run(["objdump", "-t", str(path)],
                             capture_output=True, text=True).stdout
        for line in out.splitlines():
            parts = line.split()
            if len(parts) < 6 or not parts[5].startswith("init_"):
                continue
            if parts[2] != "O" or parts[3].startswith("*"):
                continue
            if not HEX.match(parts[0]) or not HEX.match(parts[4]):
                continue
            symbols[parts[5]] = {"size": int(parts[4], 16), "obj": str(path),
                                 "sec": parts[3], "addr": int(parts[0], 16),
                                 "first": None}
    return symbols


def read_first_byte(symbol: dict) -> int | None:
    if symbol["first"] is not None:
        return symbol["first"]
    out = subprocess.run(["objdump", "-s", "-j", symbol["sec"], symbol["obj"]],
                         capture_output=True, text=True).stdout
    for line in out.splitlines():
        parts = line.split("  ", 1)[0].split()
        if len(parts) < 2 or not HEX.match(parts[0]):
            continue
        try:
            data = b"".join(bytes.fromhex(part) for part in parts[1:5])
        except ValueError:
            continue
        base = int(parts[0], 16)
        if base <= symbol["addr"] < base + len(data):
            symbol["first"] = data[symbol["addr"] - base]
            return symbol["first"]
    return None


def read_sym_bytes(symbol: dict, count: int) -> bytes:
    """Read up to count bytes at the symbol address from its section."""
    if not all(key in symbol for key in ("obj", "sec", "addr")):
        return b""
    out = subprocess.run(["objdump", "-s", "-j", symbol["sec"], symbol["obj"]],
                         capture_output=True, text=True).stdout
    addr = symbol["addr"]
    result = bytearray()
    for line in out.splitlines():
        fields = line.strip().split()
        if len(fields) < 2 or not HEX.match(fields[0]):
            continue
        try:
            base = int(fields[0], 16)
        except ValueError:
            continue
        chunk = bytearray()
        for part in fields[1:5]:
            if len(part) % 2 or not HEX.match(part):
                break
            chunk += bytes.fromhex(part)
        if not chunk or addr + len(result) < base or addr >= base + len(chunk):
            continue
        start = addr + len(result)
        for pos in range(start, min(base + len(chunk), addr + count)):
            result.append(chunk[pos - base])
        if len(result) >= count:
            break
    return bytes(result[:count])


def rle_shape(raw: bytes) -> tuple[tuple[int, int] | None, str | None]:
    """Validate a 0xA5 RLE default stream and return its logical shape."""
    if len(raw) < 4:
        return None, "truncated 0xA5 RLE stream"
    if len(raw) % 2 != 0:
        return None, "odd-length 0xA5 RLE stream"
    total = raw[1]
    if total < 1 or total > 128:
        return None, f"0xA5 RLE expanded length {total} out of range"
    pos = 0
    for idx in range(2, len(raw), 2):
        if raw[idx] == 0:
            return None, "0xA5 RLE zero-count pair"
        pos += raw[idx]
    if pos != total:
        return None, f"0xA5 RLE counts sum {pos} != declared {total}"
    return (total, raw[3]), None


def symbol_shape(symbol: dict) -> tuple[int, int | None] | None:
    """Return (logical_size, logical_first_byte) for an init_ symbol.

    0xA5-prefixed streams are RLE-compressed defaults: byte 1 is the expanded
    length and bytes 2.. are (count, value) pairs, so the first expanded byte
    is byte 3. Invalid streams record shape_error and return None.
    """
    if "shape" in symbol:
        return symbol["shape"]
    if "raw" in symbol:
        raw = symbol["raw"]
    else:
        raw = read_sym_bytes(symbol, min(4, int(symbol["size"])))
    if raw and raw[0] == 0xA5:
        full = raw if "raw" in symbol else read_sym_bytes(symbol, int(symbol["size"]))
        shape, error = rle_shape(full)
        symbol["shape"] = shape
        symbol["shape_error"] = error
        return shape
    try:
        first = read_first_byte(symbol)
    except KeyError:
        first = None
    shape = (symbol["size"], first)
    symbol["shape"] = shape
    symbol["shape_error"] = None
    return shape


def special_ranges(values: dict[str, object], override: str | None) -> list[tuple[int, int]] | None:
    if override:
        ranges = []
        for part in override.split(","):
            low, _, high = part.partition(":")
            start, end = resolve(low.strip(), values), resolve(high.strip(), values)
            if start is None or end is None:
                return None
            ranges.append((start, end))
        return carve_out(ranges)
    names = ("MinuteFreeze_oad", "ZeroLineErrS_seq", "__INITFLAG2_Start", "__INITFLAG2_End")
    bounds = [resolve(name, values) for name in names]
    if None in bounds:
        return None
    return carve_out([(bounds[0], bounds[1]), (bounds[2], bounds[3])])


def check_rows(rows: list[tuple], refs: set[str], symbols: dict[str, dict],
               ranges: list[tuple[int, int]],
               direct_all: bool = False,
               bounded_lengths: set[int] | None = None) -> tuple[list[str], Counter, Counter]:
    violations: list[str] = []
    stats: Counter = Counter()
    skipped: Counter = Counter()
    for index, index_value, length, data in rows:
        if data is None:
            skipped["incomplete row"] += 1
            continue
        if not data:
            skipped["zero data pointer"] += 1
            continue
        if not data.startswith("init_"):
            skipped["non-init data pointer"] += 1
            continue
        if index_value is None:
            skipped["unresolved index"] += 1
            continue
        if length is None:
            skipped["non-literal length"] += 1
            continue
        symbol = symbols.get(data)
        if symbol is not None:
            shape = symbol_shape(symbol)
            esize, efirst = shape if shape is not None else (None, None)
            err = symbol.get("shape_error")
            if err is not None:
                violations.append(f"row {index}: {data}: {err}")
                continue
        else:
            esize, efirst = None, None
        if direct_all or any(low <= index_value <= high for low, high in ranges):
            stats["direct"] += 1
            if (symbol is not None and length > esize
                    and length in (bounded_lengths or set())):
                first = efirst
                if first is not None and 1 + 4 * first > esize:
                    violations.append(
                        f"direct row {index}: bounded payload="
                        f"{1 + 4 * first} exceeds {data} size={esize}")
            elif symbol is not None and length > esize:
                violations.append(
                    f"direct row {index}: len={length} exceeds {data} size={esize}")
        else:
            first = efirst
            if symbol is not None and first is None:
                skipped["no section bytes"] += 1
                continue
            stats["prefix"] += 1
            if symbol is not None and first > esize - 1:
                violations.append(
                    f"prefix row {index}: payload={first} exceeds {data} size={esize}")
    for name in sorted(refs - symbols.keys()):
        violations.append(f"missing symbol {name}: referenced by the table but not in the objects")
    return violations, stats, skipped


def self_test() -> int:
    with tempfile.TemporaryDirectory() as tmp:
        source = Path(tmp) / "fake.c"
        source.write_text(
            "const parameter_item_t parameter_item[] = {\n"
            "{ A_oad, 0x01, 4, init_A },\n"
            "{ B, 0x01, 1, init_B },\n"
            "{ C, 0x01, 2, init_C },\n"
            "{ D, 0x01, 1, init_Missing },\n};\n")
        size_map = Path(tmp) / "sizes.json"
        size_map.write_text(json.dumps({
            "init_A": {"size": 3},
            "init_B": {"size": 3, "first": 4},
            "init_C": {"size": 2, "first": 1},
        }))
        values = {"A_oad": 1, "B": 2, "C": 3, "D": 4}
        rows, refs = parse_table(source, values, {})
        violations, _stats, _skipped = check_rows(rows, refs, json.loads(size_map.read_text()),
                                                  [(0, 1)])
        assert len(violations) == 3, violations
        assert carve_out([(1500, 1530), (2000, 2005)]) == [
            (1500, 1520), (1526, 1530), (2000, 2005)], "3320 prefix carve-out drifted"
        good = {"raw": bytes([0xA5, 3, 2, 0x11, 1, 0x22]), "size": 6}
        assert symbol_shape(good) == (3, 0x11), good
        for bad in (
            bytes([0xA5, 3, 2, 0x11]),
            bytes([0xA5, 4, 2, 0x11, 1, 0x22]),
            bytes([0xA5, 3, 0, 0x11, 1, 0x22]),
            bytes([0xA5, 0, 1, 0x11]),
            bytes([0xA5, 129, 1, 0x11]),
            bytes([0xA5, 3]),
        ):
            sym = {"raw": bad, "size": len(bad)}
            assert symbol_shape(sym) is None and sym["shape_error"], bad
        rle_syms = {
            "init_good": {"raw": bytes([0xA5, 3, 2, 0x11, 1, 0x22]), "size": 6},
            "init_bad": {"raw": bytes([0xA5, 3, 0, 0x11, 1, 0x22]), "size": 6},
        }
        rle_violations, _, _ = check_rows(
            [("A", 1, 1, "init_good"), ("B", 2, 1, "init_bad")],
            {"init_good", "init_bad"}, rle_syms, [(0, 10)])
        assert len(rle_violations) == 1 and "zero-count" in rle_violations[0], rle_violations
    print("self-test ok")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", help="mapper source holding the parameter_item table")
    parser.add_argument("--objects", help="directory searched recursively for *.o")
    parser.add_argument("--elf", help="linker output used instead of object files")
    parser.add_argument("--ranges", help="comma separated start:end index overrides")
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()

    if args.self_test:
        return self_test()
    if not args.source or bool(args.objects) == bool(args.elf):
        parser.error("--source and exactly one of --objects or --elf are required")

    source = Path(args.source)
    target = source.parent.parent
    port = ROOT / "components" / "profiles" / "stategrid_single" / "include" / "port.h"
    if not port.is_file():
        print(f"missing {port}; cannot resolve table indices", file=sys.stderr)
        return 1
    values = parse_values(port)
    macros: dict[str, object] = {}
    for header in (target / "app" / "events" / "gs_record_tables.h",
                   ROOT / "components" / "profiles" / "stategrid_single"
                   / "protocol698" / "factory_cfg.h"):
        if header.is_file():
            macros.update(parse_values(header))
        else:
            print(f"warning: missing {header}", file=sys.stderr)

    ranges = special_ranges(values, args.ranges)
    if ranges is None:
        print("cannot resolve the special index ranges; pass --ranges start:end,...",
              file=sys.stderr)
        return 1

    rows, refs = parse_table(source, values, macros)
    rows1, refs1 = parse_table(source, values, macros, "parameter_item_1")
    paths = [Path(args.elf)] if args.elf else sorted(Path(args.objects).rglob("*.o"))
    symbols = build_symbols(paths)
    bound = resolve("ND_EVENT_OAD_LIST_BYTES", macros)
    bounded = {bound} if bound is not None else set()
    violations, stats, skipped = check_rows(rows, refs, symbols, ranges,
                                            bounded_lengths=bounded)
    extra, extra_stats, extra_skipped = check_rows(rows1, refs1, symbols, ranges,
                                                   direct_all=True,
                                                   bounded_lengths=bounded)
    violations += extra
    stats.update(extra_stats)
    skipped.update(extra_skipped)
    total_rows = len(rows) + len(rows1)

    for violation in violations:
        print(violation)
    checked = stats["direct"] + stats["prefix"]
    if not checked:
        print("no table rows were checked", file=sys.stderr)
        return 1
    reasons = ", ".join(f"{key}={value}" for key, value in sorted(skipped.items()) if value)
    summary = (f"rows={total_rows} checked={checked} direct={stats['direct']} "
               f"prefix={stats['prefix']} skipped={sum(skipped.values())}")
    print(summary + (f" ({reasons})" if reasons else ""))
    return 1 if violations else 0


if __name__ == "__main__":
    sys.exit(main())
