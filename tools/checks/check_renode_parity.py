#!/usr/bin/env python3
"""Static address parity between the Renode profiles and the real ARM ELFs.

Every `.repl` and `.resc.in` under `tests/platform/renode/` is parsed and
checked against the build it is meant to drive:

* the machine flash/SRAM base and size match the product linker regions;
* every loaded ARM ELF's program segments stay inside those regions;
* the script reset PC matches the ELF entry point, and SP/VectorTableOffset
  match the SRAM top and flash base;
* the Profile M module entry, fault and alive addresses match product.toml
  [modules] and the core0 RAM map.

Any drift fails. The self-check runs on every invocation: it parses a fixture
Repl and proves a drifted base, a load span leaving its region and a wrong
entry point are rejected. Missing build artifacts are failures, not skips:
a profile means nothing without the ELF it is supposed to run.
"""
from __future__ import annotations

import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

try:
    import tomllib
except ModuleNotFoundError:  # Python 3.10
    import tomli as tomllib

ROOT = Path(__file__).resolve().parents[2]
RENODE_DIR = ROOT / "tests/platform/renode"
RUNNER = ROOT / "tools/checks/check_renode_modules.py"
STM32U5_LINKER = ROOT / "infra/soc/st/stm32u5/stm32u5.ld"
ARC_CORE0_LINKER = (
    ROOT / "targets/edge_ai/arc_diag_node/board/mcxn947_core0.ld")
ARC_PRODUCT = ROOT / "targets/edge_ai/arc_diag_node/product.toml"
PARTITION_A = ROOT / "components/mod_abi/profile_s/partition_a.ld"
PARTITION_B = ROOT / "components/mod_abi/profile_s/partition_b.ld"

# A profile that is not listed here is a failure: a new script must state
# which real artifact it drives before the gate can check it.
REGISTERED = {
    "stm32u5_smoke.repl",
    "stm32u5_smoke.resc.in",
    "profile_s.resc.in",
    "profile_m_mpu.resc.in",
}

MEMORY = re.compile(
    r"(?P<name>[A-Za-z_]\w*)\s*:\s*Memory\.MappedMemory\s+@\s*sysbus\s+"
    r"0x(?P<base>[0-9A-Fa-f]+)\s*\n\s*size:\s*0x(?P<size>[0-9A-Fa-f]+)")
INLINE = re.compile(
    r'machine LoadPlatformDescriptionFromString "(?P<body>(?:\\.|[^"\\])*)"',
    re.DOTALL)
CPU_PC = re.compile(r"cpu PC 0x(?P<value>[0-9A-Fa-f]+)")
CPU_SP = re.compile(r"cpu SP 0x(?P<value>[0-9A-Fa-f]+)")
VECTOR = re.compile(r"cpu VectorTableOffset 0x(?P<value>[0-9A-Fa-f]+)")
LINKER_REGION = re.compile(
    r"(?P<name>FLASH|RAM)\s*\([^)]*\)\s*:\s*ORIGIN\s*=\s*"
    r"(?P<origin>0x[0-9A-Fa-f]+)\s*,\s*LENGTH\s*=\s*(?P<length>\d+[KMG]?)")
ENTRY = re.compile(r"Entry point address:\s+0x([0-9A-Fa-f]+)")
LOAD_LINE = re.compile(r"^\s*LOAD\s")


class ParityError(Exception):
    pass


def read_text(path: Path) -> str:
    if not path.is_file():
        raise ParityError(f"missing file: {path}")
    return path.read_text(encoding="utf-8")


def size_bytes(text: str) -> int:
    suffix = text[-1]
    if suffix in "KMG":
        scale = {"K": 1024, "M": 1024 * 1024, "G": 1024 ** 3}[suffix]
        return int(text[:-1]) * scale
    return int(text)


def parse_memory_map(text: str) -> dict[str, tuple[int, int]]:
    regions: dict[str, tuple[int, int]] = {}
    for match in MEMORY.finditer(text):
        name = match.group("name").lower()
        base = int(match.group("base"), 16)
        size = int(match.group("size"), 16)
        if name == "flash":
            regions["flash"] = (base, size)
        elif name in ("ram", "sram"):
            regions["ram"] = (base, size)
        elif name == "shared":
            regions["shared"] = (base, size)
    if "flash" not in regions or "ram" not in regions:
        raise ParityError("machine description has no flash and RAM regions")
    return regions


def machine_map(script: Path, text: str) -> dict[str, tuple[int, int]]:
    inline = INLINE.search(text)
    if inline is not None:
        return parse_memory_map(inline.group("body"))
    if "LoadPlatformDescription @{{REPL}}" in text:
        repl = script.with_name(script.name.replace(".resc.in", ".repl"))
        return parse_memory_map(read_text(repl))
    if "LoadPlatformDescription @" in text:
        referenced = re.search(r"LoadPlatformDescription @(?P<path>\S+)", text)
        return parse_memory_map(read_text(ROOT / referenced.group("path")))
    raise ParityError(f"{script.name}: no machine description found")


def parse_linker_region(text: str, name: str) -> tuple[int, int]:
    for match in LINKER_REGION.finditer(text):
        if match.group("name") == name:
            return (int(match.group("origin"), 16),
                    size_bytes(match.group("length")))
    raise ParityError(f"linker script has no {name} region")


def compare_map_to_linker(memory: dict[str, tuple[int, int]],
                          linker_text: str) -> list[str]:
    errors = []
    flash = parse_linker_region(linker_text, "FLASH")
    ram = parse_linker_region(linker_text, "RAM")
    if memory["flash"] != flash:
        errors.append(
            f"flash map {memory['flash'][0]:#x}/{memory['flash'][1]:#x} does "
            f"not match linker {flash[0]:#x}/{flash[1]:#x}")
    if memory["ram"] != ram:
        errors.append(
            f"RAM map {memory['ram'][0]:#x}/{memory['ram'][1]:#x} does not "
            f"match linker {ram[0]:#x}/{ram[1]:#x}")
    return errors


def readelf_binary() -> str:
    return os.environ.get("READELF", "readelf")


def elf_info(path: Path) -> tuple[int, list[dict]]:
    binary = readelf_binary()
    if shutil.which(binary) is None:
        raise ParityError(f"missing tool: {binary}")
    if not path.is_file():
        raise ParityError(f"missing ELF: {path}")
    header = subprocess.run([binary, "-h", str(path)], capture_output=True,
                            text=True, check=False)
    listing = subprocess.run([binary, "-lW", str(path)], capture_output=True,
                             text=True, check=False)
    if header.returncode != 0 or listing.returncode != 0:
        raise ParityError(f"readelf failed for {path}")
    entry_match = ENTRY.search(header.stdout)
    if entry_match is None:
        raise ParityError(f"{path}: no entry point")
    segments = []
    for line in listing.stdout.splitlines():
        if not LOAD_LINE.match(line):
            continue
        fields = line.split()
        segments.append({
            "paddr": int(fields[3], 16),
            "vaddr": int(fields[2], 16),
            "filesz": int(fields[4], 16),
            "memsz": int(fields[5], 16),
            "flags": " ".join(fields[6:-1]),
        })
    return int(entry_match.group(1), 16), segments


def inside(region: tuple[int, int], start: int, length: int) -> bool:
    base, size = region
    return base <= start and start + length <= base + size


def check_segments(name: str, segments: list[dict],
                   memory: dict[str, tuple[int, int]]) -> list[str]:
    errors = []
    flash = memory["flash"]
    writable = [memory[key] for key in ("ram", "shared") if key in memory]
    for segment in segments:
        if segment["filesz"] > 0:
            if not inside(flash, segment["paddr"], segment["filesz"]):
                errors.append(
                    f"{name}: load bytes {segment['paddr']:#x}+"
                    f"{segment['filesz']:#x} leave the flash map")
        if segment["memsz"] > 0:
            start = segment["vaddr"]
            end = start + segment["memsz"]
            regions = [flash] + writable
            if not any(base <= start and end <= base + size
                       for base, size in regions):
                errors.append(
                    f"{name}: memory span {start:#x}+{segment['memsz']:#x} "
                    "is outside the machine map")
    return errors


def check_entry(name: str, entry: int, script_pc: int | None) -> list[str]:
    if script_pc is None:
        return []
    if entry != script_pc:
        return [f"{name}: ELF entry {entry:#x} != script PC {script_pc:#x}"]
    return []


def check_sp(script_sp: int | None,
             memory: dict[str, tuple[int, int]]) -> list[str]:
    if script_sp is None:
        return []
    ram_base, ram_size = memory["ram"]
    if script_sp != ram_base + ram_size:
        return [f"script SP {script_sp:#x} != SRAM top "
                f"{ram_base + ram_size:#x}"]
    return []


def check_vector(script_vector: int | None,
                 memory: dict[str, tuple[int, int]]) -> list[str]:
    if script_vector is None:
        return []
    if script_vector != memory["flash"][0]:
        return [f"VectorTableOffset {script_vector:#x} != flash base "
                f"{memory['flash'][0]:#x}"]
    return []


def constant(text: str, value: str) -> int:
    if value not in text:
        raise ParityError(f"runner no longer contains {value}")
    return int(value, 16)


def check_profile_m(memory: dict[str, tuple[int, int]], runner: str,
                    linker: str, product: str, resident_elf: Path) -> list[str]:
    errors = compare_map_to_linker(memory, linker)
    module_entry = constant(runner, "0x00040001")
    fault_addr = constant(runner, "0x20004000")
    alive_addr = constant(runner, "0x20004004")
    modules = tomllib.loads(product)["modules"]
    align = modules["mpu_align_bytes"]
    base = modules["slot_flash_base"]
    bytes_ = modules["slot_flash_bytes"]
    if not inside(memory["flash"], base, bytes_):
        errors.append("module flash slots leave the machine flash map")
    if not inside(memory["ram"], modules["slot_ram_base"],
                  modules["slot_ram_bytes"] * modules["max_modules"]):
        errors.append("module RAM slots leave the machine RAM map")
    if module_entry & 1 == 0:
        errors.append("module entry is not a Thumb address")
    code = module_entry & ~1
    if not base <= code < base + bytes_:
        errors.append(f"module entry {module_entry:#x} is outside slot 0")
    if code % align != 0:
        errors.append(f"module entry {module_entry:#x} is not slot aligned")
    for name, address in (("fault", fault_addr), ("alive", alive_addr)):
        if not inside(memory["ram"], address, 4):
            errors.append(f"{name} marker {address:#x} is outside core0 RAM")
    entry, segments = elf_info(resident_elf)
    if not inside(memory["flash"], entry, 1):
        errors.append(f"resident entry {entry:#x} is outside the flash map")
    errors.extend(check_segments(str(resident_elf), segments, memory))
    return errors


def check_profile_s(memory: dict[str, tuple[int, int]],
                    profile_s_dir: Path, script_pc: int | None) -> list[str]:
    errors = []
    a_linker = read_text(PARTITION_A)
    b_linker = read_text(PARTITION_B)
    a_flash = parse_linker_region(a_linker, "FLASH")
    b_flash = parse_linker_region(b_linker, "FLASH")
    if memory["flash"][0] != a_flash[0]:
        errors.append("profile map flash base != Partition A flash base")
    if b_flash[0] != a_flash[0] + a_flash[1]:
        errors.append("Partition B does not start where Partition A ends")
    if memory["flash"][1] != a_flash[1] + b_flash[1]:
        errors.append("profile map flash size != A + B flash spans")
    a_ram = parse_linker_region(a_linker, "RAM")
    b_ram = parse_linker_region(b_linker, "RAM")
    for name, region in (("Partition A RAM", a_ram),
                         ("Partition B RAM", b_ram)):
        if not inside(memory["ram"], region[0], region[1]):
            errors.append(f"{name} leaves the machine RAM map")
    a_elf = profile_s_dir / "partition_a.elf"
    b_elf = profile_s_dir / "partition_b_v1.elf"
    a_entry, a_segments = elf_info(a_elf)
    b_entry, b_segments = elf_info(b_elf)
    errors.extend(check_segments(str(a_elf), a_segments, memory))
    errors.extend(check_segments(str(b_elf), b_segments, memory))
    errors.extend(check_entry(str(b_elf), b_entry, script_pc))
    if not inside(memory["flash"], a_entry, 1):
        errors.append(f"Partition A entry {a_entry:#x} is outside flash")
    return errors


def self_check() -> list[str]:
    failures = []
    repl = (
        "flash: Memory.MappedMemory @ sysbus 0x08000000\n"
        "    size: 0x00080000\n"
        "ram: Memory.MappedMemory @ sysbus 0x20000000\n"
        "    size: 0x00020000\n")
    linker = (
        "MEMORY\n{\n"
        "  FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 512K\n"
        "  RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 128K\n"
        "}\n")
    try:
        memory = parse_memory_map(repl)
    except ParityError as error:
        return [f"self-check fixture: {error}"]
    if compare_map_to_linker(memory, linker):
        failures.append("self-check rejected the matching map")
    with tempfile.TemporaryDirectory(prefix="hfp-renode-parity-") as tmp:
        drift = Path(tmp) / "drift.repl"
        drift.write_text(repl.replace("0x08000000", "0x08001000"),
                         encoding="utf-8")
        bad = parse_memory_map(drift.read_text(encoding="utf-8"))
        if not compare_map_to_linker(bad, linker):
            failures.append("self-check accepted a drifted flash base")
    good = [{"paddr": 0x08000000, "vaddr": 0x08000000,
             "filesz": 0x100, "memsz": 0x100, "flags": "R E"}]
    if check_segments("good", good, memory):
        failures.append("self-check rejected a contained segment")
    outside = [{"paddr": 0x08000000, "vaddr": 0x08000000,
                "filesz": 0x80001, "memsz": 0x80001, "flags": "R E"}]
    if not check_segments("outside", outside, memory):
        failures.append("self-check accepted a segment past the flash end")
    stray = [{"paddr": 0x08000000, "vaddr": 0x30000000,
              "filesz": 0, "memsz": 16, "flags": "RW"}]
    if not check_segments("stray", stray, memory):
        failures.append("self-check accepted RAM outside the map")
    if not check_entry("entry", 0x08000041, 0x08000101):
        failures.append("self-check accepted a wrong entry point")
    if check_entry("entry", 0x08000041, 0x08000041):
        failures.append("self-check rejected the matching entry point")
    return failures


def require(text: str, needle: str, where: str) -> list[str]:
    if needle not in text:
        return [f"{where}: missing {needle!r}"]
    return []


def run(root: Path, build_root: Path, profile_s_dir: Path,
        stm32u5_elf: Path, arc_core0_elf: Path) -> list[str]:
    renode_dir = root / "tests/platform/renode"
    profiles = sorted(list(renode_dir.glob("*.repl"))
                      + list(renode_dir.glob("*.resc.in")))
    names = {path.name for path in profiles}
    if names != REGISTERED:
        return [f"unregistered Renode profile(s): "
                f"{', '.join(sorted(names ^ REGISTERED))}"]
    errors = []
    stm32u5_linker = read_text(STM32U5_LINKER)
    smoke_repl = parse_memory_map(read_text(renode_dir / "stm32u5_smoke.repl"))
    errors.extend(compare_map_to_linker(smoke_repl, stm32u5_linker))
    smoke_text = read_text(renode_dir / "stm32u5_smoke.resc.in")
    errors.extend(require(smoke_text, "sysbus LoadELF @{{ELF}}",
                          "stm32u5_smoke.resc.in"))
    errors.extend(require(smoke_text, "cpu PC 0x", "stm32u5_smoke.resc.in"))
    smoke_map = machine_map(renode_dir / "stm32u5_smoke.resc.in", smoke_text)
    entry, segments = elf_info(stm32u5_elf)
    errors.extend(check_segments(stm32u5_elf.name, segments, smoke_map))
    pc_match = CPU_PC.search(smoke_text)
    pc = int(pc_match.group("value"), 16) if pc_match else None
    errors.extend(check_entry(stm32u5_elf.name, entry, pc))
    sp_match = CPU_SP.search(smoke_text)
    errors.extend(check_sp(
        int(sp_match.group("value"), 16) if sp_match else None, smoke_map))
    vector_match = VECTOR.search(smoke_text)
    errors.extend(check_vector(
        int(vector_match.group("value"), 16) if vector_match else None,
        smoke_map))

    profile_s_text = read_text(renode_dir / "profile_s.resc.in")
    errors.extend(require(profile_s_text, "sysbus LoadELF @{{A_ELF}}",
                          "profile_s.resc.in"))
    errors.extend(require(profile_s_text, "sysbus LoadELF @{{B_ELF}}",
                          "profile_s.resc.in"))
    errors.extend(require(profile_s_text, "cpu PC 0x", "profile_s.resc.in"))
    profile_s_map = machine_map(renode_dir / "profile_s.resc.in",
                                profile_s_text)
    profile_s_pc = CPU_PC.search(profile_s_text)
    errors.extend(check_profile_s(
        profile_s_map, profile_s_dir,
        int(profile_s_pc.group("value"), 16) if profile_s_pc else None))

    profile_m_text = read_text(renode_dir / "profile_m_mpu.resc.in")
    for needle in ("sysbus LoadELF @{{RESIDENT_ELF}}",
                   "sysbus LoadELF @{{MODULE_ELF}}",
                   "cpu PC {{MODULE_ENTRY}}"):
        errors.extend(require(profile_m_text, needle,
                              "profile_m_mpu.resc.in"))
    profile_m_map = machine_map(renode_dir / "profile_m_mpu.resc.in",
                                profile_m_text)
    errors.extend(check_profile_m(
        profile_m_map, read_text(RUNNER), read_text(ARC_CORE0_LINKER),
        read_text(ARC_PRODUCT), arc_core0_elf))
    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--build-root", type=Path)
    parser.add_argument("--profile-s-dir", type=Path,
                        default=Path(os.environ.get(
                            "PROFILE_S_BUILD_DIR", "/tmp/hfp-profile-s-build")))
    parser.add_argument("--stm32u5-elf", type=Path)
    parser.add_argument("--arc-core0-elf", type=Path)
    args = parser.parse_args()
    root = args.root.resolve()
    build_root = (args.build_root or root / "build").resolve()
    stm32u5_elf = (args.stm32u5_elf
                   or build_root / "soc-matrix/stm32u5_baremetal.elf").resolve()
    arc_core0_elf = (args.arc_core0_elf
                     or build_root / "ci-arc_diag_node/core0.elf").resolve()

    failures = self_check()
    if failures:
        for failure in failures:
            print(f"check_renode_parity self-check: {failure}")
        return 2
    print("check_renode_parity self-check ok: drifted base, span and entry "
          "are rejected")
    try:
        failures = run(root, build_root, args.profile_s_dir.resolve(),
                       stm32u5_elf, arc_core0_elf)
    except (ParityError, OSError, ValueError) as error:
        print(f"check_renode_parity: {error}")
        return 1
    if failures:
        for failure in failures:
            print(f"FAIL parity: {failure}")
        return 1
    print(f"ok parity: {len(REGISTERED)} Renode profiles vs real ARM ELFs")
    return 0


if __name__ == "__main__":
    sys.exit(main())
