#!/usr/bin/env python3
"""Prove the W3-01 multi-SoC and six-RTOS invariants.

Static rules (always): at least three SoC families under infra/soc, each new
package carries the clock/power/MPU/LPTIM/WDT/LVD/DMA/startup primitives; the
six RTOS entry files exist under tests/platform/rtos and stay <= 60 LOC with
native static-creation calls;
domains/ and components/ include no OS or SoC header and no `nd_os_port_t`.

Optional --matrix-json (from tools/generators/build_soc_matrix.py) adds the build proof:
every image compiled the identical shared domain/component source set and the
same file digests, and two images pair different SoCs with different RTOSes.
"""
from __future__ import annotations

import argparse
import json
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SOC_ROOT = ROOT / "infra" / "soc"
RTOS_ROOT = ROOT / "tests" / "platform" / "rtos"
NEW_SOC_PRIMITIVES = (
    "soc.h", "clock.c", "power.c", "mpu.c", "lptim.c",
    "watchdog.c", "lvd.c", "dma.c", "startup.c", "system.c",
)
RTOS_ENTRIES = {
    "freertos": ("xTaskCreateStatic", "vTaskStartScheduler"),
    "threadx": ("tx_thread_create", "tx_semaphore_get"),
    "zephyr": ("K_THREAD_DEFINE", "k_sem_take"),
    "rtems": ("rtems_task_create", "rtems_semaphore_create"),
    "ucos3": ("OSTaskCreate", "OSSemPend"),
    "rtthread": ("rt_thread_init", "rt_sem_take"),
}
MAX_ENTRY_LINES = 60
OS_HEADERS = {
    "FreeRTOS.h", "task.h", "queue.h", "semphr.h", "timers.h",
    "event_groups.h", "stream_buffer.h", "portmacro.h", "FreeRTOSConfig.h",
    "tx_api.h", "tx_thread.h", "tx_semaphore.h", "zephyr/kernel.h",
    "zephyr.h", "rtems.h", "rtthread.h", "os.h", "ucos_ii.h", "ucos_iii.h",
    "cmsis_os.h", "cmsis_os2.h",
}
INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]')
WRAPPER_NAMES = re.compile(
    r'nd_os_port|os_port\.h|os_wrapper|rtos_wrapper|thread_wrapper|'
    r'mutex_wrapper', re.IGNORECASE)


def entry_lines(path: Path) -> int:
    """Physical lines under the 60-LOC cap, comments and blanks included."""
    return len(path.read_text(encoding="utf-8").splitlines())


def soc_families() -> dict[str, list[Path]]:
    sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "lib"))
    import modules

    found: dict[str, list[Path]] = {}
    for unit in modules.index(ROOT).values():
        for source in unit["paths"]:
            parts = source.split("/")
            if parts[:2] != ["infra", "soc"] or len(parts) < 4:
                continue
            directory = SOC_ROOT / parts[2] / parts[3]
            if directory not in found.setdefault(parts[2], []):
                found[parts[2]].append(directory)
    return found


def scan_shared_layer(root: Path = ROOT) -> list[str]:
    failures = []
    for layer in ("domains", "components"):
        for path in sorted((root / layer).rglob("*")):
            if path.suffix not in (".c", ".h"):
                continue
            text = path.read_text(encoding="utf-8", errors="replace")
            relative = path.relative_to(root)
            for number, line in enumerate(text.splitlines(), 1):
                match = INCLUDE.match(line)
                if match and match.group(1) in OS_HEADERS:
                    failures.append(
                        f"{relative}:{number}: OS header {match.group(1)}")
                if "nd_os_port_t" in line:
                    failures.append(f"{relative}:{number}: nd_os_port_t")
    return failures


def scan_wrappers() -> list[str]:
    failures = []
    for path in sorted(ROOT.rglob("*")):
        if path.suffix not in (".c", ".h"):
            continue
        if path.parts and path.parts[0] in ("build", "__pycache__", ".git"):
            continue
        relative = path.relative_to(ROOT).as_posix()
        if WRAPPER_NAMES.search(relative) or WRAPPER_NAMES.search(
                path.name):
            failures.append(f"{relative}: generic OS wrapper name")
        text = path.read_text(encoding="utf-8", errors="replace")
        if "nd_os_port_t" in text:
            failures.append(f"{relative}: nd_os_port_t")
    return failures


def check_entries() -> list[str]:
    failures = []
    for rtos, needles in RTOS_ENTRIES.items():
        entry = RTOS_ROOT / rtos / f"entry_{rtos}.c"
        if not entry.is_file():
            failures.append(f"missing {entry.relative_to(ROOT)}")
            continue
        lines = entry_lines(entry)
        if lines > MAX_ENTRY_LINES:
            failures.append(f"{entry.relative_to(ROOT)}: {lines} lines "
                            f"> {MAX_ENTRY_LINES}")
        text = entry.read_text(encoding="utf-8")
        for needle in needles:
            if needle not in text:
                failures.append(f"{entry.relative_to(ROOT)}: missing {needle}")
        for needle in ("app_poll_once", "active_mask", "app_core_instance"):
            if needle not in text:
                failures.append(f"{entry.relative_to(ROOT)}: missing {needle}")
    return failures


def missing_primitives(directory: Path) -> list[str]:
    return [name for name in NEW_SOC_PRIMITIVES
            if not (directory / name).is_file()]


def check_socs() -> list[str]:
    failures = []
    families = soc_families()
    if len(families) < 3:
        failures.append(f"only {len(families)} SoC vendors under infra/soc")
    for vendor in ("v85xxp", "st", "nxp", "renergy"):
        if vendor not in families:
            failures.append(f"missing SoC family vendor {vendor}")
    for directory in (families.get("st", []) + families.get("nxp", [])
                      + families.get("renergy", [])):
        for name in missing_primitives(directory):
            failures.append(
                f"{directory.relative_to(ROOT)}: missing {name}")
        if not list(directory.glob("*.ld")):
            failures.append(f"{directory.relative_to(ROOT)}: missing linker")
    return failures


def check_matrix(path: Path) -> list[str]:
    failures = []
    data = json.loads(path.read_text(encoding="utf-8"))
    images = data.get("socs", {})
    if len(images) < 4:
        failures.append(f"matrix has {len(images)} images, expected >= 4")
    combos = {(entry.get("rtos"), entry.get("soc"))
              for entry in images.values()}
    if not any(r1 != r2 and s1 != s2
               for r1, s1 in combos for r2, s2 in combos):
        failures.append("no pair uses different SoC and different RTOS")
    shared = data.get("shared_sources", {})
    if not shared:
        failures.append("matrix has no shared source digests")
    else:
        first = None
        for name, files in shared.items():
            if not files:
                failures.append(f"{name}: empty shared source set")
            if first is None:
                first = files
            elif files != first:
                failures.append(f"{name}: shared sources differ")
    for name, entry in images.items():
        if not Path(entry.get("elf", "")).is_file():
            failures.append(f"{name}: ELF missing")
    if data.get("renode") not in ("pass", "skip"):
        failures.append(f"renode status {data.get('renode')!r}")
    return failures


def self_check() -> list[str]:
    failures = []
    with tempfile.TemporaryDirectory() as temporary:
        base = Path(temporary)
        long_entry = base / "entry_long.c"
        long_entry.write_text("\n".join(["/* x */"] * 61) + "\n",
                              encoding="utf-8")
        if entry_lines(long_entry) <= MAX_ENTRY_LINES:
            failures.append("self-check: long entry not rejected")
        shared = base / "domains"
        shared.mkdir()
        (shared / "case.c").write_text('#include "tx_api.h"\n',
                                       encoding="utf-8")
        if not scan_shared_layer(base):
            failures.append("self-check: OS header include not detected")
        soc = base / "soc"
        soc.mkdir()
        (soc / "clock.c").write_text("", encoding="utf-8")
        if missing_primitives(soc) == []:
            failures.append("self-check: missing primitive not detected")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--matrix-json", type=Path)
    args = parser.parse_args()

    failures = self_check()
    failures += scan_wrappers()
    failures += scan_shared_layer()
    failures += check_socs()
    failures += check_entries()
    if args.matrix_json is not None:
        failures += check_matrix(args.matrix_json)

    for failure in failures:
        print(f"FAIL {failure}")
    if failures:
        return 1
    print(f"multi-soc matrix ok ({len(soc_families())} SoC vendors, "
          f"{len(RTOS_ENTRIES)} RTOS entries, shared layer OS-free)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
