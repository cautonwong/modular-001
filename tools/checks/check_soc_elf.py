#!/usr/bin/env python3
"""Verify one platform-matrix ELF: SoC primitives, vector table and RTOS glue.

Each new SoC package must prove its clock/DFS, power, MPU, LPTIM, watchdog,
LVD and DMA entry points survive --gc-sections in a real linked image. The
RTOS images additionally prove the native static-creation symbol names.
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys

SOCS = {
    "stm32u5": {
        "prefix": "nd_stm32u5_",
        "flash": 0x08000000,
        "stack": 0x20020000,
    },
    "mcxn947": {
        "prefix": "nd_mcxn947_",
        "flash": 0x00000000,
        "stack": 0x20020000,
    },
}

PRIMITIVES = (
    "system_init", "clock_init", "clock_set_profile", "power_gate", "mpu_setup",
    "lptim_start", "lptim_raw", "wdt_start", "wdt_kick", "lvd_enable",
    "lvd_triggered", "dma_copy",
)

RTOS_SYMBOLS = {
    "freertos": ("xTaskCreateStatic", "vTaskStartScheduler",
                 "nd_freertos_entry_start"),
    "threadx": ("_tx_thread_create", "_tx_initialize_kernel_enter",
                "tx_application_define", "nd_threadx_entry_start"),
    "ucos3": ("OSInit", "OSStart", "OSTaskCreate", "OSSemCreate",
              "OSSemPend", "nd_ucos3_entry_start"),
    "rtthread": ("rt_thread_init", "rt_thread_startup", "rt_sem_init",
                 "rt_sem_take", "nd_rtthread_entry_start"),
    "zephyr": ("z_cstart", "z_impl_k_sem_take", "z_impl_k_sleep",
               "nd_zephyr_entry_start"),
    "baremetal": (),
}

# Platform images use the startup package's vector table and stack symbols.
# Zephyr supplies its own startup names and output section names while keeping
# the flash/RAM layout contract.
LAYOUTS = {
    "zephyr": ("_vector_start", "z_arm_reset", "__kernel_ram_end",
               "rom_start", ("text", "bss", ".smoke"), "datas"),
}
DEFAULT_LAYOUT = ("vector_table", "Reset_Handler", "_estack",
                  ".isr_vector", (".text", ".bss", ".smoke"), ".data")

SECTION = re.compile(
    r"^\s*\[\s*\d+\]\s+(\S+)\s+\S+\s+([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+"
    r"([0-9a-fA-F]+)")


def defined_symbols(elf: str) -> set[str]:
    output = subprocess.check_output(
        ["arm-none-eabi-nm", "--defined-only", elf], text=True)
    return {line.split()[-1] for line in output.splitlines() if line.strip()}


def symbol_value(elf: str, name: str) -> int | None:
    output = subprocess.check_output(
        ["arm-none-eabi-nm", "--defined-only", elf], text=True)
    for line in output.splitlines():
        fields = line.split()
        if len(fields) == 3 and fields[2] == name:
            return int(fields[0], 16)
    return None


def undefined_symbols(elf: str) -> list[str]:
    output = subprocess.check_output(
        ["arm-none-eabi-nm", "-u", elf], text=True)
    return [line.split()[-1] for line in output.splitlines() if line.strip()]


def sections(elf: str) -> dict[str, tuple[int, int]]:
    output = subprocess.check_output(["readelf", "-SW", elf], text=True)
    found = {}
    for line in output.splitlines():
        match = SECTION.match(line)
        if match:
            found[match.group(1)] = (int(match.group(2), 16),
                                     int(match.group(4), 16))
    return found


def missing_symbols(present: set[str], required: set[str]) -> list[str]:
    return sorted(required - present)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--elf", required=True)
    parser.add_argument("--soc", choices=sorted(SOCS), required=True)
    parser.add_argument("--rtos", choices=sorted(RTOS_SYMBOLS),
                        default="baremetal")
    args = parser.parse_args()

    soc = SOCS[args.soc]
    (vector_symbol, reset_symbol, stack_symbol, vector_section,
     image_sections_required, data_section) = LAYOUTS.get(
        args.rtos, DEFAULT_LAYOUT)
    required = {vector_symbol, reset_symbol, "hfp_smoke_status",
                stack_symbol}
    required |= {soc["prefix"] + name for name in PRIMITIVES}
    required |= set(RTOS_SYMBOLS[args.rtos])
    present = defined_symbols(args.elf)
    missing = missing_symbols(present, required)
    failures = []
    if missing:
        failures.append("missing symbols: " + ", ".join(missing))

    image_sections = sections(args.elf)
    for name in image_sections_required:
        if name not in image_sections:
            failures.append(f"missing section {name}")
    if vector_section in image_sections:
        address, _size = image_sections[vector_section]
        if address != soc["flash"]:
            failures.append(
                f"{vector_section} at 0x{address:08x}, expected "
                f"0x{soc['flash']:08x}")
    vector_address = symbol_value(args.elf, vector_symbol)
    if vector_address is not None and vector_address != soc["flash"]:
        failures.append(
            f"{vector_symbol} at 0x{vector_address:08x}, expected "
            f"0x{soc['flash']:08x}")
    if ".smoke" in image_sections:
        address, _size = image_sections[".smoke"]
        if address != 0x2000FF00:
            failures.append(f".smoke at 0x{address:08x}, expected 0x2000ff00")

    stack = symbol_value(args.elf, stack_symbol)
    if stack is not None and stack != soc["stack"]:
        failures.append(
            f"{stack_symbol} 0x{stack:08x}, expected 0x{soc['stack']:08x}")

    undefined = undefined_symbols(args.elf)
    if undefined:
        failures.append("undefined symbols: " + ", ".join(undefined))

    if failures:
        for failure in failures:
            print(f"FAIL {args.elf}: {failure}")
        return 1

    # Self-check: the same comparison must reject a removed primitive.
    probe = set(present)
    probe.discard(soc["prefix"] + "lptim_start")
    if not missing_symbols(probe, required):
        print("FAIL self-check: removed primitive was not detected")
        return 1

    text_size = image_sections.get(image_sections_required[0], (0, 0))[1]
    bss_size = image_sections.get(image_sections_required[1], (0, 0))[1]
    data_size = image_sections.get(data_section, (0, 0))[1]
    print(f"ok {args.elf}: soc={args.soc} rtos={args.rtos} "
          f"text={text_size} data={data_size} bss={bss_size} "
          f"stack=0x{stack:08x}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
