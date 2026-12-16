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
import hashlib
import json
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
VENDOR_HINTS = ("infra/third_party/", "freertos-kernel", "threadx",
                "rt-thread", "rtthread", "/vendor/", "vendor/")
TOOLCHAIN_ARCHIVES = ("libc.a", "libgcc.a")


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
    frames: dict             # function -> .su/.ci frame bytes
    edges: dict              # caller -> set(callee)
    labels: dict             # function -> .ci node label
    func_names: set          # function names present in the linked ELF
    estimated: dict          # function -> frame measured from the ELF prologue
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
    task_roots: list = field(default_factory=list)
    ignore_ram_sections: list = field(default_factory=list)
    recursion_bounds: list = field(default_factory=list)
    task_context_frame: int = 0
    objdump: str | None = None


OBJDUMP_ROW = re.compile(
    r"^\s*\d+\s+(\S+)\s+([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+"
    r"([0-9a-fA-F]+)\s+([0-9a-fA-F]+)")
SYMBOL_ROW = re.compile(
    r"^\s*\d+:\s+([0-9a-fA-F]+)\s+(0x[0-9a-fA-F]+|\d+)\s+(\S+)\s+"
    r"\S+\s+\S+\s+(\S+)\s+(\S+)")
READELF_SECTION = re.compile(r"^\s*\[\s*(\d+)\]\s+(.*)$")
SECTION_HEADER = re.compile(r"^(\S+)\s+0x([0-9a-fA-F]+)\s+0x([0-9a-fA-F]+)")
PLACED = re.compile(
    r"^\s+(?:(\S+)\s+)?0x([0-9a-fA-F]+)\s+0x([0-9a-fA-F]+)\s+(\S.*?)\s*$")
CI_EDGE = re.compile(r'^edge: \{ sourcename: "([^"]+)" targetname: "([^"]+)"')
CI_NODE = re.compile(r'^node: \{ title: "([^"]+)" label: "([^"]*)"')
CI_FRAME = re.compile(r"(\d+) bytes \((static|dynamic|bounded|unbounded)\)")
DISASM_FUNC = re.compile(r"^[0-9a-f]+ <([^>]+)>:$")
DISASM_HEADER = re.compile(r"^([0-9a-f]+) <([^>]+)>:$")
INDIRECT = re.compile(r"\bblx\s+(r\d+|lr|ip|sl|fp)\b")
SECTION_W = re.compile(
    r"^\s*\[\s*\d+\]\s+(\S+)\s+\S+\s+([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+"
    r"([0-9a-fA-F]+)")


def objdump(name: str | None = None) -> str:
    """Per-target objdump for mixed-ISA build roots, else the ARM default."""
    if name:
        return name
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


PUSH_ROW = re.compile(r"^\s*[0-9a-f]+:\s*push\s*\{([^}]*)\}")
SUBSP_ROW = re.compile(r"^\s*[0-9a-f]+:\s*sub\s+sp,\s*#(\d+)")
PROLOGUE_KEEP = re.compile(r"^\s*[0-9a-f]+:\s*(?:movs?|movw|movt|nop)\b")


def parse_disasm_frames(text: str) -> tuple[dict, dict]:
    """Frame bytes from the function prologue when .ci omitted the node.

    Only the prologue up to the first instruction that is not a push, an sp
    subtraction or a register move is counted, so a mid-body push is never
    charged as an entry frame. A function with no recognised prologue gets 0.
    Also returns the same frame keyed by function address, so aliases such as
    SVC_Handler -> Default_Handler resolve to the code they point at.
    """
    frames = {}
    by_addr = {}
    addr = None
    name = None
    frame = 0
    for line in text.splitlines():
        header = DISASM_HEADER.match(line.strip())
        if header:
            if name is not None:
                frames[name] = frame
                if addr is not None:
                    by_addr[addr] = frame
            addr = int(header.group(1), 16)
            name = header.group(2)
            frame = 0
            continue
        if name is None:
            continue
        push = PUSH_ROW.match(line)
        if push is not None:
            regs = [reg for reg in push.group(1).split(",") if reg.strip()]
            frame += 4 * len(regs)
            continue
        subs = SUBSP_ROW.match(line)
        if subs is not None:
            frame += int(subs.group(1))
            continue
        if PROLOGUE_KEEP.match(line):
            continue
        frames[name] = frame
        if addr is not None:
            by_addr[addr] = frame
        name = None
    if name is not None:
        frames[name] = frame
        if addr is not None:
            by_addr[addr] = frame
    return frames, by_addr


def parse_number(text: str) -> int:
    return int(text, 16) if text.lower().startswith("0x") else int(text, 10)


def parse_readelf_sections(text: str) -> dict[str, int]:
    """Section index -> flags string (readelf -SW, wide rows)."""
    flags = {}
    for line in text.splitlines():
        match = READELF_SECTION.match(line)
        if match is None:
            continue
        fields = match.group(2).split()
        # Name Type Address Off Size ES Flg Lk Inf Al
        if len(fields) < 7:
            continue
        # The flags column sits after the entry-size column; a missing ES
        # shifts it, so scan from the right for a run of flag letters.
        flag = next((item for item in fields[5:]
                     if item and all(ch in "WAXMSEGILOCDRT" for ch in item)),
                    "")
        flags[int(match.group(1))] = flag
    return flags


def writable_section_names(text: str) -> set[str]:
    names = set()
    for line in text.splitlines():
        match = READELF_SECTION.match(line)
        if match is None:
            continue
        fields = match.group(2).split()
        if len(fields) < 7:
            continue
        flag = next((item for item in fields[5:]
                     if item and all(ch in "WAXMSEGILOCDRT" for ch in item)),
                    "")
        if "W" in flag and "A" in flag:
            names.add(fields[0])
    return names


def parse_readelf_symbols(text: str,
                          writable: dict[int, str] | None = None
                          ) -> list[tuple[int, int, str]]:
    symbols = []
    for line in text.splitlines():
        match = SYMBOL_ROW.match(line)
        if match is None or match.group(3) != "OBJECT":
            continue
        ndx = match.group(4)
        if writable is not None:
            if not ndx.isdigit() or "W" not in writable.get(int(ndx), ""):
                continue
        symbols.append((int(match.group(1), 16), parse_number(match.group(2)),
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


def alias_estimated_frames(text: str, frames: dict, estimated: dict) -> None:
    """Charge folded aliases with the frame of the symbol they share an
    address with. GCC folds identical static functions (for example the two
    IPC barriers) into one body and emits the disassembly under one name; the
    other alias still appears in the ELF symbol table and in .ci edges."""
    by_addr = defaultdict(list)
    for line in text.splitlines():
        match = SYMBOL_ROW.match(line)
        if match is None or match.group(3) not in ("FUNC", "OBJECT"):
            continue
        by_addr[int(match.group(1), 16)].append(match.group(5))
    for names in by_addr.values():
        known = [name for name in names
                 if name in frames or name in estimated]
        if not known:
            continue
        size = max(frames.get(name, estimated.get(name, 0))
                   for name in known)
        for name in names:
            if name not in frames and name not in estimated:
                estimated[name] = size


def parse_map(text: str,
              writable: set[str] | None = None
              ) -> list[tuple[int, int, str, str]]:
    intervals = []
    current = None
    started = False
    allowed = writable if writable is not None else {".data", ".bss"}
    for line in text.splitlines():
        if not started:
            started = line.startswith("Linker script and memory map")
            continue
        header = SECTION_HEADER.match(line)
        if header is not None and not line[0].isspace():
            current = header.group(1) if header.group(1) in allowed else None
            continue
        if line and not line[0].isspace():
            # An output section with no address/size on its header line (the
            # NOLOAD shared IPC bank) still opens a section; a bare name
            # selects it, any other structural line closes the previous one.
            token = line.strip()
            if token and " " not in token and token in allowed:
                current = token
            else:
                current = None
            continue
        if not line or current is None:
            continue
        placed = PLACED.match(line)
        if placed is None or placed.group(1) == "*fill*":
            continue
        intervals.append((int(placed.group(2), 16), int(placed.group(3), 16),
                          placed.group(4), current, placed.group(1)))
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


def parse_ci(text: str) -> tuple[dict, dict, set, dict]:
    edges = defaultdict(set)
    frames = {}
    dynamic = set()
    labels = {}
    for line in text.splitlines():
        node = CI_NODE.match(line)
        if node:
            name = node.group(1).rsplit(":", 1)[-1]
            label = node.group(2)
            labels.setdefault(name, label)
            frame = CI_FRAME.search(label)
            if frame:
                size = int(frame.group(1))
                frames[name] = max(frames.get(name, 0), size)
                if frame.group(2) == "dynamic":
                    dynamic.add(name)
            continue
        match = CI_EDGE.match(line)
        if match:
            caller = match.group(1).rsplit(":", 1)[-1]
            callee = match.group(2).rsplit(":", 1)[-1]
            edges[caller].add(callee)
    return edges, frames, dynamic, labels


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


TOP_LEVEL = ("targets", "components", "domains", "infra", "tests", "products")


def normalize_source(path: str) -> str:
    """Repo-relative form of a map or DWARF path from any checkout root."""
    parts = path.replace("\\", "/").split("/")
    for index, part in enumerate(parts):
        if part in TOP_LEVEL:
            return "/".join(parts[index:])
    return path


def source_for(owner: str, symbol_map: dict[str, str]) -> str | None:
    if owner in symbol_map:
        return normalize_source(symbol_map[owner])
    path = normalize_source(owner)
    if path.startswith(TOP_LEVEL):
        return re.sub(r"\.(?:obj|o)$", "", path)
    if "freertos-kernel" in owner.lower():
        return "infra/third_party/freertos/" + os.path.basename(owner)
    lowered_owner = owner.lower()
    if "rt-thread" in lowered_owner or "rtthread" in lowered_owner:
        return "infra/third_party/rtthread/" + os.path.basename(owner)
    if "threadx" in owner.lower():
        return "infra/third_party/threadx/" + os.path.basename(owner)
    return None


def is_vendor(source: str) -> bool:
    lowered = source.lower()
    return any(hint in lowered for hint in VENDOR_HINTS)


def load_analysis(target: Target) -> tuple[dict, set, dict, dict]:
    frames = {}
    dynamic = set()
    edges = defaultdict(set)
    labels = {}
    analysis_files = 0
    for directory in target.analysis:
        if not directory.is_dir():
            raise BudgetError(f"{directory}: missing analysis directory")
        su_paths = sorted(directory.rglob("*.su"))
        missing = [path for path in su_paths
                   if not path.with_suffix(".ci").is_file()]
        if missing:
            raise BudgetError(
                f"{target.name}: {len(missing)} of {len(su_paths)} .su files "
                f"have no sibling .ci (first: {missing[0]}); the call graph "
                "would silently under-report the worst-case stack")
        for path in su_paths:
            analysis_files += 1
            found, bad = parse_su(path.read_text(errors="replace"))
            dynamic |= bad
            for name, size in found.items():
                frames[name] = max(frames.get(name, 0), size)
        for path in directory.rglob("*.ci"):
            analysis_files += 1
            found_edges, found_frames, bad, found_labels = parse_ci(
                path.read_text(errors="replace"))
            dynamic |= bad
            labels.update({k: v for k, v in found_labels.items()
                           if k not in labels})
            for name, size in found_frames.items():
                frames[name] = max(frames.get(name, 0), size)
            for caller, callees in found_edges.items():
                edges[caller] |= callees
    if analysis_files == 0:
        raise BudgetError(
            f"{target.name}: no .su/.ci analysis files under "
            + ", ".join(str(d) for d in target.analysis))
    return frames, dynamic, edges, labels


def load_image(target: Target) -> Image:
    elf = target.elf
    if not elf.is_file():
        raise BudgetError(f"{elf}: missing ELF")
    if not target.map.is_file():
        raise BudgetError(f"{target.map}: missing linker map")
    dumper = objdump(target.objdump)
    dump = subprocess.run([dumper, "-h", str(elf)], capture_output=True,
                          text=True, errors="replace", check=True)
    sections = parse_objdump_h(dump.stdout)
    if not sections:
        raise BudgetError(f"{elf}: objdump found no sections")
    header_text = subprocess.run(
        [readelf(), "-SW", str(elf)], capture_output=True, text=True,
        errors="replace", check=True).stdout
    section_flags = parse_readelf_sections(header_text)
    writable_names = writable_section_names(header_text)
    symbols_text = subprocess.run(
        [readelf(), "-sW", str(elf)], capture_output=True, text=True,
        errors="replace", check=True).stdout
    symbols = parse_readelf_symbols(symbols_text, section_flags)
    funcs = parse_readelf_funcs(symbols_text)
    disasm = subprocess.run(
        [dumper, "-d", "--no-show-raw-insn", str(elf)],
        capture_output=True, text=True, errors="replace", check=True).stdout
    indirect = parse_objdump_d(disasm)
    estimated, estimated_by_addr = parse_disasm_frames(disasm)
    frames, dynamic, edges, labels = load_analysis(target)
    alias_estimated_frames(symbols_text, frames, estimated)

    intervals = parse_map(target.map.read_text(errors="replace"),
                          writable_names)
    data = elf.read_bytes()
    vector = next((s for s in sections
                   if s.name in (".isr_vector", ".vectors")), None)
    normal_roots, isr_roots = ["main"], []
    if vector is not None:
        offset = None
        for line in header_text.splitlines():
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
    name_addr = {name: address for address, name in funcs.items()}
    for root in list(normal_roots) + list(isr_roots):
        if root in frames or root in edges or root in estimated:
            continue
        address = name_addr.get(root)
        if address is not None:
            for candidate in (address, address & ~1):
                if candidate in estimated_by_addr:
                    estimated[root] = estimated_by_addr[candidate]
                    break

    legacy = None
    if target.legacy_idis:
        legacy_sections = idis_firmware.elf_sections(str(elf))
        data_lma = idis_firmware.load_address(dumper, str(elf), ".data")
        legacy = idis_firmware.rom_load_span(legacy_sections, data_lma)

    return Image(target.name, sections, intervals, symbols, frames, edges,
                 labels, set(funcs.values()), estimated, indirect, dynamic,
                 normal_roots, isr_roots,
                 target.bin.stat().st_size if target.bin else None, legacy)


def load_span(sections: list[Section]) -> int:
    loaded = [s for s in sections if s.size and "ALLOC" in s.flags
              and "CONTENTS" in s.flags]
    if not loaded:
        raise BudgetError("no allocated PROGBITS section")
    start = min(s.lma for s in loaded)
    end = max(s.lma + s.size for s in loaded)
    return end - start


def ram_totals(sections: list[Section],
               ignore: list | tuple = ()) -> tuple[int, int]:
    """(initialized, zero-filled) bytes of every allocatable writable section.

    Sections named in a target's ignore_ram_sections are excluded only when
    the configuration documents why they are outside the image RAM (for the
    dual-core AMP targets, the shared IPC SRAM bank). A rogue writable
    section the configuration does not name is always charged.
    """
    writable = [s for s in sections
                if "ALLOC" in s.flags and "READONLY" not in s.flags
                and s.name not in ignore]
    data = sum(s.size for s in writable if "CONTENTS" in s.flags)
    bss = sum(s.size for s in writable if "CONTENTS" not in s.flags)
    return data, bss


def canonical_frames(frames: dict) -> dict:
    index = defaultdict(list)
    for name, size in frames.items():
        index[dwarf_sources.canonical(name)].append(size)
    return index


def frame_size(image: Image, name: str, index: dict) -> int | None:
    if name in image.frames:
        return image.frames[name]
    sizes = index.get(dwarf_sources.canonical(name))
    if sizes:
        return max(sizes)
    return image.estimated.get(name)


def label_is_external(label: str | None) -> bool:
    if label is None:
        return False
    if "<built-in>" in label or "Indirect Call" in label:
        return True
    for line in label.split("\\n"):
        text = line.strip()
        if text.startswith("/") and ("/sys-include/" in text
                                     or text.startswith("/opt/")):
            return True
    return False


def worst_stack(image: Image, root: str, recursion: set, index: dict,
                missing: set, estimated_used: set,
                bounds: dict | None = None,
                unbounded: set | None = None) -> tuple[int, list[str]]:
    edges = image.edges
    bounds = bounds or {}
    unbounded = unbounded if unbounded is not None else set()

    def walk(name: str, stack: tuple) -> tuple[int, list[str]]:
        frame = frame_size(image, name, index)
        if frame is None:
            missing.add(name)
            frame = 0
        elif name not in image.frames \
                and dwarf_sources.canonical(name) not in index:
            estimated_used.add(name)
        best, path = frame, [name]
        for callee in sorted(edges.get(name, ())):
            if callee in stack or callee == name:
                if os.environ.get("CHECK_ELF_DEBUG"):
                    print(f"RECURSION {name} -> {callee} via {' > '.join(stack)}")
                key = f"{name} -> {callee}"
                depth = bounds.get(key)
                child = frame_size(image, callee, index)
                if child is None:
                    missing.add(callee)
                    child = 0
                elif callee not in image.frames \
                        and dwarf_sources.canonical(callee) not in index \
                        and callee in image.estimated:
                    estimated_used.add(callee)
                if depth is None:
                    unbounded.add(key)
                    sub = child
                else:
                    recursion.add(key)
                    sub = max(depth - 1, 0) * child
                subpath = [callee]
                # The current frame stays; only the re-entry charge is added.
                total = frame + sub
            else:
                sub, subpath = walk(callee, stack + (name,))
                total = frame + sub
            if total > best:
                best, path = total, [name] + subpath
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

    data, bss = ram_totals(image.sections, target.ignore_ram_sections)
    static = data + bss
    report["data"], report["bss"], report["static"] = data, bss, static

    baseline = load_baseline()
    symbol_map = load_symbol_map(target.symbols)
    breakdown = defaultdict(int)
    attributed = 0
    def bucket(source: str) -> str:
        return "/".join(source.split("/")[:2])

    for start, size, owner, _section, input_name in image.intervals:
        if _section in target.ignore_ram_sections:
            # The shared IPC bank is NOLOAD and outside the image RAM; it is
            # not part of data/bss, so it must not appear in the breakdown or
            # turn the padding negative.
            continue
        source = source_for(owner, symbol_map)
        if source is None and dwarf_sources.is_lto_object(owner):
            name = input_name.rsplit(".", 1)[-1] if input_name else ""
            if name in ("bss", "data", ""):
                # LTO merged the partition's writable data into one section;
                # attribute its symbols through DWARF instead of charging /tmp.
                leftover = size
                for address, sym_size, symbol in image.symbols:
                    if not (start <= address < start + size):
                        continue
                    identity = dwarf_sources.canonical(symbol)
                    found = dwarf_sources.pick(
                        target.elf, symbol,
                        lambda s: s.startswith("targets/") or is_vendor(s)
                        or (s, identity) in baseline)
                    if found is not None:
                        breakdown[bucket(normalize_source(found))] += sym_size
                        leftover -= sym_size
                breakdown[bucket(owner)] += leftover
                attributed += size
                continue
            identity = dwarf_sources.canonical(name)
            source = dwarf_sources.pick(
                target.elf, name,
                lambda s: s.startswith("targets/") or is_vendor(s)
                or (s, identity) in baseline)
            if source is not None:
                source = normalize_source(source)
        source = source or owner
        breakdown[bucket(source)] += size
        attributed += size
    report["breakdown"] = sorted(breakdown.items(), key=lambda item: -item[1])
    report["padding"] = static - attributed

    if image.dynamic_frames:
        failures.append(f"{target.name}: unbounded dynamic stack in "
                        + ", ".join(sorted(image.dynamic_frames)))

    index = canonical_frames(image.frames)
    missing = set()
    estimated_used = set()
    recursion = set()
    unbounded = set()
    bounds = {entry["edge"]: int(entry.get("depth", 1))
              for entry in target.recursion_bounds}
    normal = 0
    for root in image.normal_roots:
        if (root not in image.frames and root not in image.edges
                and root not in image.estimated):
            raise BudgetError(
                f"{target.name}: normal root {root} has no call-graph data")
        value, _path = worst_stack(image, root, recursion, index, missing,
                                   estimated_used, bounds, unbounded)
        if os.environ.get("CHECK_ELF_DEBUG"):
            print(f"PATH {root} = {value}: {' > '.join(_path)}")
        normal = max(normal, value)
    isr_values = []
    for root in image.isr_roots:
        if (root not in image.frames and root not in image.edges
                and root not in image.estimated):
            raise BudgetError(
                f"{target.name}: ISR root {root} has no call-graph data")
        value, _path = worst_stack(image, root, recursion, index, missing,
                                   estimated_used, bounds, unbounded)
        isr_values.append(EXCEPTION_FRAME + value)
    unresolved = []
    for name in sorted(missing):
        if label_is_external(image.labels.get(name)):
            continue
        if name not in image.func_names:
            continue  # inlined or eliminated: no out-of-line frame exists
        unresolved.append(name)
    if unresolved:
        failures.append(
            f"{target.name}: reachable functions without a stack frame: "
            + ", ".join(unresolved[:8]))
    isr_values.sort(reverse=True)
    isr = sum(isr_values[:target.isr_nesting])
    stack = normal + isr
    report["normal"], report["isr"], report["stack"] = normal, isr, stack
    report["isr_roots"] = len(image.isr_roots)
    report["estimated"] = sorted(
        (name, image.estimated[name]) for name in estimated_used)
    report["recursion"] = sorted(recursion)
    report["recursion_bounds"] = {
        entry["edge"]: (int(entry.get("depth", 1)),
                        entry.get("reason", ""))
        for entry in target.recursion_bounds}
    report["unbounded"] = sorted(unbounded)
    if unbounded:
        failures.append(
            f"{target.name}: unbounded recursion edges: "
            + ", ".join(sorted(unbounded)))

    tasks = []
    for entry in target.task_roots:
        root = entry.get("root")
        symbol = entry.get("stack_symbol", root + "_stack")
        size = next((size for _address, size, name in image.symbols
                     if name == symbol), None)
        if size is None:
            raise BudgetError(
                f"{target.name}: task stack symbol {symbol} not found")
        if (root not in image.frames and root not in image.edges
                and root not in image.estimated):
            raise BudgetError(
                f"{target.name}: task root {root} has no call-graph data")
        value, _path = worst_stack(image, root, recursion, index, missing,
                                   estimated_used, bounds, unbounded)
        if os.environ.get("CHECK_ELF_DEBUG"):
            print(f"PATH {root} = {value}: {' > '.join(_path)}")
        required = value + target.task_context_frame
        tasks.append((root, value, symbol, size, target.task_context_frame))
        if required > size:
            failures.append(
                f"{target.name}: task {root} needs {required} B "
                f"(path {value} + context {target.task_context_frame}) "
                f"> {symbol} {size} B")
    report["tasks"] = tasks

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

    allow = {tuple(entry.rsplit(" ", 1)) for entry in target.allow_writable}
    used_allow = set()
    offenders = []
    for address, _size, symbol in image.symbols:
        owners = [(start, size, owner)
                  for start, size, owner, _section, _input in image.intervals
                  if start <= address < start + size]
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
            if source is not None:
                source = normalize_source(source)
        if source is not None and (source, identity) in allow:
            used_allow.add((source, identity))
            continue
        if not attributable(source, identity, baseline):
            offenders.append((source or owner, symbol))
        elif source is not None and (source, identity) in baseline:
            report.setdefault("baseline_used", set()).add((source, identity))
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
    for root, value, symbol, size, context in report.get("tasks", []):
        print(f"  task {root}: stack {value} + {context} B context / {size} B "
              f"({symbol}, headroom {size - value - context} B)")
    print(f"  unresolved_indirect_calls {report['indirect_total']}")
    for count, caller in report["indirect"]:
        print(f"    {count:3d}  {caller}")
    for name, size in sorted(report.get("estimated", [])):
        print(f"  frame from ELF prologue: {name} = {size} B")
    print(f"  recursion edges {len(report['recursion'])} bounded, "
          f"{len(report.get('unbounded', []))} unbounded")
    for edge in report["recursion"]:
        depth, reason = report["recursion_bounds"].get(edge, (1, ""))
        print(f"    {edge} x{depth}: {reason}")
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
            task_roots=list(entry.get("task_stack", [])),
            ignore_ram_sections=list(entry.get("ignore_ram_sections", [])),
            recursion_bounds=list(entry.get("recursion_bounds", [])),
            task_context_frame=int(entry.get("task_context_frame", 0)),
            objdump=entry.get("objdump", settings.get("objdump")),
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
    'node: { title: "main" label: "main\\nroot/targets/demo/main.c:1:1'
    '\\n64 bytes (static)" }\n'
    'node: { title: "helper" label: "helper\\nroot/targets/demo/main.c:2:1'
    '\\n36 bytes (static)" }\n'
    'edge: { sourcename: "main" targetname: "helper" }\n'
)

FAKE_SYMBOLS_HEX = """
Symbol table '.symtab' contains 2 entries:
   Num:    Value  Size Type    Bind   Vis      Ndx Name
     1: 20000010  0x100 OBJECT  LOCAL  DEFAULT    5 clean
"""

FAKE_SECTIONS = """
  [ 3] .data            PROGBITS        20000000 001000 000010 00  WA  0   0  4
  [ 5] .bss             NOBITS          20000010 001010 000200 00  WA  0   0  8
  [ 6] .ccmram          NOBITS          20040000 002010 000100 00  WA  0   0  4
"""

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
    edges, ci_frames, ci_dynamic, ci_labels = parse_ci(FAKE_CI)
    for name, size in ci_frames.items():
        frames[name] = max(frames.get(name, 0), size)
    dynamic |= ci_dynamic
    symbols = [row for row in parse_readelf_symbols(FAKE_SYMBOLS)
               if row[0] >= DEFAULT_RAM_BASE]
    rom = load_span(sections)

    def image(normal_roots=("main",)):
        return Image("fixture", sections, intervals, symbols, frames, edges,
                     ci_labels, set(frames), {}, {}, dynamic,
                     list(normal_roots), [], bin_size=1304)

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

    hex_symbols = parse_readelf_symbols(FAKE_SYMBOLS_HEX)
    if hex_symbols != [(0x20000010, 0x100, "clean")]:
        failures.append("hex symbol size was not parsed: " + repr(hex_symbols))

    # GitHub Actions checks FreeRTOS out as lowercase freertos-kernel; vendor
    # classification must not depend on the checkout's capitalization.
    lowercase_freertos = "/home/runner/work/_temp/freertos-kernel/tasks.c"
    if not is_vendor(lowercase_freertos):
        failures.append("lowercase freertos-kernel path was not vendor")
    if source_for(lowercase_freertos, {}) != "infra/third_party/freertos/tasks.c":
        failures.append("lowercase freertos-kernel path was not normalized")
    for path in ("/work/rt-thread-5.1.0/src/thread.c",
                 "/work/rtthread-5.1.0/src/thread.c"):
        if not is_vendor(path):
            failures.append(f"rt-thread kernel path was not vendor: {path}")
        if source_for(path, {}) != "infra/third_party/rtthread/thread.c":
            failures.append(f"rt-thread kernel path was not normalized: {path}")

    section_flags = parse_readelf_sections(FAKE_SECTIONS)
    in_ccmram = [row for row in parse_readelf_symbols(
        "  1: 20040000 0x100 OBJECT LOCAL DEFAULT 6 x", section_flags)]
    if in_ccmram != [(0x20040000, 0x100, "x")]:
        failures.append("a writable non-.bss section symbol was not classified")
    if writable_section_names(FAKE_SECTIONS) != {".data", ".bss", ".ccmram"}:
        failures.append("writable section names are incomplete")

    # LTO .ci node frames are parsed from the label.
    if ci_frames.get("main") != 64 or ci_frames.get("helper") != 36:
        failures.append("LTO .ci node frame sizes were not parsed")

    # A reachable root without call-graph data fails closed.
    empty_image = image()
    empty_image.frames = {}
    empty_image.edges = {}
    empty_image.estimated = {}
    try:
        evaluate(empty_image, target())
        failures.append("an empty call graph was accepted")
    except BudgetError:
        pass

    # An empty analysis directory is a load-time error.
    import tempfile
    with tempfile.TemporaryDirectory() as empty_dir:
        empty_target = target(analysis=[Path(empty_dir)],
                              elf=Path("fixture.elf"), map=Path("fixture.map"))
        try:
            load_analysis(empty_target)
            failures.append("an empty analysis directory was accepted")
        except BudgetError:
            pass

    # A .su without its sibling .ci fails closed: ccache can drop .ci files.
    with tempfile.TemporaryDirectory() as half_dir:
        (Path(half_dir) / "foo.su").write_text(FAKE_SU)
        try:
            load_analysis(target(analysis=[Path(half_dir)]))
            failures.append("a .su without its .ci sibling was accepted")
        except BudgetError as error:
            if ".ci" not in str(error):
                failures.append("the missing-.ci error did not name .ci")

    # Recursion fails closed unless the edge is bounded.
    loop_image = image()
    loop_image.edges = {"main": {"main"}}
    problems, _ = evaluate(loop_image, target())
    if not any("unbounded recursion" in message for message in problems):
        failures.append("an unbounded recursion cycle was accepted")
    problems, _ = evaluate(loop_image, target(recursion_bounds=[
        {"edge": "main -> main", "depth": 1}]))
    if any("unbounded recursion" in message for message in problems):
        failures.append("a bounded recursion edge was still rejected")

    # A task path that overflows its linked stack array fails.
    task_image = image(normal_roots=("main",))
    task_image.frames = {"main": 16, "app_task": 100}
    task_image.edges = {}
    task_image.symbols = [(0x20000000, 64, "app_stack")]
    problems, _ = evaluate(task_image, target(task_roots=[
        {"root": "app_task", "stack_symbol": "app_stack"}],
        task_context_frame=64))
    if not any("task app_task needs 164 B" in message for message in problems):
        failures.append("a task stack overflow was accepted")

    if failures:
        print("self-check failed: " + "; ".join(failures))
        return 1
    print("self-check ok (clean, ROM+1B, RAM>80%, non-target .bss, hex size, "
          "writable section, LTO .ci, empty analysis, missing .ci sibling, "
          "recursion, task stack)")
    return 0


def git_head() -> str | None:
    try:
        return subprocess.check_output(
            ["git", "-C", str(ROOT), "rev-parse", "HEAD"],
            stderr=subprocess.DEVNULL).decode().strip()
    except (OSError, subprocess.CalledProcessError):
        return None


def elf_digest(path: Path) -> str:
    digest = hashlib.sha256()
    with open(path, "rb") as handle:
        for block in iter(lambda: handle.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def budget_json(target: Target, report: dict) -> dict:
    return {
        "elf_sha256": elf_digest(target.elf),
        "rom_span": report["rom"],
        "rom_limit": target.rom_limit,
        "rom_tolerance": target.rom_tolerance,
        "static_ram": report["static"],
        "worst_stack": report["stack"],
        "total_ram": report["total"],
        "ram_percent": round(report["percent"], 1),
        "task_stacks": [
            {"root": root, "bytes": value, "stack_symbol": symbol,
             "stack_bytes": size, "context_frame": context}
            for root, value, symbol, size, context in report["tasks"]
        ],
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--config", type=Path, default=CONFIG)
    parser.add_argument("--build-root", type=Path)
    parser.add_argument("--json", type=Path, metavar="FILE",
                        help="write the measured budget details as JSON")
    parser.add_argument("--only", action="append", default=[],
                        metavar="NAME",
                        help="check only the named [[target]]; repeatable")
    parser.add_argument("--self-check", action="store_true",
                        help="run the positive and negative fixtures")
    args = parser.parse_args()

    if args.self_check:
        return self_check()
    if self_check() != 0:
        return 1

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
        baseline_used = set()
        measured = {}
        for target in targets:
            image = load_image(target)
            problems, report = evaluate(image, target)
            print_report(image, target, report)
            failures.extend(problems)
            baseline_used |= report.get("baseline_used", set())
            measured[target.name] = budget_json(target, report)
        if not args.only:
            stale = load_baseline() - baseline_used
            if stale:
                failures.append(
                    "stale user_alloc_baseline entries: "
                    + ", ".join(f"{source}/{symbol}"
                                for source, symbol in sorted(stale)))
    except (BudgetError, OSError, subprocess.CalledProcessError) as error:
        print(f"check_elf_budgets: {error}")
        return 1

    if failures:
        print("\nFAIL")
        for failure in failures:
            print("  " + failure)
        return 1
    if args.json:
        payload = {"git_head": git_head(), "targets": measured}
        args.json.parent.mkdir(parents=True, exist_ok=True)
        args.json.write_text(json.dumps(payload, indent=2, sort_keys=True) + "\n")
    print("\nelf budgets ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
