#!/usr/bin/env python3
"""Unified ROM, static RAM and worst-case call-graph stack budget gate.

ROM is the exact load span objcopy writes to the .bin: the LMA range of every
allocated section, so inter-section alignment padding is charged. Static RAM is
.data + .bss (COMMON is placed into .bss) attributed back to objects through the
linker map. The stack number is the longest .su frame path through the .ci call
graph from the reset/main root plus the deepest ISR nesting levels; every
register-indirect call is reported because it breaks that path.

Limits live in tools/elf_budgets.toml. All ceilings are non-rising: raise one
only with a recorded reduction in the owning wave.
"""
from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
from collections import defaultdict
from dataclasses import dataclass, field
from pathlib import Path

try:
    import tomllib
except ModuleNotFoundError:  # Python 3.10
    import tomli as tomllib

sys.path.insert(0, str(Path(__file__).resolve().parent / "checks"))
sys.path.insert(0, str(Path(__file__).resolve().parent / "lib"))
import check_idis_firmware as idis_firmware
import dwarf_sources

ROOT = Path(__file__).resolve().parent.parent
CONFIG = ROOT / "tools" / "elf_budgets.toml"
BASELINE = ROOT / "tools" / "user_alloc_baseline.txt"
DEFAULT_RAM_BASE = 0x20000000
# Cortex-M0 stacks xPSR/PC/LR/R12/R3-R0 on exception entry.
EXCEPTION_FRAME = 32
VENDOR_HINTS = ("infra/third_party/", "FreeRTOS-Kernel", "/vendor/", "vendor/")
TOOLCHAIN_ARCHIVES = ("libc.a", "libgcc.a", "libm.a", "libnosys.a")


class BudgetError(Exception):
    pass


@dataclass
class Section:
    name: str
    size: int
    vma: int
    lma: int
    flags: str


@dataclass
class Image:
    name: str
    sections: list
    intervals: list          # (start, size, owner, output_section)
    symbols: list            # (address, size, name) writable OBJECT symbols
    frames: dict             # function -> .su frame bytes
    edges: dict              # caller -> set(callee)
    indirect: dict           # caller -> count of blx register calls
    dynamic_frames: set
    normal_roots: list
    isr_roots: list
    bin_size: int | None = None
    legacy_rom: int | None = None


@dataclass
class Target:
    name: str
    elf: Path
    map: Path
    analysis: list
    rom_limit: int
    ram_bytes: int
    rom_tolerance: int = 0
    ram_usage_percent: float = 80.0
    ram_limit: int | None = None
    ram_target_deferred: str | None = None
    isr_nesting: int = 2
    legacy_idis: bool = False
    ram_base: int = DEFAULT_RAM_BASE
    bin: Path | None = None
    symbols: Path | None = None
    build_root: Path | None = None
    allow_writable: list = field(default_factory=list)


OBJDUMP_ROW = re.compile(
    r"^\s*\d+\s+(\S+)\s+([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+"
    r"([0-9a-fA-F]+)\s+([0-9a-fA-F]+)")
SYMBOL_ROW = re.compile(
    r"^\s*\d+:\s+([0-9a-fA-F]+)\s+(\d+)\s+(\S+)\s+\S+\s+\S+\s+(\S+)\s+(\S+)")
SECTION_HEADER = re.compile(r"^(\S+)\s+0x([0-9a-fA-F]+)\s+0x([0-9a-fA-F]+)")
PLACED = re.compile(
    r"^\s+(?:(\S+)\s+)?0x([0-9a-fA-F]+)\s+0x([0-9a-fA-F]+)\s+(\S.*?)\s*$")
CI_EDGE = re.compile(r'^edge: \{ sourcename: "([^"]+)" targetname: "([^"]+)"')
DISASM_FUNC = re.compile(r"^[0-9a-f]+ <([^>]+)>:$")
INDIRECT = re.compile(r"\bblx\s+(r\d+|lr|ip|sl|fp)\b")
SECTION_W = re.compile(
    r"^\s*\[\s*\d+\]\s+(\S+)\s+\S+\s+([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+"
    r"([0-9a-fA-F]+)")


def objdump() -> str:
    return os.environ.get("OBJDUMP", "arm-none-eabi-objdump")


def readelf() -> str:
    # The Zephyr SDK ships no prefixed readelf; GNU readelf reads ARM ELF.
    return os.environ.get("READELF", "readelf")


def parse_objdump_h(text: str) -> list[Section]:
    sections = []
    pending = None
    for line in text.splitlines():
        match = OBJDUMP_ROW.match(line)
        if match:
            pending = (match.group(1), int(match.group(2), 16),
                       int(match.group(3), 16), int(match.group(4), 16))
            continue
        if pending is not None and re.search(r"\b(ALLOC|CONTENTS|READONLY)", line):
            name, size, vma, lma = pending
            sections.append(Section(name, size, vma, lma, line.strip()))
            pending = None
    return sections


def parse_objdump_d(text: str) -> dict:
    indirect = defaultdict(int)
    caller = None
    for line in text.strip().splitlines():
        match = DISASM_FUNC.match(line.strip())
        if match:
            caller = match.group(1)
            continue
        if caller is None:
            continue
        if INDIRECT.search(line):
            indirect[caller] += 1
    return indirect


def parse_readelf_symbols(text: str) -> list[tuple[int, int, str]]:
    symbols = []
    for line in text.splitlines():
        match = SYMBOL_ROW.match(line)
        if match is None or match.group(3) != "OBJECT":
            continue
        symbols.append((int(match.group(1), 16), int(match.group(2)),
                        match.group(5)))
    return symbols


def parse_readelf_funcs(text: str) -> dict[int, str]:
    names = {}
    for line in text.splitlines():
        match = SYMBOL_ROW.match(line)
        if match is None or match.group(3) not in ("FUNC", "OBJECT"):
            continue
        names[int(match.group(1), 16)] = match.group(5)
    return names


def parse_map(text: str) -> list[tuple[int, int, str, str]]:
    intervals = []
    current = None
    started = False
    for line in text.splitlines():
        if not started:
            started = line.startswith("Linker script and memory map")
            continue
        header = SECTION_HEADER.match(line)
        if header is not None and not line[0].isspace():
            current = header.group(1) if header.group(1) in (".data", ".bss") \
                else None
            continue
        if current is None:
            continue
        placed = PLACED.match(line)
        if placed is None or placed.group(1) == "*fill*":
            continue
        intervals.append((int(placed.group(2), 16), int(placed.group(3), 16),
                          placed.group(4), current))
    return intervals


def parse_su(text: str) -> tuple[dict, set]:
    frames = {}
    dynamic = set()
    for line in text.splitlines():
        fields = line.rstrip("\n").split("\t")
        if len(fields) < 3:
            continue
        name = fields[0].rsplit(":", 1)[-1]
        try:
            size = int(fields[1])
        except ValueError:
            continue
        if fields[2].strip().startswith("dynamic"):
            dynamic.add(name)
        frames[name] = max(frames.get(name, 0), size)
    return frames, dynamic


def parse_ci(text: str) -> dict:
    edges = defaultdict(set)
    for line in text.splitlines():
        match = CI_EDGE.match(line)
        if match:
            caller = match.group(1).rsplit(":", 1)[-1]
            callee = match.group(2).rsplit(":", 1)[-1]
            edges[caller].add(callee)
    return edges


def load_baseline() -> set[tuple[str, str]]:
    entries = set()
    if not BASELINE.is_file():
        return entries
    for line in BASELINE.read_text(errors="replace").splitlines():
        fields = line.split()
        if len(fields) == 2 and not line.lstrip().startswith("#"):
            entries.add((fields[0], fields[1]))
    return entries


def load_symbol_map(path: Path | None) -> dict[str, str]:
    mapping = {}
    if path is None:
        return mapping
    for line in path.read_text(errors="replace").splitlines():
        fields = line.split("\t")
        if len(fields) == 2:
            mapping[fields[0]] = fields[1]
    return mapping


def source_for(owner: str, symbol_map: dict[str, str]) -> str | None:
    if owner in symbol_map:
        return symbol_map[owner]
    if "FreeRTOS-Kernel" in owner:
        return "infra/third_party/freertos/" + os.path.basename(owner)
    match = re.search(r"(?:^|/)(targets|components|domain|infra|tests|products)/",
                      owner)
    if match:
        return re.sub(r"\.(?:obj|o)$", "", owner[match.start(1):])
    return None


def is_vendor(source: str) -> bool:
    return any(hint in source for hint in VENDOR_HINTS)


def load_image(target: Target) -> Image:
    elf = target.elf
    if not elf.is_file():
        raise BudgetError(f"{elf}: missing ELF")
    if not target.map.is_file():
        raise BudgetError(f"{target.map}: missing linker map")
    dump = subprocess.run([objdump(), "-h", str(elf)], capture_output=True,
                          text=True, errors="replace", check=True)
    sections = parse_objdump_h(dump.stdout)
    if not sections:
        raise BudgetError(f"{elf}: objdump found no sections")
    symbols_text = subprocess.run(
        [readelf(), "-sW", str(elf)], capture_output=True, text=True,
        errors="replace", check=True).stdout
    symbols = [row for row in parse_readelf_symbols(symbols_text)
               if row[0] >= target.ram_base]
    funcs = parse_readelf_funcs(symbols_text)
    disasm = subprocess.run(
        [objdump(), "-d", "--no-show-raw-insn", str(elf)],
        capture_output=True, text=True, errors="replace", check=True).stdout
    indirect = parse_objdump_d(disasm)

    frames = {}
    dynamic = set()
    edges = defaultdict(set)
    for directory in target.analysis:
        if not directory.is_dir():
            raise BudgetError(f"{directory}: missing analysis directory")
        for path in directory.rglob("*.su"):
            found, bad = parse_su(path.read_text(errors="replace"))
            dynamic |= bad
            for name, size in found.items():
                frames[name] = max(frames.get(name, 0), size)
        for path in directory.rglob("*.ci"):
            found = parse_ci(path.read_text(errors="replace"))
            for caller, callees in found.items():
                edges[caller] |= callees

    intervals = parse_map(target.map.read_text(errors="replace"))
    data = elf.read_bytes()
    vector = next((s for s in sections
                   if s.name in (".isr_vector", ".vectors")), None)
    normal_roots, isr_roots = ["main"], []
    if vector is not None:
        header = subprocess.run(
            [readelf(), "-SW", str(elf)], capture_output=True, text=True,
            errors="replace", check=True).stdout
        offset = None
        for line in header.splitlines():
            match = SECTION_W.match(line)
            if match and match.group(1) == vector.name:
                offset = int(match.group(3), 16)
                break
        if offset is not None:
            count = min(vector.size // 4, 48)
            words = [int.from_bytes(data[offset + 4 * i:offset + 4 * i + 4],
                                    "little") for i in range(count)]
            handlers = []
            for index, word in enumerate(words):
                if index == 0 or word == 0:
                    continue
                name = funcs.get(word) or funcs.get(word & ~1)
                if name is None:
                    raise BudgetError(
                        f"{elf}: vector[{index}] 0x{word:08x} has no symbol")
                if index == 1:
                    normal_roots = [name]
                else:
                    handlers.append(name)
            isr_roots = sorted(set(handlers))
    if not any(root in frames or root in edges for root in normal_roots):
        normal_roots = ["main"]

    legacy = None
    if target.legacy_idis:
        legacy_sections = idis_firmware.elf_sections(str(elf))
        data_lma = idis_firmware.load_address(objdump(), str(elf), ".data")
        legacy = idis_firmware.rom_load_span(legacy_sections, data_lma)

    return Image(target.name, sections, intervals, symbols, frames, edges,
                 indirect, dynamic, normal_roots, isr_roots,
                 target.bin.stat().st_size if target.bin else None, legacy)


def load_span(sections: list[Section]) -> int:
    loaded = [s for s in sections if s.size and "ALLOC" in s.flags
              and "CONTENTS" in s.flags]
    if not loaded:
        raise BudgetError("no allocated PROGBITS section")
    start = min(s.lma for s in loaded)
    end = max(s.lma + s.size for s in loaded)
    return end - start


def ram_totals(sections: list[Section]) -> tuple[int, int]:
    data = sum(s.size for s in sections if s.name == ".data")
    bss = sum(s.size for s in sections if s.name == ".bss")
    return data, bss


def worst_stack(image: Image, root: str,
                recursion: set) -> tuple[int, list[str]]:
    frames, edges = image.frames, image.edges

    def walk(name: str, stack: tuple) -> tuple[int, list[str]]:
        frame = frames.get(name, 0)
        best, path = frame, [name]
        for callee in sorted(edges.get(name, ())):
            if callee in stack or callee == name:
                recursion.add((name, callee))
                sub, subpath = frames.get(callee, 0), [callee]
            else:
                sub, subpath = walk(callee, stack + (name,))
            if frame + sub > best:
                best, path = frame + sub, [name] + subpath
        return best, path

    sys.setrecursionlimit(10000)
    return walk(root, ())


def attributable(source: str | None, symbol: str, baseline: set) -> bool:
    if source is None:
        return False
    if source.startswith("targets/") or is_vendor(source):
        return True
    return (source, symbol) in baseline


def evaluate(image: Image, target: Target) -> tuple[list[str], dict]:
    failures = []
    report = {}

    rom = load_span(image.sections)
    report["rom"] = rom
    if image.bin_size is not None and image.bin_size != rom:
        failures.append(f"{target.name}: ROM span {rom} != .bin {image.bin_size}")
    if target.legacy_idis:
        if image.legacy_rom is None:
            failures.append(f"{target.name}: legacy ROM total unavailable")
        elif image.legacy_rom != rom:
            failures.append(
                f"{target.name}: ROM span {rom} != check_idis_firmware "
                f"{image.legacy_rom} (delta {rom - image.legacy_rom})")
        report["legacy_rom"] = image.legacy_rom
    rom_ceiling = target.rom_limit + target.rom_tolerance
    if rom > rom_ceiling:
        failures.append(
            f"{target.name}: ROM {rom} > limit {target.rom_limit} "
            f"+ tolerance {target.rom_tolerance} by {rom - rom_ceiling} B")

    data, bss = ram_totals(image.sections)
    static = data + bss
    report["data"], report["bss"], report["static"] = data, bss, static

    symbol_map = load_symbol_map(target.symbols)
    breakdown = defaultdict(int)
    attributed = 0
    for start, size, owner, _section in image.intervals:
        source = source_for(owner, symbol_map) or owner
        breakdown["/".join(source.split("/")[:2])] += size
        attributed += size
    report["breakdown"] = sorted(breakdown.items(), key=lambda item: -item[1])
    report["padding"] = static - attributed

    if image.dynamic_frames:
        failures.append(f"{target.name}: unbounded dynamic stack in "
                        + ", ".join(sorted(image.dynamic_frames)))

    recursion = set()
    normal = 0
    for root in image.normal_roots:
        value, _path = worst_stack(image, root, recursion)
        normal = max(normal, value)
    isr_values = []
    for root in image.isr_roots:
        value, _path = worst_stack(image, root, recursion)
        isr_values.append(EXCEPTION_FRAME + value)
    isr_values.sort(reverse=True)
    isr = sum(isr_values[:target.isr_nesting])
    stack = normal + isr
    report["normal"], report["isr"], report["stack"] = normal, isr, stack
    report["isr_roots"] = len(image.isr_roots)
    report["recursion"] = sorted(recursion)

    total = static + stack
    report["total"] = total
    ceiling = target.ram_limit if target.ram_limit is not None \
        else target.ram_bytes
    if total > ceiling:
        failures.append(f"{target.name}: RAM+stack {total} > ceiling {ceiling} "
                        f"by {total - ceiling} B")
    percent = total * 100.0 / target.ram_bytes
    report["percent"] = percent
    if percent > target.ram_usage_percent:
        if target.ram_target_deferred:
            report["deferred"] = target.ram_target_deferred
        else:
            failures.append(
                f"{target.name}: RAM+stack {total} is {percent:.1f}% > "
                f"{target.ram_usage_percent:.0f}% of {target.ram_bytes}")

    baseline = load_baseline()
    allow = {tuple(entry.rsplit(" ", 1)) for entry in target.allow_writable}
    used_allow = set()
    offenders = []
    for address, _size, symbol in image.symbols:
        owners = [(start, size, owner) for start, size, owner, _ in
                  image.intervals if start <= address < start + size]
        if len(owners) != 1:
            failures.append(f"{target.name}: {symbol} at 0x{address:08x} "
                            f"matches {len(owners)} placed input sections")
            continue
        owner = owners[0][2]
        archive = os.path.basename(owner).split("(", 1)[0]
        if archive in TOOLCHAIN_ARCHIVES:
            continue
        source = source_for(owner, symbol_map)
        identity = dwarf_sources.canonical(symbol)
        if source is None and dwarf_sources.is_lto_object(owner):
            source = dwarf_sources.pick(
                target.elf, symbol,
                lambda s: s.startswith("targets/") or is_vendor(s)
                or (s, identity) in baseline)
        if source is not None and (source, identity) in allow:
            used_allow.add((source, identity))
            continue
        if not attributable(source, identity, baseline):
            offenders.append((source or owner, symbol))
    report["offenders"] = offenders
    report["writable"] = len(image.symbols)
    if offenders:
        failures.append(f"{target.name}: {len(offenders)} writable symbols "
                        "outside targets/ or the baseline: "
                        + ", ".join(f"{s}/{n}" for s, n in offenders[:5]))
    unused = allow - used_allow
    if unused:
        failures.append(f"{target.name}: allow_writable entries unused: "
                        + ", ".join(f"{s}/{n}" for s, n in sorted(unused)))

    unresolved = sorted(((count, caller) for caller, count in
                         image.indirect.items()), reverse=True)
    report["indirect"] = unresolved
    report["indirect_total"] = sum(count for count, _ in unresolved)
    return failures, report


def print_report(image: Image, target: Target, report: dict) -> None:
    rom = report["rom"]
    print(f"TARGET {target.name}")
    rom_ceiling = target.rom_limit + target.rom_tolerance
    print(f"  ROM load span {rom} B / limit {target.rom_limit} B "
          f"+ tolerance {target.rom_tolerance} B "
          f"(headroom {rom_ceiling - rom} B)")
    if report.get("legacy_rom") is not None:
        print(f"  check_idis_firmware ROM {report['legacy_rom']} B "
              f"(delta {rom - report['legacy_rom']} B)")
    if image.bin_size is not None:
        print(f"  .bin size {image.bin_size} B (delta {rom - image.bin_size} B)")
    print(f"  static RAM {report['static']} B (.data {report['data']}, "
          f".bss {report['bss']}, unattributed padding {report['padding']})")
    print("  RAM by subsystem:")
    for source, size in report["breakdown"]:
        print(f"    {size:8d}  {source}")
    print(f"  worst-case stack {report['stack']} B "
          f"(main/reset {report['normal']}, ISR nesting {report['isr']} over "
          f"{report['isr_roots']} roots); RAM+stack {report['total']} B = "
          f"{report['percent']:.1f}% of {target.ram_bytes}")
    if "deferred" in report:
        print(f"  RAM target deferred to {report['deferred']} "
              f"(baseline {report['percent']:.1f}% > "
              f"{target.ram_usage_percent:.0f}%)")
    print(f"  unresolved_indirect_calls {report['indirect_total']}")
    for count, caller in report["indirect"]:
        print(f"    {count:3d}  {caller}")
    print(f"  unresolved_recursion_edges {len(report['recursion'])} "
          "(stack is a lower bound past these edges)")
    for caller, callee in report["recursion"]:
        print(f"    {caller} -> {callee}")
    print(f"  writable symbols {report['writable']}, outside targets/baseline "
          f"{len(report['offenders'])}")


def load_targets(config_path: Path, build_root: Path | None) -> list[Target]:
    config = tomllib.loads(config_path.read_text())
    settings = config.get("settings", {})
    root = build_root or Path(settings.get("build_root", "."))
    targets = []
    for entry in config.get("target", []):
        def resolve(key):
            value = entry.get(key)
            return root / value if value else None

        analysis = [root / path for path in entry.get("analysis", [])]
        targets.append(Target(
            name=entry["name"],
            elf=resolve("elf"),
            bin=resolve("bin"),
            map=resolve("map"),
            analysis=analysis,
            symbols=resolve("symbols"),
            rom_limit=entry["rom_limit"],
            rom_tolerance=int(entry.get(
                "rom_tolerance", settings.get("rom_tolerance", 0))),
            ram_bytes=entry["ram_bytes"],
            ram_usage_percent=float(entry.get(
                "ram_usage_percent", settings.get("ram_usage_percent", 80))),
            ram_limit=entry.get("ram_limit"),
            ram_target_deferred=entry.get("ram_target_deferred"),
            isr_nesting=int(entry.get(
                "isr_nesting", settings.get("isr_nesting", 2))),
            legacy_idis=bool(entry.get("legacy_idis", False)),
            ram_base=int(entry.get("ram_base",
                                   settings.get("ram_base", DEFAULT_RAM_BASE))),
            build_root=root,
            allow_writable=list(entry.get("allow_writable", [])),
        ))
    if not targets:
        raise BudgetError(f"{config_path}: no [[target]] entries")
    return targets


FAKE_OBJDUMP = """
Sections:
Idx Name          Size      VMA       LMA       File off  Algn
  0 .isr_vector   00000100  00000000  00000000  00001000  2**2
                  CONTENTS, ALLOC, LOAD, READONLY, DATA
  1 .text         00000400  00000100  00000100  00001100  2**2
                  CONTENTS, ALLOC, LOAD, READONLY, CODE
  2 .ARM.exidx    00000008  00000500  00000500  00001500  2**2
                  CONTENTS, ALLOC, LOAD, READONLY, DATA
  3 .data         00000010  20000000  00000508  00001600  2**2
                  CONTENTS, ALLOC, LOAD, DATA
  4 .bss          00000200  20000010  00000518  00001610  2**3
                  ALLOC
"""

FAKE_MAP = """
Linker script and memory map

.data           0x20000000       0x10
 .data.app_var
                0x20000000       0x10 targets/demo/app/main.c.obj
.bss            0x20000010      0x200
 .bss.clean
                0x20000010      0x100 targets/demo/app/main.c.obj
 .bss.rogue
                0x20000110      0x100 components/core/bus/nd_bus.c.obj
"""

FAKE_SU = "demo.c:1:1:main\t64\tstatic\ndemo.c:2:1:helper\t36\tstatic\n"

FAKE_CI = (
    'node: { title: "main" }\n'
    'node: { title: "helper" }\n'
    'edge: { sourcename: "main" targetname: "helper" }\n'
)

FAKE_SYMBOLS = """
Symbol table '.symtab' contains 3 entries:
   Num:    Value  Size Type    Bind   Vis      Ndx Name
     1: 20000010   256 OBJECT  LOCAL  DEFAULT    5 clean
     2: 20000110   256 OBJECT  LOCAL  DEFAULT    5 rogue
"""


def self_check() -> int:
    sections = parse_objdump_h(FAKE_OBJDUMP)
    intervals = parse_map(FAKE_MAP)
    frames, dynamic = parse_su(FAKE_SU)
    edges = parse_ci(FAKE_CI)
    symbols = [row for row in parse_readelf_symbols(FAKE_SYMBOLS)
               if row[0] >= DEFAULT_RAM_BASE]
    rom = load_span(sections)

    def image(normal_roots=("main",)):
        return Image("fixture", sections, intervals, symbols, frames, edges,
                     {}, dynamic, list(normal_roots), [],
                     bin_size=1304)

    def target(**overrides):
        values = dict(name="fixture", elf=Path("fixture.elf"),
                      map=Path("fixture.map"), analysis=[],
                      rom_limit=1304, ram_bytes=4096)
        values.update(overrides)
        return Target(**values)

    failures = []

    # 1. clean fixture: ROM 1304 == limit and bin, RAM+stack 628 << 80%.
    image_ok = image()
    image_ok.intervals = [row for row in intervals if "rogue" not in row[2]]
    image_ok.symbols = [symbols[0]]
    problems, report = evaluate(image_ok, target())
    if problems:
        failures.append("clean fixture was rejected: " + "; ".join(problems))

    # 2. ROM exceeds its ceiling by exactly one byte.
    problems, _ = evaluate(image_ok, target(rom_limit=1303))
    if not any("ROM 1304 > limit 1303" in message for message in problems):
        failures.append("ROM limit + 1 byte was accepted")

    # 3. RAM + worst stack exceeds 80% of RAM (absolute ceiling still passes).
    problems, _ = evaluate(image_ok, target(ram_bytes=512, ram_limit=4096))
    if not any("% > 80%" in message for message in problems):
        failures.append("RAM+stack over 80% was accepted")

    # 4. a writable .bss symbol owned by a non-target object.
    image_bad = image()
    problems, _ = evaluate(image_bad, target())
    if not any("writable symbols outside targets" in message
               for message in problems):
        failures.append("non-target writable .bss symbol was accepted")

    if rom != 1304:
        failures.append(f"fixture ROM span is {rom}, expected 1304")

    if failures:
        print("self-check failed: " + "; ".join(failures))
        return 1
    print("self-check ok (clean fixture + ROM+1B, RAM>80%, non-target .bss)")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--config", type=Path, default=CONFIG)
    parser.add_argument("--build-root", type=Path)
    parser.add_argument("--only", action="append", default=[],
                        metavar="NAME",
                        help="check only the named [[target]]; repeatable")
    parser.add_argument("--self-check", action="store_true",
                        help="run the positive and negative fixtures")
    args = parser.parse_args()

    if args.self_check:
        return self_check()

    try:
        targets = load_targets(args.config, args.build_root)
        if args.only:
            wanted = set(args.only)
            present = {target.name for target in targets}
            missing = sorted(wanted - present)
            if missing:
                raise BudgetError(f"unknown --only target(s): {', '.join(missing)}")
            targets = [target for target in targets if target.name in wanted]
        failures = []
        for target in targets:
            image = load_image(target)
            problems, report = evaluate(image, target)
            print_report(image, target, report)
            failures.extend(problems)
    except (BudgetError, OSError, subprocess.CalledProcessError) as error:
        print(f"check_elf_budgets: {error}")
        return 1

    if failures:
        print("\nFAIL")
        for failure in failures:
            print("  " + failure)
        return 1
    print("\nelf budgets ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
