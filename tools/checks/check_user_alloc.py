#!/usr/bin/env python3
"""Require writable globals and statics to live under targets/.

The linked image is the source of truth, not the object files. --gc-sections
drops unused data, so scanning every object with nm reports symbols that cost
no RAM. This check reads the ELF's SHF_ALLOC|SHF_WRITE output sections and
their OBJECT symbols, attributes each symbol to the placed input section that
contains its address in the linker map, and maps that object to a source
through the object map written by check-firmware-link.py --symbols.

A writable (source, symbol) outside targets/ fails unless the baseline lists
it. Vendor code is exempt because it cannot be edited: paths under
infra/third_party/ or with a vendor path segment. Writable data from libc.a
and libgcc.a is allowed; any other object missing from the map fails.

The baseline only goes down. --update removes entries; adding one needs
--update --allow-raise "<reason>", which lands in the header.
"""
from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "lib"))
import dwarf_sources

ROOT = Path(__file__).resolve().parents[2]
BASELINE = ROOT / "tools" / "user_alloc_baseline.txt"
TOOLCHAIN_ARCHIVES = ("libc.a", "libgcc.a")

SECTION_LINE = re.compile(
    r"^\s*\[\s*(\d+)\]\s+(\S+)\s+(\S+)\s+([0-9a-fA-F]+)\s+"
    r"([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+(\S+)\s+(\S+)")
SYMBOL_LINE = re.compile(
    r"^\s*(\d+):\s+([0-9a-fA-F]+)\s+(\d+)\s+(\S+)\s+(\S+)\s+(\S+)\s+(\S+)"
    r"(?:\s+(\S+))?\s*$")
SECTION_HEADER = re.compile(r"^(\S+)\s+0x([0-9a-fA-F]+)\s+0x([0-9a-fA-F]+)")
PLACED = re.compile(
    r"^\s+(?:(\S+)\s+)?0x([0-9a-fA-F]+)\s+0x([0-9a-fA-F]+)\s+(\S.*?)\s*$")


class UserAllocError(Exception):
    pass


def readelf(*args: str) -> str:
    result = subprocess.run(["readelf", *args], capture_output=True, text=True,
                            errors="replace")
    if result.returncode != 0:
        raise UserAllocError(f"readelf {' '.join(args)} failed: "
                             f"{result.stderr.strip()[:2000]}")
    return result.stdout


def writable_sections(elf: Path) -> dict[int, str]:
    sections = {}
    for line in readelf("-SW", str(elf)).splitlines():
        match = SECTION_LINE.match(line)
        if match is None:
            continue
        index, name, _type, _addr, _off, _size, _es, flags = match.groups()
        if "A" in flags and "W" in flags:
            sections[int(index)] = name
    return sections


def writable_symbols(elf: Path, sections: dict[int, str]) -> list[tuple[int, str]]:
    symbols = set()
    for line in readelf("-sW", str(elf)).splitlines():
        match = SYMBOL_LINE.match(line)
        if match is None:
            continue
        _index, value, _size, kind, _bind, _vis, index, name = match.groups()
        if kind != "OBJECT" or name is None or not index.isdigit():
            continue
        if int(index) not in sections:
            continue
        symbols.add((int(value, 16), name))
    return sorted(symbols)


def placed_intervals(map_path: Path,
                     writable: set[str]) -> list[tuple[int, int, str]]:
    intervals = []
    current = None
    started = False
    for line in map_path.read_text(errors="replace").splitlines():
        if not started:
            started = line.startswith("Linker script and memory map")
            continue
        header = SECTION_HEADER.match(line)
        if header is not None and not line[0].isspace():
            current = header.group(1) if header.group(1) in writable else None
            continue
        if current is None:
            continue
        placed = PLACED.match(line)
        if placed is None or placed.group(1) == "*fill*":
            continue
        start = int(placed.group(2), 16)
        end = start + int(placed.group(3), 16)
        intervals.append((start, end, placed.group(4)))
    return sorted(intervals)


def load_manifest(path: Path) -> dict[str, str]:
    manifest = {}
    for number, line in enumerate(
            path.read_text(errors="replace").splitlines(), 1):
        if not line.strip():
            continue
        fields = line.split("\t")
        if len(fields) != 2:
            raise UserAllocError(
                f"{path}:{number}: expected <object>\\t<source>")
        manifest[fields[0]] = fields[1]
    return manifest


def source_for(owner: str, manifest: dict[str, str]) -> str | None:
    source = manifest.get(owner)
    if source is not None:
        return source
    archive = os.path.basename(owner).split("(", 1)[0]
    if archive in TOOLCHAIN_ARCHIVES:
        return None
    raise UserAllocError(
        f"{owner} is neither in the object map nor a toolchain archive")


def attribute(symbols: list[tuple[int, str]],
              intervals: list[tuple[int, int, str]],
              manifest: dict[str, str],
              elf: Path) -> list[tuple[str, str]]:
    pairs = []
    for address, name in symbols:
        owners = [owner for start, end, owner in intervals
                  if start <= address < end]
        if len(owners) != 1:
            raise UserAllocError(
                f"{name} at 0x{address:x} matches {len(owners)} placed "
                "input sections")
        try:
            source = source_for(owners[0], manifest)
        except UserAllocError:
            if not dwarf_sources.is_lto_object(owners[0]):
                raise
            source = dwarf_sources.pick(
                elf, name,
                lambda s: s.startswith("targets/") or is_vendor(s)
                or (s, dwarf_sources.canonical(name))
                in load_baseline(BASELINE)[0])
            if source is None:
                raise UserAllocError(
                    f"{name} in {owners[0]} has no DWARF source") from None
        if source is not None:
            pairs.append((source, dwarf_sources.canonical(name)))
    return pairs


def is_vendor(source: str) -> bool:
    return "infra/third_party/" in source or "vendor" in Path(source).parts


def offenders(pairs: set[tuple[str, str]]) -> set[tuple[str, str]]:
    return {(source, symbol) for source, symbol in pairs
            if not source.startswith("targets/") and not is_vendor(source)}


def load_baseline(path: Path) -> tuple[set[tuple[str, str]], list[str]]:
    entries = set()
    errors = []
    for number, line in enumerate(
            path.read_text(errors="replace").splitlines(), 1):
        stripped = line.strip()
        if not stripped or stripped.startswith("#"):
            continue
        fields = stripped.split()
        if len(fields) != 2:
            errors.append(f"{path}:{number}: expected `<source> <symbol>`")
            continue
        entries.add((fields[0], fields[1]))
    return entries, errors


def render(entries: set[tuple[str, str]], reason: str | None = None) -> str:
    lines = [
        "# <source> <symbol>: writable globals outside targets/.",
        "# Refresh with tools/checks/check_user_alloc.py --update. Entries only go",
        "# down; a vanished entry is stale and must be removed.",
    ]
    if reason:
        lines.append(f"# --allow-raise: {reason}")
    lines.extend(f"{source} {symbol}" for source, symbol in sorted(entries))
    return "\n".join(lines) + "\n"


def check(offending: set[tuple[str, str]],
          baseline: set[tuple[str, str]]) -> list[str]:
    errors = []
    for source, symbol in sorted(baseline - offending):
        errors.append(f"{source} {symbol}: baseline entry is stale (not a "
                      "writable image symbol); run --update")
    for source, symbol in sorted(offending - baseline):
        errors.append(f"{source} {symbol}: writable global outside targets/; "
                      "use --update --allow-raise \"<reason>\"")
    return errors


def update(offending: set[tuple[str, str]], baseline: set[tuple[str, str]],
           reason: str | None) -> tuple[str | None, list[tuple[str, str]]]:
    rejected = sorted(offending - baseline)
    if rejected and reason is None:
        return None, rejected
    return render(offending, reason), []


def analyse(elf: Path, map_path: Path, manifest_path: Path) -> set[tuple[str, str]]:
    sections = writable_sections(elf)
    if not sections:
        raise UserAllocError("no SHF_ALLOC|SHF_WRITE output section in the ELF")
    symbols = writable_symbols(elf, sections)
    manifest = load_manifest(manifest_path)
    intervals = placed_intervals(map_path, set(sections.values()))
    return offenders(attribute(symbols, intervals, manifest, elf))


def self_check(elf: Path | None, map_path: Path | None,
               manifest_path: Path | None) -> bool:
    if elf is None or map_path is None or manifest_path is None:
        print("user-alloc self-check: --elf, --map and --manifest are required")
        return False
    failures = []

    def expect(condition: bool, message: str) -> None:
        if not condition:
            failures.append(message)

    try:
        sections = writable_sections(elf)
        expect(".bss" in sections.values(),
               f"writable sections are {sorted(sections.values())}")
        symbols = writable_symbols(elf, sections)
        expect(bool(symbols), "no writable OBJECT symbols")
        manifest = load_manifest(manifest_path)
        intervals = placed_intervals(map_path, set(sections.values()))
        for previous, following in zip(intervals, intervals[1:]):
            expect(previous[1] <= following[0], "placed input sections overlap")
        pairs = attribute(symbols, intervals, manifest, elf)
    except UserAllocError as error:
        print(f"user-alloc self-check: {error}")
        return False

    # gc keeps only live data in the image; symbols dropped from the objects
    # must not reach the rule.
    for dropped in ("seed.0", "poweroff_test", "instance", "pipeline"):
        expect(all(name != dropped for _, name in pairs),
               f"{dropped} is not in the image but was attributed")

    # A local and a global sharing a name stay distinct through addresses.
    # The real image may have no duplicate writable names, so exercise the
    # attribution with a synthetic fixture: two same-named symbols at
    # different addresses with different sources must both reach the rule.
    fixture_manifest = {"fixture-a.o": "components/fixture_a.c",
                        "fixture-b.o": "components/fixture_b.c"}
    fixture_symbols = [(0x100, "duplicate_state"),
                       (0x200, "duplicate_state")]
    fixture_intervals = [(0x100, 0x104, "fixture-a.o"),
                         (0x200, 0x204, "fixture-b.o")]
    fixture_pairs = attribute(fixture_symbols, fixture_intervals,
                              fixture_manifest, elf)
    canonical = dwarf_sources.canonical("duplicate_state")
    expect(sorted(fixture_pairs) ==
           [("components/fixture_a.c", canonical),
            ("components/fixture_b.c", canonical)],
           "same-named writable symbols collapsed in attribution")
    expect(offenders(set(fixture_pairs)) == set(fixture_pairs),
           "same-named offender symbols collapsed")

    vendor = {pair for pair in pairs if pair[1] == "ana_reg3_tmp"
              and is_vendor(pair[0])}
    expect(bool(vendor), "vendor ana_reg3_tmp not attributed")
    expect(not (vendor & offenders(pairs)), "vendor symbol was not exempt")

    def rejects(owner: str) -> bool:
        try:
            source_for(owner, manifest)
        except UserAllocError:
            return True
        return False

    expect(source_for("/usr/lib/libc.a(lib_a-impure.o)", manifest) is None,
           "libc.a was not allowed")
    expect(source_for("/usr/lib/libgcc.a(_udivdi3.o)", manifest) is None,
           "libgcc.a was not allowed")
    expect(rejects("/usr/lib/libm.a(s_atan.o)"), "libm.a was not rejected")
    expect(rejects("/tmp/blade-firmware-x/999.o"),
           "an object missing from the map was not rejected")

    baseline = {("components/core/bus/a.c", "state"),
                ("components/gone.c", "old")}
    offending = {("components/core/bus/a.c", "state")}
    expect(any("stale" in error for error in check(offending, baseline)),
           "stale entry was not rejected")
    text, rejected = update({*offending, ("components/core/bus/a.c", "new")},
                            baseline, None)
    expect(text is None and len(rejected) == 1,
           "silent baseline raise was not rejected")
    text, rejected = update({*offending, ("components/core/bus/a.c", "new")},
                            baseline, "self-check")
    expect(text is not None and "# --allow-raise: self-check" in text,
           "raised baseline lost its reason")
    lowered, rejected = update(offending, baseline, None)
    expect(lowered is not None and "components/gone.c" not in lowered,
           "deletion-only update did not remove the stale entry")

    if failures:
        for failure in failures:
            print(f"user-alloc self-check: {failure}")
        return False
    print(f"user-alloc self-check ok: {len(sections)} writable sections, "
          f"{len(symbols)} symbols, {len(pairs)} attributed pairs")
    return True


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--elf", type=Path)
    parser.add_argument("--map", type=Path, dest="map_path", metavar="FILE")
    parser.add_argument("--manifest", type=Path)
    parser.add_argument("--baseline", type=Path, default=BASELINE)
    parser.add_argument("--update", action="store_true")
    parser.add_argument("--allow-raise", metavar="REASON")
    parser.add_argument("--self-check", action="store_true")
    args = parser.parse_args()
    if args.allow_raise is not None and not args.update:
        parser.error("--allow-raise requires --update")
    reason = args.allow_raise.strip() if args.allow_raise is not None else None
    if args.allow_raise is not None and not reason:
        parser.error("--allow-raise needs a non-empty reason")
    missing = [name for name, value in (("--elf", args.elf),
                                        ("--map", args.map_path),
                                        ("--manifest", args.manifest))
               if value is None]
    if missing:
        parser.error(" and ".join(missing) + (" is required" if len(missing) == 1
                                              else " are required"))
    if not self_check(args.elf, args.map_path, args.manifest):
        return 1
    try:
        offending = analyse(args.elf, args.map_path, args.manifest)
    except UserAllocError as error:
        print(f"user-alloc: {error}")
        return 1
    baseline, errors = load_baseline(args.baseline)
    if errors:
        for error in errors:
            print(f"user-alloc: {error}")
        return 1
    if args.update:
        text, rejected = update(offending, baseline, reason)
        if text is None:
            for source, symbol in rejected:
                print(f"user-alloc reject: {source} {symbol} is writable "
                      "outside targets/")
            print("baseline not written; rerun with --update "
                  "--allow-raise \"<reason>\"")
            return 1
        args.baseline.write_text(text, encoding="utf-8")
        print(f"user-alloc baseline updated: {len(offending)} entries")
        return 0
    hits = sorted(offending & baseline)
    for source, symbol in hits:
        print(f"baseline hit: {source} {symbol}")
    errors = check(offending, baseline)
    if errors:
        for error in errors:
            print(f"user-alloc: {error}")
        print(f"user-alloc failed: {len(errors)} issue(s)")
        return 1
    print(f"user-alloc ok: {len(offending)} writable symbols outside "
          f"targets/, {len(hits)} baseline hits")
    return 0


if __name__ == "__main__":
    sys.exit(main())
