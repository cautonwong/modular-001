#!/usr/bin/env python3
"""Verify that the IDIS firmware actually reached the wired services.

The build uses --gc-sections, so compiling a translation unit is not proof
that its code is in the image.  This check fails when a service that the
product loop must run is absent from the linked ELF.
"""
import os
import re
import subprocess
import sys

RAM_BASE = 0x20000000
RAM_BYTES = 64 * 1024
STACK_BYTES = 8 * 1024
ROM_BYTES = 103 * 1024

REQUIRED_SYMBOLS = [
    "nd_idis_event_init",
    "nd_idis_event_raise",
    "nd_idis_event_save",
    "nd_idis_pq_init",
    "nd_idis_pq_on_second",
    "nd_idis_mbus_init",
    "nd_idis_mbus_on_second",
    "nd_idis_calendar_init",
    "nd_idis_calendar_tick",
    "nd_push_on_second",
    "nd_idis_average_init",
    "nd_idis_average_on_second",
    "nd_idis_scheduler_on_second_multi",
    "nd_idis_single_action_on_second",
    "nd_idis_monitor_on_second",
    "nd_idis_limiter_on_second",
    "nd_idis_profiles_on_second",
    "nd_idis_profiles_release_legacy",
    "nd_maintenance_init",
    "nd_maintenance_feed",
    "board_ir_read",
    "nd_idis_profile_table_init",
    "nd_idis_script_execute",
    "nd_idis_script_load",
    "nd_idis_script_save",
    "nd_idis_image_load",
    "nd_idis_image_save",
    "nd_idis_setup_load",
    "nd_idis_setup_save",
    "nd_idis_energy_load",
    "nd_idis_energy_save",
    "nd_ic_demand_load",
    "nd_ic_demand_save",
    "nd_ic_demand_action",
    "nd_ic_extended_load",
    "nd_ic_extended_save",
    "nd_ic_disconnect_set",
    "nd_ic_data_get",
    "nd_ic_mbus_client_get",
    "board_adc_read",
    "board_flash_port",
    "board_measurement_read",
    "read_mcu_rtc",
    "write_mcu_rtc",
    "board_uart_init",
    "board_gpio_init",
    "board_rtc_init",
    "board_key_event_take",
    "uart_chl_initialize",
    "ndv_timer_tick",
    "mcu_clear_watchdog",
]

# Link presence alone does not prove a service is driven: the class-7 release
# was linked but no firmware code called it. Each edge must be a direct BL in
# the product's per-second loop. on_second is inlined today, but a compiler
# change must not turn that into a false failure, so it is an allowed caller.
CALL_EDGES = [
    ("board_ir_read", ("main", "idis_app_tick", "on_second")),
    ("nd_maintenance_feed", ("main", "idis_app_tick", "on_second")),
    ("nd_cosem_port_release_legacy", ("maintenance_release", "main", "idis_app_tick")),
]

IRQ_HANDLERS = [
    "PMU_IRQHandler",
    "RTC_IRQHandler",
    "UART0_IRQHandler",
    "UART1_IRQHandler",
    "UART2_IRQHandler",
    "UART3_IRQHandler",
    "UART4_IRQHandler",
    "UART5_IRQHandler",
    "TMR0_IRQHandler",
    "TMR1_IRQHandler",
    "TMR2_IRQHandler",
    "TMR3_IRQHandler",
    "DMA_IRQHandler",
]

# The vector table is frozen by startup.c: 16 system entries plus 32 IRQs.
# The first word is the initial stack pointer; every handler entry carries
# the Thumb bit. A table reorder or a missing KEEP shows up here.
VECTOR_WORDS = {
    1: "Reset_Handler",
    2: "Default_Handler", 3: "Default_Handler", 4: "Default_Handler",
    5: "Default_Handler", 6: "Default_Handler", 7: "Default_Handler",
    8: "Default_Handler", 9: "Default_Handler", 10: "Default_Handler",
    11: "SVC_Handler",
    12: "Default_Handler",
    13: "Default_Handler",
    14: "PendSV_Handler",
    15: "SysTick_Handler",
    16: "PMU_IRQHandler",
    17: "RTC_IRQHandler",
    18: "U32K0_IRQHandler",
    19: "U32K1_IRQHandler",
    20: "I2C_IRQHandler",
    21: "SPI1_IRQHandler",
    22: "UART0_IRQHandler",
    23: "UART1_IRQHandler",
    24: "UART2_IRQHandler",
    25: "UART3_IRQHandler",
    26: "UART4_IRQHandler",
    27: "UART5_IRQHandler",
    28: "ISO78160_IRQHandler",
    29: "ISO78161_IRQHandler",
    30: "TMR0_IRQHandler",
    31: "TMR1_IRQHandler",
    32: "TMR2_IRQHandler",
    33: "TMR3_IRQHandler",
    34: "PWM0_IRQHandler",
    35: "PWM1_IRQHandler",
    36: "PWM2_IRQHandler",
    37: "PWM3_IRQHandler",
    38: "DMA_IRQHandler",
    39: "FLASH_IRQHandler",
    40: "ANA_IRQHandler",
    41: "Default_Handler",
    42: "Default_Handler",
    43: "SPI2_IRQHandler",
    44: "Default_Handler",
    45: "Default_Handler",
    46: "Default_Handler",
    47: "Default_Handler",
}


def nm_rows(nm, elf):
    output = subprocess.check_output(
        [nm, "-S", "--radix=d", elf], text=True)
    rows = []
    for line in output.splitlines():
        parts = line.split()
        if len(parts) < 4:
            continue
        try:
            address = int(parts[0])
            size = int(parts[1])
        except ValueError:
            continue
        rows.append((parts[3], address, size, parts[2]))
    return rows


def symbol_table(rows):
    return {name: (address, size, kind)
            for name, address, size, kind in rows}


def startup_symbols(nm, elf):
    """Linker-defined bounds have no size column in nm -S output."""
    wanted = {"_sidata", "_sdata", "_edata", "_sbss", "_ebss", "_estack"}
    found = {}
    output = subprocess.check_output([nm, elf], text=True)
    for line in output.splitlines():
        parts = line.split()
        if len(parts) == 3 and parts[2] in wanted:
            try:
                found[parts[2]] = int(parts[0], 16)
            except ValueError:
                continue
    return found


def elf_sections(path):
    data = open(path, "rb").read()
    if data[:4] != b"\x7fELF" or data[4] != 1 or data[5] != 1:
        raise ValueError(f"{path}: not a 32-bit little-endian ELF")
    shoff = int.from_bytes(data[0x20:0x24], "little")
    shentsize = int.from_bytes(data[0x2E:0x30], "little")
    shnum = int.from_bytes(data[0x30:0x32], "little")
    shstrndx = int.from_bytes(data[0x32:0x34], "little")

    names_header = shoff + shstrndx * shentsize
    names_offset = int.from_bytes(data[names_header + 16:names_header + 20],
                                  "little")
    names_size = int.from_bytes(data[names_header + 20:names_header + 24],
                                "little")
    names = data[names_offset:names_offset + names_size]

    sections = {}
    for index in range(shnum):
        header = shoff + index * shentsize
        name_offset = int.from_bytes(data[header:header + 4], "little")
        offset = int.from_bytes(data[header + 16:header + 20], "little")
        size = int.from_bytes(data[header + 20:header + 24], "little")
        end = names.find(b"\0", name_offset)
        name = names[name_offset:end].decode()
        sections[name] = (offset, size)
    return sections


def section_totals(sections):
    text = sections.get(".text", (0, 0))[1]
    vector = sections.get(".isr_vector", (0, 0))[1]
    data = sections.get(".data", (0, 0))[1]
    bss = sections.get(".bss", (0, 0))[1]
    return vector, text, data, bss


def check_startup_symbols(symbols, sections):
    """Reset_Handler copies .data and zeroes .bss using these bounds."""
    failures = []
    missing = [name for name in
               ("_sidata", "_sdata", "_edata", "_sbss", "_ebss", "_estack")
               if name not in symbols]
    if missing:
        return ["missing linker symbols: " + ", ".join(missing)]
    data_size = sections.get(".data", (0, 0))[1]
    bss_size = sections.get(".bss", (0, 0))[1]
    if symbols["_edata"] - symbols["_sdata"] != data_size:
        failures.append(f"_edata - _sdata is "
                        f"{symbols['_edata'] - symbols['_sdata']}, "
                        f".data is {data_size}")
    if symbols["_ebss"] - symbols["_sbss"] != bss_size:
        failures.append(f"_ebss - _sbss is "
                        f"{symbols['_ebss'] - symbols['_sbss']}, "
                        f".bss is {bss_size}")
    if symbols["_edata"] > symbols["_sbss"]:
        failures.append(f".data ends at 0x{symbols['_edata']:08x} but .bss "
                        f"starts at 0x{symbols['_sbss']:08x}")
    elif symbols["_sbss"] - symbols["_edata"] > 8:
        failures.append(f"alignment gap between .data and .bss is "
                        f"{symbols['_sbss'] - symbols['_edata']} bytes")
    if symbols["_sidata"] >= ROM_BYTES:
        failures.append(f"_sidata 0x{symbols['_sidata']:08x} is outside ROM")
    if symbols["_sidata"] + data_size > ROM_BYTES:
        failures.append("the .data load image runs past the ROM budget")
    if symbols["_estack"] != RAM_BASE + RAM_BYTES:
        failures.append(f"_estack 0x{symbols['_estack']:08x} is not the top "
                        "of RAM")
    if symbols["_ebss"] + STACK_BYTES > symbols["_estack"]:
        failures.append(f"_ebss 0x{symbols['_ebss']:08x} plus the "
                        f"{STACK_BYTES}-byte stack runs past _estack")
    return failures


def check_vector_table(elf, sections, table):
    """The vector table must be 48 entries with the frozen handler order."""
    span = sections.get(".isr_vector")
    if span is None:
        return ["missing .isr_vector section"]
    offset, size = span
    if size != 4 * 48:
        return [f".isr_vector is {size} bytes, expected 192 "
                "(update VECTOR_WORDS and startup.c together)"]
    data = open(elf, "rb").read()
    words = [int.from_bytes(data[offset + 4 * index:offset + 4 * index + 4],
                            "little") for index in range(48)]
    failures = []
    stack = RAM_BASE + RAM_BYTES
    if words[0] != stack:
        failures.append(f"vector[0] is 0x{words[0]:08x}, "
                        f"expected _estack 0x{stack:08x}")
    if words[0] % 8 != 0:
        failures.append(f"initial SP 0x{words[0]:08x} is not 8-byte aligned")
    if not RAM_BASE <= words[0] <= RAM_BASE + RAM_BYTES:
        failures.append(f"initial SP 0x{words[0]:08x} is outside RAM")
    for index, name in VECTOR_WORDS.items():
        symbol = table.get(name)
        if symbol is None:
            failures.append(f"missing {name} symbol")
            continue
        expected = symbol[0] | 1
        if words[index] != expected:
            failures.append(f"vector[{index}] is 0x{words[index]:08x}, "
                            f"expected {name} 0x{expected:08x}")
        if words[index] & 1 == 0:
            failures.append(f"vector[{index}] has no Thumb bit")
        if words[index] >= ROM_BYTES:
            failures.append(f"vector[{index}] 0x{words[index]:08x} "
                            "is outside ROM")
    return failures


def call_edges(objdump, elf):
    output = subprocess.check_output(
        [objdump, "-d", "--no-show-raw-insn", elf], text=True)
    header = re.compile(r"^[0-9a-f]+ <([^>]+)>:$")
    call = re.compile(r"\bbl\s+[0-9a-f]+ <([^>]+)>")
    edges = set()
    caller = None
    for line in output.splitlines():
        match = header.match(line.strip())
        if match:
            caller = match.group(1)
            continue
        match = call.search(line)
        if match and caller is not None:
            edges.add((caller, match.group(1)))
    return edges


def main():
    if len(sys.argv) != 2:
        print("usage: check_idis_firmware.py <idis.elf>")
        return 2
    nm = os.environ.get("NM", "arm-none-eabi-nm")
    rows = nm_rows(nm, sys.argv[1])
    table = symbol_table(rows)

    missing = [name for name in REQUIRED_SYMBOLS if name not in table]
    if "ndv_timer_init" not in table and "ndv_timer_reset" not in table:
        missing.append("ndv_timer_init/ndv_timer_reset")
    missing += [name for name in IRQ_HANDLERS if name not in table]
    if missing:
        print("missing wired symbols: " + ", ".join(missing))
        return 1

    vector = table.get("vector_table")
    if vector is None or vector[1] != 192:
        print("vector_table missing or not 48 entries")
        return 1

    sections = elf_sections(sys.argv[1])
    vector_failures = check_vector_table(sys.argv[1], sections, table)
    if vector_failures:
        print("vector table: " + "; ".join(vector_failures))
        return 1
    startup_failures = check_startup_symbols(
        startup_symbols(nm, sys.argv[1]), sections)
    if startup_failures:
        print("startup symbols: " + "; ".join(startup_failures))
        return 1

    objdump = os.environ.get("OBJDUMP", "arm-none-eabi-objdump")
    edges = call_edges(objdump, sys.argv[1])
    unwired = [f"{'/'.join(callers)} -> {callee}"
               for callee, callers in CALL_EDGES
               if not any((caller, callee) in edges for caller in callers)]
    if unwired:
        print("missing firmware call edges: " + ", ".join(unwired))
        return 1

    vector, text, data, bss = section_totals(sections)
    ram = bss + data + STACK_BYTES
    rom = vector + text + data
    if ram > RAM_BYTES:
        print(f"RAM overflow: {ram} > {RAM_BYTES}")
        return 1
    if rom > ROM_BYTES:
        print(f"ROM overflow: {rom} > {ROM_BYTES}")
        return 1

    print(f"wired symbols ok ({len(REQUIRED_SYMBOLS)} services, "
          f"{len(IRQ_HANDLERS)} IRQ handlers)")
    print(f"ram={ram} bytes (bss={bss} data={data} stack={STACK_BYTES}) "
          f"rom={rom} bytes (vector={vector} text={text} data={data})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
