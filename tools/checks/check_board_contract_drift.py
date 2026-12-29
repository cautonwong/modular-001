#!/usr/bin/env python3
"""Ratchet the D5 controlled board-copy contract for the two metering targets.

The two board directories are intentional copies, not a shared driver layer.
This checker extracts facts from the board sources and the target startup /
storage / bus configuration, then compares them with
tools/checks/board_contract_baseline.json:

* a shared fact must be equal in both targets and equal to the baseline value;
* an intentional difference must remain registered with the exact per-target
  values, reason and invariant; a new or changed difference fails.

It also rejects symlinks in either board copy (files or the board directory),
cross-target includes, forbidden board_ops/device_ops/driver-registry
abstractions and shared-driver includes, and a changed board file set.
--self-check copies the relevant tree and proves a clean case and negative
mutations for pins, clock, storage, page write/bytes, bus mode, startup order,
unregistered diff, contract drift, symlink, cross-target include, forbidden
abstractions, shared-driver include and file-set drift are rejected.
"""
from __future__ import annotations

import argparse
import json
import re
import shutil
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
BASELINE_REL = "tools/checks/board_contract_baseline.json"
TARGETS = {
    "idis": "targets/metering/idis_single",
    "stategrid": "targets/metering/stategrid_single",
}
COMMENTS = re.compile(r"/\*.*?\*/|//[^\n]*", re.DOTALL)
FORBIDDEN_TOKENS = ("board_ops", "device_ops", "driver_registry",
                    "register_driver", "driver_ops")
BOARD_IO_FILES = {"idis": "idis_board_io.c", "stategrid": "sg_board_io.c"}
BOARD_PIN_FILES = {"idis": "idis_board_pins.c",
                   "stategrid": "sg_board_pins.c"}
PIN_PREFIXES = (
    ("nd_esam_", "esam_pins"),
    ("nd_iic_", "iic_pins"),
    ("nd_relay_", "relay_pins"),
    ("nd_rn8209_", "rn8209_pins"),
    ("nd_spi_", "spi_pins"),
    ("nd_uart_", "uart_pins"),
)
KEYWORDS = {
    "if", "for", "while", "switch", "return", "sizeof", "_Static_assert",
    "defined", "__attribute__", "do", "else", "volatile", "__asm",
    "__asm__", "asm", "typeof",
}
DIMENSIONS = ("a", "b", "c", "d", "e", "f", "g")
MISSING = object()


def target_board_file(target: str, stem: str) -> str:
    prefix = "idis" if target == "idis" else "sg"
    return f"{TARGETS[target]}/board/{prefix}_{stem}"

def read(root: Path, rel: str) -> str:
    return (root / rel).read_text(encoding="utf-8", errors="replace")


def strip_comments(text: str) -> str:
    return COMMENTS.sub(lambda m: "\n" * m.group(0).count("\n"), text)


def norm(text: str) -> str:
    return re.sub(r"\s+", " ", text).strip()


def func_bodies(text: str) -> list[tuple[str, str]]:
    text = strip_comments(text)
    out: list[tuple[str, str]] = []
    pat = re.compile(r"\b([A-Za-z_]\w*)\s*\(")
    pos = 0
    while True:
        match = pat.search(text, pos)
        if match is None:
            break
        name = match.group(1)
        pos = match.end()
        if name in KEYWORDS:
            continue
        index = match.end()
        depth = 1
        while index < len(text) and depth:
            char = text[index]
            if char == "(":
                depth += 1
            elif char == ")":
                depth -= 1
            index += 1
        if depth:
            continue
        start = index
        while start < len(text) and text[start].isspace():
            start += 1
        if start >= len(text) or text[start] != "{":
            continue
        depth = 1
        end = start + 1
        while end < len(text) and depth:
            char = text[end]
            if char == "{":
                depth += 1
            elif char == "}":
                depth -= 1
            end += 1
        if depth:
            continue
        out.append((name, text[start + 1:end - 1]))
        pos = end
    return out


def body_of(text: str, name: str) -> str | None:
    for candidate, body in func_bodies(text):
        if candidate == name:
            return body
    return None


def calls_in(body: str) -> list[str]:
    body = strip_comments(body)
    out: list[str] = []
    for match in re.finditer(r"\b([A-Za-z_]\w*)\s*\(", body):
        name = match.group(1)
        if name in KEYWORDS:
            continue
        out.append(name)
    return out


def iter_calls(text: str, names: tuple[str, ...]):
    text = strip_comments(text)
    pat = re.compile(r"\b(" + "|".join(re.escape(n) for n in names)
                     + r")\s*\(")
    for match in pat.finditer(text):
        index = match.end()
        depth = 1
        while index < len(text) and depth:
            if text[index] == "(":
                depth += 1
            elif text[index] == ")":
                depth -= 1
            index += 1
        if depth == 0:
            yield match.group(1), norm(text[match.end():index - 1])


def split_args(text: str) -> list[str]:
    parts: list[str] = []
    depth = 0
    current: list[str] = []
    for char in text:
        if char in "([{":
            depth += 1
        elif char in ")]}":
            depth -= 1
        if char == "," and depth == 0:
            parts.append(norm("".join(current)))
            current = []
        else:
            current.append(char)
    parts.append(norm("".join(current)))
    return parts


def parse_define(text: str, name: str) -> str | None:
    match = re.search(
        rf"^\s*#\s*define\s+{re.escape(name)}\s+(.+?)\s*$",
        strip_comments(text), re.M)
    return norm(match.group(1)) if match else None


def extract_macros(text: str) -> dict[str, str]:
    return {m.group(1): norm(m.group(2)) for m in re.finditer(
        r"^\s*#\s*define\s+([A-Za-z_]\w*)\s+(.+?)\s*$",
        strip_comments(text), re.M)}


def clean_int_suffix(expr: str) -> str:
    return re.sub(r"\b(0[xX][0-9a-fA-F]+|\d+)[uUlL]+\b", r"\1", expr)


def int_value(expr: str | None) -> int | None:
    if expr is None:
        return None
    try:
        return int(clean_int_suffix(expr.strip()), 0)
    except ValueError:
        return None


def resolve_expr(expr: str | None, macros: dict[str, str],
                 seen: set[str] | None = None) -> int | None:
    if expr is None:
        return None
    seen = set() if seen is None else seen
    text = clean_int_suffix(norm(expr))

    def repl(match: re.Match[str]) -> str:
        name = match.group(0)
        if name in macros and name not in seen:
            value = resolve_expr(macros[name], macros, seen | {name})
            if value is not None:
                return str(value)
        return name

    for _ in range(20):
        updated = re.sub(r"\b[A-Za-z_]\w*\b", repl, text)
        if updated == text:
            break
        text = updated
    if not re.fullmatch(r"[0-9xXa-fA-F\s+\-*/%()&|^~<>]+", text):
        return None
    try:
        return int(eval(text, {"__builtins__": {}}, {}))
    except Exception:
        return None


def enum_entries(text: str, prefix: str) -> dict[str, str]:
    out: dict[str, str] = {}
    for match in re.finditer(r"enum\s*\w*\s*\{(.*?)\}\s*;",
                             strip_comments(text), re.DOTALL):
        for entry in match.group(1).split(","):
            if "=" not in entry:
                continue
            key, value = entry.split("=", 1)
            key = key.strip()
            if key.startswith(prefix):
                out[key] = norm(value)
    return out


# ---------------------------------------------------------------- pins
def pin_ops(body: str) -> list[str]:
    body = strip_comments(body)
    ops: list[str] = []
    for match in re.finditer(
            r"\b(nd_pin_reg_clear|nd_pin_reg_set|nd_pin_write|nd_pin_read)"
            r"\s*\(([^;]*?)\)\s*;", body):
        op, args = match.group(1), norm(match.group(2))
        if op in ("nd_pin_reg_clear", "nd_pin_reg_set"):
            mm = re.fullmatch(
                r"(GPIO[A-F])_(OEN|IE|ATT)\s*,\s*BIT\s*\(\s*(\d+)\s*\)", args)
            if mm:
                ops.append(
                    f"{'clr' if op.endswith('clear') else 'set'}:"
                    f"{mm.group(1)}:{mm.group(2)}:{mm.group(3)}")
            else:
                ops.append(f"{op}:{args}")
        elif op == "nd_pin_write":
            mm = re.fullmatch(r"(GPIO[A-F])_DAT\s*,\s*(\d+)\s*,\s*(.+)", args)
            if mm:
                ops.append(
                    f"write:{mm.group(1)}:{mm.group(2)}:{mm.group(3)}")
            else:
                ops.append(f"write:{args}")
        else:
            mm = re.fullmatch(r"(GPIO[A-F])_STS\s*,\s*(\d+)", args)
            if mm:
                ops.append(f"read:{mm.group(1)}:{mm.group(2)}")
            else:
                ops.append(f"read:{args}")
    return ops


def extract_pins(root: Path, target: str) -> dict:
    facts = {}
    bdir = f"{TARGETS[target]}/board"
    io_text = read(root, f"{bdir}/{BOARD_IO_FILES[target]}")
    for name, body in func_bodies(io_text):
        ops = pin_ops(body)
        if ops:
            facts[f"pins.board_io.{name}"] = ops
    pin_text = read(root, f"{bdir}/{BOARD_PIN_FILES[target]}")
    for name, body in func_bodies(pin_text):
        ops = pin_ops(body)
        if not ops:
            continue
        stem = next((stem for prefix, stem in PIN_PREFIXES
                     if name.startswith(prefix)), "board_pins")
        facts[f"pins.{stem}.{name}"] = ops
    return facts


# ---------------------------------------------------------------- storage
def extract_eeprom_flash(root: Path, target: str) -> dict:
    bdir = f"{TARGETS[target]}/board"
    ee_h = read(root, f"{bdir}/board_eeprom.h")
    ee_c = read(root, target_board_file(target, "board_eeprom.c"))
    fl_h = read(root, f"{bdir}/board_flash.h")
    fl_c = read(root, target_board_file(target, "board_flash.c"))
    cfg_h = read(root, f"{bdir}/meter_config.h")
    macros: dict[str, str] = {}
    for text in (ee_h, ee_c, fl_h, fl_c, cfg_h):
        macros.update(extract_macros(text))
    facts = {}
    facts["storage.eeprom_capacity"] = resolve_expr(
        parse_define(ee_h, "BOARD_EEPROM_SIZE"), macros)
    fl_size = resolve_expr(parse_define(fl_h, "BOARD_FLASH_SIZE"), macros)
    fl_sector = resolve_expr(
        parse_define(fl_h, "BOARD_FLASH_SECTOR"), macros)
    fl_cfg = re.search(
        r"nd_mx25l3206e_config_t\s+config\s*=\s*\{(.*?)\};",
        strip_comments(fl_c), re.DOTALL)
    fl_cfg_size = None
    if fl_cfg:
        mm = re.search(r"\.size\s*=\s*([^,\n]+)", fl_cfg.group(1))
        if mm:
            fl_cfg_size = resolve_expr(mm.group(1), macros)
    mod_assert = False
    candidates = [target_board_file(target, "board_flash.c")]
    if target == "idis":
        candidates.append(f"{TARGETS[target]}/app/board_ports.c")
    for rel in candidates:
        if re.search(
                r"_Static_assert\s*\(\s*BOARD_FLASH_SIZE\s*%\s*"
                r"BOARD_FLASH_SECTOR\s*==\s*0",
                strip_comments(read(root, rel))):
            mod_assert = True
    facts["storage.flash_geometry"] = {
        "size": fl_size,
        "sector": fl_sector,
        "config_size": fl_cfg_size,
        "mod_assert": mod_assert,
    }
    ee_cfg = re.search(
        r"nd_eeprom_config_t\s+(?:eeprom_config|config)\s*=\s*\{(.*?)\};",
        strip_comments(ee_c), re.DOTALL)
    cfg_body = ee_cfg.group(1) if ee_cfg else ""

    def cfg_field(field: str) -> str | None:
        mm = re.search(rf"\.{field}\s*=\s*([^,\n]+)", cfg_body)
        return norm(mm.group(1)) if mm else None

    facts["storage.eeprom_device_address"] = resolve_expr(
        cfg_field("device_address"), macros)
    facts["storage.eeprom_page_bytes"] = resolve_expr(
        cfg_field("page_size"), macros)
    facts["storage.eeprom_page_bytes_macro"] = resolve_expr(
        parse_define(cfg_h, "BOARD_EEPROM_PAGE_BYTES"), macros)
    holdup = resolve_expr(parse_define(cfg_h, "BOARD_HOLDUP_MS"), macros)
    pwms = resolve_expr(
        parse_define(cfg_h, "BOARD_EEPROM_PAGE_WRITE_MS"), macros)
    pbytes = resolve_expr(
        parse_define(cfg_h, "BOARD_EEPROM_PAGE_BYTES"), macros)
    max_write = None
    if holdup is not None and pwms is not None and pbytes:
        max_write = ((128 + pbytes - 1) // pbytes) * pwms + 1
    assert_formula = bool(re.search(
        r"_Static_assert\s*\(\s*ND_BROWNOUT_MAX_WRITE_MS\s*\(\s*"
        r"BOARD_EEPROM_PAGE_WRITE_MS\s*,\s*BOARD_EEPROM_PAGE_BYTES\s*\)"
        r"\s*<=\s*BOARD_HOLDUP_MS\s*/\s*2u?", strip_comments(cfg_h)))
    facts["meter.holdup_constraint"] = {
        "holdup_ms": holdup,
        "page_write_ms_macro": pwms,
        "page_bytes_macro": pbytes,
        "max_write_ms": max_write,
        "half_holdup_ms": holdup // 2 if holdup is not None else None,
        "static_assert_formula": assert_formula,
        "holds": bool(max_write is not None and holdup is not None
                      and max_write <= holdup / 2),
    }
    default_ms = resolve_expr(
        parse_define(
            read(root, "infra/drivers/storage/eeprom/eeprom.h"),
            "ND_EEPROM_DEFAULT_PAGE_WRITE_MS"), {})
    pw_expr = cfg_field("page_write_ms")
    effective = resolve_expr(pw_expr, macros) if pw_expr else 0
    if effective == 0:
        effective = default_ms
    facts["storage.eeprom_page_write_ms"] = {
        "config": pw_expr if pw_expr else "<driver-default>",
        "effective_ms": effective,
        "max_write_ms": (
            ((128 + (pbytes or 128) - 1) // (pbytes or 128)) * effective + 1
            if effective is not None else None),
    }
    return facts


def extract_regions(root: Path, target: str) -> dict:
    facts = {}
    if target == "idis":
        files = [
            "targets/metering/idis_single/app/wiring_state.h",
            "components/profiles/idis_pack3/cosem/nd_idis_registry.h",
            "components/profiles/idis_pack3/cosem/nd_idis_energy_store.h",
        ]
        macros: dict[str, str] = {}
        for rel in files:
            macros.update(extract_macros(read(root, rel)))
        text = read(root, files[0])
        raw = enum_entries(text, "EEPROM_")
        raw.update(enum_entries(text, "FLASH_"))
        resolved = {key: resolve_expr(value, macros)
                    for key, value in raw.items()}
        facts["storage.region_map"] = {
            "kind": "idis_eeprom_enum", "values": resolved}
        facts["storage.brownout_slots"] = {
            "A": resolved.get("EEPROM_BROWNOUT_A"),
            "B": resolved.get("EEPROM_BROWNOUT_B"),
        }
    else:
        rel = "targets/metering/stategrid_single/app/metering_energy_adapter.h"
        text = read(root, rel)
        macros = extract_macros(text)
        values = {}
        for key in ("STG_ENERGY_SNAPSHOT_OFFSET",
                    "STG_ENERGY_SNAPSHOT_BLOB_BYTES",
                    "STG_ENERGY_LEGACY_BLOCK_OFFSET",
                    "STG_ENERGY_LEGACY_RECORD_OFFSET"):
            values[key] = resolve_expr(parse_define(text, key), macros)
        wh = read(
            root,
            "targets/metering/stategrid_single/app/wiring/wiring_storage.c")
        regs = []
        for op, args in iter_calls(
                wh, ("register_parameter", "register_log", "add_block",
                     "add_device")):
            parts = split_args(args)
            if op == "register_parameter":
                regs.append({"op": op, "device": parts[1],
                             "block": parts[2], "size": parts[3]})
            elif op == "register_log":
                regs.append({"op": op, "device": parts[1],
                             "block": parts[2], "size": parts[5]})
            elif op == "add_block":
                regs.append({"op": op, "device": parts[1],
                             "block": parts[2], "size": parts[3]})
            elif op == "add_device":
                regs.append({"op": op, "device": parts[1],
                             "sector": parts[2]})
        facts["storage.region_map"] = {
            "kind": "stategrid_resource_regions",
            "values": values,
            "registrations": regs,
        }
        facts["storage.brownout_slots"] = None
    return facts


def extract_storage(root: Path, target: str) -> dict:
    facts = extract_eeprom_flash(root, target)
    facts.update(extract_regions(root, target))
    return facts


# ---------------------------------------------------------------- bus/clock
def extract_bus_clock(root: Path, target: str) -> dict:
    bdir = f"{TARGETS[target]}/board"
    bt_h = read(root, f"{bdir}/board_transport.h")
    bt_c = read(root, target_board_file(target, "board_transport.c"))
    facts = {}
    modes = {
        "poll": int_value(parse_define(bt_h, "ND_BOARD_MODE_POLL")),
        "irq": int_value(parse_define(bt_h, "ND_BOARD_MODE_IRQ")),
        "dma": int_value(parse_define(bt_h, "ND_BOARD_MODE_DMA")),
    }

    def mode_value(expr: str | None) -> int | str | None:
        if expr in ("ND_BOARD_MODE_POLL", "ND_BOARD_MODE_IRQ",
                    "ND_BOARD_MODE_DMA"):
            return int_value(parse_define(bt_h, expr))
        return int_value(expr) if expr is not None else None

    facts["bus.transport_defaults"] = {
        "uart_channels": int_value(
            parse_define(bt_h, "ND_BOARD_UART_CHANNELS")),
        "uart_rx_ring": int_value(
            parse_define(bt_h, "ND_BOARD_UART_RX_RING")),
        "uart_rx_timeout_us": int_value(
            parse_define(bt_h, "ND_BOARD_UART_RX_TIMEOUT_US")),
        "spi_timeout_us": int_value(
            parse_define(bt_h, "ND_BOARD_SPI_TIMEOUT_US")),
        "systick_us": int_value(
            parse_define(bt_h, "ND_BOARD_SYSTICK_US")),
        "spi_dma_chunk": int_value(
            parse_define(bt_h, "ND_BOARD_SPI_DMA_CHUNK")),
        "mode_values": modes,
        "uart_default_mode": mode_value(
            parse_define(bt_h, "ND_BOARD_UART_MODE")),
        "spi_default_mode": mode_value(
            parse_define(bt_h, "ND_BOARD_SPI_MODE")),
        "iic_default_mode": mode_value(
            parse_define(bt_h, "ND_BOARD_IIC_MODE")),
        "use_freertos": int_value(
            parse_define(bt_h, "ND_BOARD_USE_FREERTOS")),
    }
    facts["clock.systick_us"] = facts["bus.transport_defaults"]["systick_us"]

    rc = read(root, f"{bdir}/relay_config.h")
    rel = read(root, "infra/soc/v85xxp/v8500/nd_v8500_relay.h")
    tm = re.search(r"tm\.tm_id\s*=\s*([A-Za-z_]\w*)\s*;",
                   strip_comments(rel))
    ts = re.search(r"tm\.stoped\s*=\s*([^;]+)\s*;", strip_comments(rel))
    facts["clock.relay_timer"] = {
        "feedback_ticks": int_value(parse_define(rc, "Relay_Ck_Time")),
        "timeout": int_value(parse_define(rel, "RELAY_PLUSE_WD")),
        "timer_id": tm.group(1) if tm else None,
        "stopped": ts.group(1).strip() if ts else None,
    }
    tlh = read(root, f"{bdir}/time_link_instance.h")
    if "nd_idis_board_time_link" in tlh:
        facts["clock.time_link_api"] = {
            "symbol": "nd_idis_board_time_link",
            "owner": "board_state_member",
        }
    elif "ndv_time_link_root" in tlh:
        facts["clock.time_link_api"] = {
            "symbol": "ndv_time_link_root",
            "owner": "board_root_macro",
        }
    else:
        facts["clock.time_link_api"] = {
            "symbol": "unknown", "owner": "unknown"}

    def clk_cfg(text: str, function: str) -> dict | None:
        body = body_of(text, function)
        if body is None:
            return None
        body = strip_comments(body)
        assigns = {}
        for match in re.finditer(
                r"(?:CLK_Struct\.([A-Za-z0-9_.]+)|(Periphral))\s*=\s*"
                r"([^;]+);", body):
            expr = re.sub(r"\\\s*\n\s*", " ", match.group(3))
            assigns[match.group(1) or match.group(2)] = norm(expr)
        calls = [
            f"{name}({norm(args)})"
            for name, args in re.findall(
                r"\b(CLK_ClockConfig|CLK_AHBPeriphralCmd|"
                r"CLK_APBPeriphralCmd|cm0_systick_init|uart_chl_open)"
                r"\s*\(([^;]*?)\)\s*;", body)]
        return {"assignments": assigns, "calls": calls}

    soc = {}
    target_dir = TARGETS[target]
    sources = sorted(
        p for p in (root / target_dir).rglob("*.c")
        if "/tests/" not in p.as_posix() and "/protocol" not in p.as_posix()
        and "/protocol" not in p.as_posix())
    for path in sources:
        text = path.read_text(encoding="utf-8", errors="replace")
        if "CLK_ClockConfig" not in text:
            continue
        for name, _body in func_bodies(text):
            cfg = clk_cfg(text, name)
            if cfg and "CLK_ClockConfig" in " ".join(cfg["calls"]):
                soc[name] = cfg
    if soc:
        facts["clock.soc_config"] = {"explicit_clk_config": True,
                                     "functions": soc}
    else:
        facts["clock.soc_config"] = {"explicit_clk_config": False}

    if target == "idis":
        uart_text = read(
            root, "targets/metering/idis_single/app/board_ports.c")
        uart_src = {"uart_485_config": "uart_485",
                    "uart_module_config": "uart_module",
                    "uart_ir_config": "uart_ir"}
    else:
        uart_text = read(
            root, "targets/metering/stategrid_single/app/driver_entry.c")
        uart_src = {"Uart_InitType_485": "uart_485",
                    "Uart_InitType_module": "uart_module",
                    "Uart_InitType_ir": "uart_ir"}
    uarts = {}
    for src_name, key in uart_src.items():
        match = re.search(
            rf"\b{re.escape(src_name)}\s*=\s*\{{(.*?)\}}\s*;",
            strip_comments(uart_text), re.DOTALL)
        if match:
            uarts[key] = [norm(x) for x in match.group(1).split(",")
                          if x.strip()]
    rn = read(root, target_board_file(target, "board_rn8209.c"))
    match = re.search(r"rn8209_uart_config\s*=\s*\{(.*?)\}\s*;",
                      strip_comments(rn), re.DOTALL)
    if match:
        uarts["rn8209"] = [norm(x) for x in match.group(1).split(",")
                           if x.strip()]
    facts["bus.uart_configs"] = uarts
    iic = read(root, "infra/soc/v85xxp/v8500/nd_v8500_iic.c")
    facts["bus.iic_init_calls"] = calls_in(
        body_of(iic, "nd_board_iic_init") or "")

    def callbacks(text: str) -> list[list[str]]:
        out = []
        for match in re.finditer(r"\.bus\s*=\s*\{(.*?)\}",
                                 strip_comments(text), re.DOTALL):
            fields = re.findall(
                r"\.(write|read|delay_us|transfer|cs|power|select|reset)\s*"
                r"=\s*([A-Za-z_]\w*)", match.group(1))
            out.append(sorted(f"{key}={value}" for key, value in fields))
        return out

    ee_file = read(root, target_board_file(target, "board_eeprom.c"))
    fl_file = read(root, target_board_file(target, "board_flash.c"))
    es_file = read(root, target_board_file(target, "board_esam.c"))
    facts["bus.eeprom_callbacks"] = callbacks(ee_file)
    facts["bus.flash_callbacks"] = callbacks(fl_file)
    facts["bus.esam_callbacks"] = callbacks(es_file)
    facts["bus.rn8209_callbacks"] = callbacks(rn)
    facts["bus.flash_init_calls"] = calls_in(body_of(fl_file, "board_flash")
                                             or "")
    spi = read(root, target_board_file(target, "board_spi.c"))
    spi_core = read(root, "infra/soc/v85xxp/v8500/nd_v8500_spi.h")
    facts["bus.spi_driver"] = {
        "mode3": "nd_v8500_spi_send_byte_mode3" in spi_core
                 and "nd_v8500_spi_recive_byte_mode3" in spi_core,
        "init_calls": calls_in(body_of(spi, "nd_board_spi_init") or ""),
    }
    facts["bus.transport_semaphore"] = {
        "op_semaphore": (
            "static" if "xSemaphoreCreateBinaryStatic" in bt_c
            else "dynamic" if "xSemaphoreCreateBinary" in bt_c
            else "none"),
        "sem_storage": "sem_storage" in strip_comments(bt_h),
    }
    stop = re.search(r"void\s+nd_board_spi_dma_hw_stop\s*\(([^)]*)\)",
                     strip_comments(bt_h))
    wait = re.search(r"void\s+nd_board_spi_dma_hw_wait_idle\s*\(([^)]*)\)",
                     strip_comments(bt_h))
    spih = read(root, f"{bdir}/spi_driver.h")
    binders = [name for name, body in func_bodies(spi)
               if "hw_ctx = state" in strip_comments(body)]
    facts["bus.transport_dma_hw"] = {
        "hw_stop_params": norm(stop.group(1)) if stop else None,
        "hw_wait_idle_params": norm(wait.group(1)) if wait else None,
        "spi_bind_symbol": (
            "nd_board_spi_bind" in strip_comments(bt_h)
            or "nd_board_spi_bind" in strip_comments(spih)),
        "dma_hw_ctx_setter": binders,
    }
    bstate = read(root, f"{bdir}/board_state.h")
    facts["bus.transport_uart_irq"] = {
        "storage": (
            "per_channel_struct" if "nd_idis_uart_irq_t" in bstate
            else "state_arrays" if "uart_irq[ND_BOARD_UART_CHANNELS]" in bstate
            or "uart_tx[ND_BOARD_UART_CHANNELS]" in bstate else "unknown"),
    }
    uh = strip_comments(read(root, f"{bdir}/uart_driver.h"))
    cb = re.search(r"struct\s+uart_chl_init_t\s*\{(.*?)\}\s*;", uh,
                   re.DOTALL)
    api = {}
    if cb:
        body = cb.group(1)
        recv = re.search(
            r"void\s*\(\s*\*\s*CallBackReceiveTimeOut\s*\)\s*\(([^)]*)\)",
            body)
        send = re.search(
            r"void\s*\(\s*\*\s*CallBackSendTimeOut\s*\)\s*\(([^)]*)\)", body)
        api["receive_cb"] = norm(recv.group(1)) if recv else None
        api["send_cb"] = norm(send.group(1)) if send else None
        api["param_field"] = (
            "CallBackSendPara" if "CallBackSendPara" in body
            else "CallBackPara" if "CallBackPara" in body else None)
    facts["bus.uart_callback_api"] = api
    return facts


# ---------------------------------------------------------------- startup
def reset_ops(body: str) -> list[str]:
    text = strip_comments(body)
    positions = []
    if "_sidata" in text and "_sdata" in text and "_edata" in text:
        positions.append((text.find("_sidata"), "copy_sdata"))
    if "_sbss" in text and "_ebss" in text:
        positions.append((text.find("_sbss"), "zero_bss"))
    main = re.search(r"\bmain\s*\(", text)
    if main:
        positions.append((main.start(), "call_main"))
    return [name for _, name in sorted(positions)]


def vector_entries(text: str) -> list[str] | None:
    text = strip_comments(text)
    match = re.search(
        r"void\s*\(\s*\*\s*const\s+(?:vector_table|vectors)\s*\[\s*\]\s*\)"
        r"\s*\(void\)\s*=\s*\{(.*?)\}\s*;", text, re.DOTALL)
    if not match:
        return None
    items = []
    for part in match.group(1).split(","):
        item = norm(part)
        if not item:
            continue
        mm = re.search(r"([A-Za-z_]\w*)\s*\)?$", item)
        items.append(mm.group(1) if mm else item)
    return items


def extract_startup(root: Path, target: str) -> dict:
    bdir = f"{TARGETS[target]}/board"
    facts = {}
    if target == "idis":
        startup = read(
            root, "targets/metering/idis_single/app/startup.c")
        facts["startup.reset_handler"] = reset_ops(
            body_of(startup, "Reset_Handler") or "")
        eb = read(
            root, "targets/metering/idis_single/app/entry_baremetal.c")
        ef = read(
            root, "targets/metering/idis_single/app/entry_freertos.c")
        wp = read(
            root, "targets/metering/idis_single/app/wiring_power.c")
        bp = read(
            root, "targets/metering/idis_single/app/board_ports.c")
        facts["startup.sequences"] = {
            "entry_baremetal_main": calls_in(body_of(eb, "main") or ""),
            "entry_freertos_main": calls_in(body_of(ef, "main") or ""),
            "board_bind": calls_in(body_of(bp, "board_bind") or ""),
            "idis_app_init": calls_in(body_of(wp, "idis_app_init") or ""),
        }
        facts["clock.init_sequences"] = {
            "entry_baremetal_main": [
                x for x in calls_in(body_of(eb, "main") or "")
                if x in ("mcu_init", "cm0_systick_init", "ndv_timer_init",
                         "ndv_timer_reset", "idis_app_init")],
            "entry_freertos_main": [
                x for x in calls_in(body_of(ef, "main") or "")
                if x in ("mcu_init", "cm0_systick_init", "ndv_timer_init",
                         "ndv_timer_reset", "idis_app_init")],
            "idis_app_init": [
                x for x in calls_in(body_of(wp, "idis_app_init") or "")
                if x in ("rtc_init", "read_mcu_rtc")],
        }
        facts["init.board_eeprom"] = calls_in(
            body_of(read(root, target_board_file(target, "board_eeprom.c")), "board_eeprom")
            or "")
        facts["init.board_flash"] = calls_in(
            body_of(read(root, target_board_file(target, "board_flash.c")), "board_flash") or "")
        facts["init.board_esam"] = calls_in(
            body_of(read(root, target_board_file(target, "board_esam.c")), "board_esam") or "")
        facts["init.board_rn8209"] = {
            "board_bind": calls_in(body_of(bp, "board_bind") or ""),
            "board_rn8209_init": calls_in(
                body_of(read(root, target_board_file(target, "board_rn8209.c")),
                        "board_rn8209_init") or ""),
        }
        facts["init.board_uart"] = {
            "board_uart_init": calls_in(
                body_of(bp, "board_uart_init") or ""),
        }
        facts["startup.vector_table"] = vector_entries(startup)
    else:
        startup = read(
            root, "targets/metering/stategrid_single/firmware/gnu/startup.c")
        facts["startup.reset_handler"] = reset_ops(
            body_of(startup, "Reset_Handler") or "")
        me = read(
            root,
            "targets/metering/stategrid_single/app/stategrid_meter_entry.c")
        de = read(
            root, "targets/metering/stategrid_single/app/driver_entry.c")
        wp = read(
            root,
            "targets/metering/stategrid_single/app/wiring/wiring_power.c")
        facts["startup.sequences"] = {
            "main": calls_in(body_of(me, "main") or ""),
            "dev_init": calls_in(body_of(de, "dev_init") or ""),
            "stategrid_wiring_power_init": calls_in(
                body_of(wp, "stategrid_wiring_power_init") or ""),
            "stategrid_wiring_all": calls_in(
                body_of(me, "stategrid_wiring_all") or ""),
        }
        facts["clock.init_sequences"] = {
            "main": [
                x for x in calls_in(body_of(me, "main") or "")
                if x in ("mcu_init", "cm0_systick_init", "ndv_timer_init",
                         "ndv_timer_reset", "dev_init", "board_irq_bind")],
            "stategrid_wiring_power_init": [
                x for x in calls_in(
                    body_of(wp, "stategrid_wiring_power_init") or "")
                if x in ("rtc_init", "read_mcu_rtc")],
            "report_port_open": [
                x for x in calls_in(body_of(de, "report_port_open") or "")
                if x in ("cm0_systick_init", "uart_chl_open")],
        }
        facts["init.board_eeprom"] = calls_in(
            body_of(read(root, target_board_file(target, "board_eeprom.c")), "board_eeprom")
            or "")
        facts["init.board_flash"] = calls_in(
            body_of(read(root, target_board_file(target, "board_flash.c")), "board_flash") or "")
        facts["init.board_esam"] = calls_in(
            body_of(read(root, target_board_file(target, "board_esam.c")), "board_esam") or "")
        facts["init.board_rn8209"] = {
            "board_rn8209": calls_in(
                body_of(read(root, target_board_file(target, "board_rn8209.c")),
                        "board_rn8209") or ""),
        }
        facts["init.board_uart"] = {
            "communication_chlx_init": calls_in(
                body_of(de, "communication_chlx_init") or ""),
        }
        facts["startup.vector_table"] = vector_entries(startup)
    return facts


def extract_structure(root: Path, target: str) -> dict:
    bdir = root / TARGETS[target] / "board"
    files = sorted(p.name for p in bdir.iterdir()
                   if p.is_file() or p.is_symlink())
    return {"structure.board_files": files}


def extract_all(root: Path, target: str) -> dict:
    facts = {}
    facts.update(extract_structure(root, target))
    facts.update(extract_pins(root, target))
    facts.update(extract_bus_clock(root, target))
    facts.update(extract_storage(root, target))
    facts.update(extract_startup(root, target))
    return facts


# ---------------------------------------------------------------- checks
def validate_structure(root: Path) -> list[str]:
    errors: list[str] = []
    for target, rel in TARGETS.items():
        bdir = root / rel / "board"
        other = "stategrid_single" if target == "idis" else "idis_single"
        if bdir.is_symlink():
            errors.append(
                f"board directory symlink is not allowed: {rel}/board")
            continue
        if not bdir.is_dir():
            errors.append(f"missing board directory: {rel}/board")
            continue
        for path in sorted(bdir.rglob("*")):
            rpath = path.relative_to(root).as_posix()
            if path.is_symlink():
                errors.append(f"board symlink is not allowed: {rpath}")
                continue
            if not path.is_file() or path.suffix not in (".c", ".h", ".txt"):
                continue
            text = path.read_text(encoding="utf-8", errors="replace")
            for token in FORBIDDEN_TOKENS:
                if re.search(rf"\b{re.escape(token)}\b", text):
                    errors.append(
                        f"{rpath}: forbidden board abstraction token {token!r}")
            for match in re.finditer(r'^\s*#\s*include\s+"([^"]+)"',
                                     text, re.M):
                include = match.group(1)
                if other in include:
                    errors.append(
                        f"{rpath}: cross-target include is not allowed: "
                        f"{include}")
                if any(token in include for token in FORBIDDEN_TOKENS):
                    errors.append(
                        f"{rpath}: forbidden shared-driver include: {include}")
    return errors


def load_baseline(path: Path) -> tuple[dict, list, list[str]]:
    errors: list[str] = []
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        return {}, [], [f"cannot read baseline {path}: {exc}"]
    if not isinstance(data, dict):
        return {}, [], [f"{path}: baseline must be a JSON object"]
    shared = data.get("shared")
    diffs = data.get("intentional_diffs")
    if not isinstance(shared, dict):
        errors.append(f"{path}: 'shared' must be an object")
        shared = {}
    if not isinstance(diffs, list):
        errors.append(f"{path}: 'intentional_diffs' must be a list")
        diffs = []
    seen = set(shared)
    for index, entry in enumerate(diffs):
        if not isinstance(entry, dict):
            errors.append(f"{path}: intentional_diffs[{index}] must be "
                          "an object")
            continue
        key = entry.get("key")
        if not isinstance(key, str) or not key:
            errors.append(f"{path}: intentional_diffs[{index}] missing key")
            continue
        if key in seen:
            errors.append(f"{path}: duplicate fact key {key!r}")
        seen.add(key)
        if entry.get("dimension") not in DIMENSIONS:
            errors.append(f"{path}: {key}: unknown dimension "
                          f"{entry.get('dimension')!r}")
        for field in ("reason", "invariant"):
            if not isinstance(entry.get(field), str) or not entry[field].strip():
                errors.append(f"{path}: {key}: missing {field}")
        if "idis" not in entry or "stategrid" not in entry:
            errors.append(f"{path}: {key}: needs both idis and stategrid "
                          "values")
        if entry.get("idis") == entry.get("stategrid"):
            errors.append(f"{path}: {key}: intentional diff values are equal")
    return shared, diffs, errors


def check_repository(root: Path,
                     baseline_path: Path | None = None) -> tuple[list[str], str]:
    baseline_path = baseline_path or root / BASELINE_REL
    errors = validate_structure(root)
    if errors:
        return errors, "structure error"
    shared, diffs, baseline_errors = load_baseline(baseline_path)
    errors.extend(baseline_errors)
    facts = {target: extract_all(root, target) for target in TARGETS}
    idis, stategrid = facts["idis"], facts["stategrid"]
    diff_by_key = {entry["key"]: entry for entry in diffs
                   if isinstance(entry, dict) and isinstance(
                       entry.get("key"), str)}
    expected_keys = set(shared) | set(diff_by_key)
    actual_keys = set(idis) | set(stategrid)
    for key in sorted(actual_keys - expected_keys):
        errors.append(f"unclassified board fact {key!r}: add it to shared or "
                      "intentional_diffs")
    for key in sorted(expected_keys - actual_keys):
        errors.append(f"baseline fact {key!r} was not extracted")
    for key, expected in sorted(shared.items()):
        left = idis.get(key, MISSING)
        right = stategrid.get(key, MISSING)
        if left == MISSING or right == MISSING:
            continue
        if left != right:
            errors.append(
                f"unregistered intentional diff: {key}: "
                f"idis={json.dumps(left, sort_keys=True)} "
                f"stategrid={json.dumps(right, sort_keys=True)}")
        elif left != expected:
            errors.append(
                f"contract value drift: {key}: expected "
                f"{json.dumps(expected, sort_keys=True)}, got "
                f"{json.dumps(left, sort_keys=True)}")
    for key, entry in sorted(diff_by_key.items()):
        left = idis.get(key, MISSING)
        right = stategrid.get(key, MISSING)
        if left == MISSING or right == MISSING:
            continue
        if left == right:
            errors.append(f"registered intentional diff no longer differs: "
                          f"{key}")
        elif (left != entry.get("idis")
              or right != entry.get("stategrid")):
            errors.append(
                f"registered intentional diff changed: {key}: "
                f"expected idis={json.dumps(entry.get('idis'), sort_keys=True)} "
                f"stategrid={json.dumps(entry.get('stategrid'), sort_keys=True)}")
    summary = (
        f"shared {len(shared)} facts, intentional {len(diff_by_key)} diffs, "
        f"pins {sum(1 for k in idis if k.startswith('pins.'))}, "
        f"board files {len(idis['structure.board_files'])}/"
        f"{len(stategrid['structure.board_files'])}"
    )
    return errors, summary


# ---------------------------------------------------------------- self-check
FIXTURE_DIRS = ("targets/metering/idis_single/board",
                "targets/metering/stategrid_single/board")
FIXTURE_FILES = (
    "infra/drivers/storage/eeprom/eeprom.h",
    "components/profiles/idis_pack3/cosem/nd_idis_registry.h",
    "components/profiles/idis_pack3/cosem/nd_idis_energy_store.h",
    "targets/metering/idis_single/app/board_ports.c",
    "targets/metering/idis_single/app/wiring_state.h",
    "targets/metering/idis_single/app/wiring_power.c",
    "targets/metering/idis_single/app/entry_baremetal.c",
    "targets/metering/idis_single/app/entry_freertos.c",
    "targets/metering/idis_single/app/startup.c",
    "targets/metering/stategrid_single/app/metering_energy_adapter.h",
    "targets/metering/stategrid_single/app/wiring/wiring_storage.c",
    "targets/metering/stategrid_single/app/wiring/wiring_power.c",
    "targets/metering/stategrid_single/app/stategrid_meter_entry.c",
    "targets/metering/stategrid_single/app/driver_entry.c",
    "targets/metering/stategrid_single/firmware/gnu/startup.c",
    "infra/soc/v85xxp/v8500/nd_v8500_iic.c",
    "infra/soc/v85xxp/v8500/nd_v8500_relay.h",
    "infra/soc/v85xxp/v8500/nd_v8500_spi.h",
)


def copy_fixture(source: Path, destination: Path) -> None:
    for rel in FIXTURE_DIRS:
        shutil.copytree(source / rel, destination / rel)
    for rel in FIXTURE_FILES:
        target = destination / rel
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source / rel, target)
    baseline = destination / BASELINE_REL
    baseline.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(source / BASELINE_REL, baseline)


def replace_once(path: Path, old: str, new: str) -> None:
    text = path.read_text(encoding="utf-8")
    if old not in text:
        raise AssertionError(f"fixture text not found in {path}: {old!r}")
    path.write_text(text.replace(old, new, 1), encoding="utf-8")


def self_check(source: Path | None = None) -> list[str]:
    source = source or ROOT
    failures: list[str] = []
    cases: list[tuple[str, str, object]] = []

    def case(name: str, expected: str, mutator) -> None:
        cases.append((name, expected, mutator))

    def pins(root: Path) -> None:
        replace_once(
            root / "targets/metering/idis_single/board/idis_board_pins.c",
            "nd_pin_write(GPIOC_DAT, 0, high);",
            "nd_pin_write(GPIOC_DAT, 1, high);")

    def clock(root: Path) -> None:
        replace_once(
            root / "targets/metering/idis_single/board/board_transport.h",
            "#define ND_BOARD_SYSTICK_US 10000u",
            "#define ND_BOARD_SYSTICK_US 20000u")

    def storage(root: Path) -> None:
        replace_once(
            root / "targets/metering/idis_single/app/wiring_state.h",
            "EEPROM_BROWNOUT_A = 0xF000u,",
            "EEPROM_BROWNOUT_A = 0xF010u,")

    def page_write_ms(root: Path) -> None:
        replace_once(
            root / "targets/metering/idis_single/board/idis_board_eeprom.c",
            ".page_write_ms = 5u,",
            ".page_write_ms = 7u,")

    def page_bytes(root: Path) -> None:
        replace_once(
            root / "targets/metering/idis_single/board/idis_board_eeprom.c",
            ".page_size = 0x80,",
            ".page_size = 0x40,")

    def bus_mode(root: Path) -> None:
        replace_once(
            root / "targets/metering/idis_single/app/board_ports.c",
            "UART_FIRSTBIT_LSB, 9600,",
            "UART_FIRSTBIT_LSB, 19200,")

    def startup_order(root: Path) -> None:
        path = root / "targets/metering/idis_single/app/wiring_power.c"
        replace_once(
            path,
            "    board_store_init(&idis_storage()->board);\n"
            "    board_flash_init(&idis_storage()->board);\n",
            "    board_flash_init(&idis_storage()->board);\n"
            "    board_store_init(&idis_storage()->board);\n")

    def unregistered(root: Path) -> None:
        replace_once(
            root / "targets/metering/idis_single/board/board_transport.h",
            "#define ND_BOARD_SPI_DMA_CHUNK 256u",
            "#define ND_BOARD_SPI_DMA_CHUNK 512u")

    def diff_changed(root: Path) -> None:
        replace_once(
            root / "targets/metering/stategrid_single/board/sg_board_eeprom.c",
            ".page_write_ms = 5u,",
            ".page_write_ms = 6u,")

    def contract_drift(root: Path) -> None:
        for target in ("idis_single", "stategrid_single"):
            replace_once(
                root / f"targets/metering/{target}/board/board_transport.h",
                "#define ND_BOARD_SYSTICK_US 10000u",
                "#define ND_BOARD_SYSTICK_US 20000u")

    def symlink(root: Path) -> None:
        path = root / "targets/metering/idis_single/board/idis_board_pins.c"
        target = root / "targets/metering/stategrid_single/board/sg_board_pins.c"
        path.unlink()
        path.symlink_to(target)

    def cross_include(root: Path) -> None:
        path = root / "targets/metering/idis_single/board/idis_board_io.c"
        path.write_text(
            '#include "targets/metering/stategrid_single/board/board_io.h"\n'
            + path.read_text(encoding="utf-8"), encoding="utf-8")

    def shared_driver_include(root: Path) -> None:
        path = root / "targets/metering/idis_single/board/idis_board_io.c"
        path.write_text(
            '#include "components/board_ops.h"\n'
            + path.read_text(encoding="utf-8"), encoding="utf-8")

    def board_dir_symlink(root: Path) -> None:
        path = root / "targets/metering/idis_single/board"
        other = root / "targets/metering/stategrid_single/board"
        shutil.rmtree(path)
        path.symlink_to(other)

    def board_ops(root: Path) -> None:
        path = root / "targets/metering/idis_single/board/idis_board_io.c"
        path.write_text(path.read_text(encoding="utf-8") + "int board_ops;\n",
                        encoding="utf-8")

    def device_ops(root: Path) -> None:
        path = root / "targets/metering/stategrid_single/board/sg_board_io.c"
        path.write_text(path.read_text(encoding="utf-8") + "int device_ops;\n",
                        encoding="utf-8")

    def registry(root: Path) -> None:
        path = root / "targets/metering/idis_single/board/board_state.h"
        path.write_text(
            path.read_text(encoding="utf-8") + "int driver_registry;\n",
            encoding="utf-8")

    def file_set(root: Path) -> None:
        path = root / "targets/metering/idis_single/board/extra_driver.c"
        path.write_text("int extra;\n", encoding="utf-8")

    case("pins", "pins.esam_pins.nd_esam_cs_set", pins)
    case("clock", "clock.systick_us", clock)
    case("storage", "storage.brownout_slots", storage)
    case("page-write-ms", "storage.eeprom_page_write_ms", page_write_ms)
    case("page-bytes", "storage.eeprom_page_bytes", page_bytes)
    case("bus-mode", "bus.uart_configs", bus_mode)
    case("startup-order", "startup.sequences", startup_order)
    case("unregistered-diff", "unregistered intentional diff", unregistered)
    case("registered-diff-changed", "storage.eeprom_page_write_ms",
         diff_changed)
    case("contract-drift", "contract value drift", contract_drift)
    case("symlink", "symlink", symlink)
    case("board-dir-symlink", "board directory symlink", board_dir_symlink)
    case("cross-target-include", "cross-target include", cross_include)
    case("shared-driver-include", "forbidden shared-driver include",
         shared_driver_include)
    case("board-ops", "forbidden board abstraction token",
         board_ops)
    case("device-ops", "forbidden board abstraction token", device_ops)
    case("driver-registry", "forbidden board abstraction token", registry)
    case("file-set", "structure.board_files", file_set)

    with tempfile.TemporaryDirectory(prefix="board-contract-") as tmp:
        base = Path(tmp)
        clean = base / "clean"
        clean.mkdir()
        copy_fixture(source, clean)
        errors, _ = check_repository(clean)
        if errors:
            failures.append("clean fixture rejected: " + "; ".join(errors))
        for name, expected, mutator in cases:
            root = base / name
            shutil.copytree(clean, root, symlinks=True)
            try:
                mutator(root)
            except Exception as exc:
                failures.append(f"{name}: fixture mutation failed: {exc}")
                continue
            errors, _ = check_repository(root)
            if not errors:
                failures.append(f"{name}: negative case was accepted")
            elif not any(expected in error for error in errors):
                failures.append(
                    f"{name}: failed for an unexpected reason: "
                    + "; ".join(errors[:3]))
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--self-check", action="store_true")
    args = parser.parse_args()
    source = args.root.resolve()
    failures = self_check(source if (source / BASELINE_REL).is_file() else None)
    if failures:
        for failure in failures:
            print(f"board contract drift self-check: {failure}",
                  file=sys.stderr)
        return 1
    if args.self_check:
        print("board contract drift self-check ok: clean fixture and 18 "
              "negative cases rejected")
        return 0
    errors, summary = check_repository(source)
    for error in errors:
        print(f"error: {error}")
    if errors:
        print("board contract drift: FAILED")
        return 1
    print(f"board contract drift ok ({summary})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
