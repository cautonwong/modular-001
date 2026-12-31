#!/usr/bin/env python3
"""Check the brownout EEPROM timing and power-off energy invariants.

Runs an embedded positive/negative self-check, then scans the real repository:
the EEPROM driver/page-write configuration, the State Grid legacy power-off
path, the dirty-page mirror, the watchdog boundaries, and the timing-budget
record must agree. The hardware hold-up capacitor remains a HIL-pending item.
"""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FILES = {
    "eeprom_h": "infra/drivers/storage/eeprom/eeprom.h",
    "eeprom_c": "infra/drivers/storage/eeprom/eeprom.c",
    "idis_board": "targets/metering/idis_single/board/idis_board_eeprom.c",
    "stg_board": "targets/metering/stategrid_single/board/sg_board_eeprom.c",
    "idis_cfg": "targets/metering/idis_single/board/meter_config.h",
    "stg_cfg": "targets/metering/stategrid_single/board/meter_config.h",
    "stg_entry": "targets/metering/stategrid_single/app/stategrid_meter_entry.c",
    "stg_base": "targets/metering/stategrid_single/app/apps/app_meter_base_entry.c",
    "energy_engine": "targets/metering/stategrid_single/app/metering/energy_engine.c",
    "adapter": "targets/metering/stategrid_single/app/metering_energy_adapter.c",
    "timing_doc": "docs/design/timing-budget.md",
}
COMMENTS = re.compile(r"/\*.*?\*/|//[^\n]*", re.DOTALL)
DEFINE = re.compile(r"^\s*#\s*define\s+([A-Za-z_]\w*)\s+(.+?)\s*$", re.MULTILINE)
INT = re.compile(r"^\s*(0[xX][0-9a-fA-F]+|\d+)[uUlL]*\s*$")


def strip_comments(text: str) -> str:
    return COMMENTS.sub(" ", text)


def macros(text: str) -> dict[str, str]:
    cleaned = strip_comments(text)
    return {match.group(1): match.group(2).strip()
            for match in DEFINE.finditer(cleaned)}


def int_value(expr: str | None) -> int | None:
    if expr is None:
        return None
    match = INT.match(expr)
    if not match:
        return None
    return int(match.group(1), 0)


def resolve(expr: str | None, table: dict[str, str]) -> int | None:
    if expr is None:
        return None
    text = re.sub(r"\b(0[xX][0-9a-fA-F]+|\d+)[uUlL]+\b", r"\1", expr.strip())
    for _ in range(12):
        updated = re.sub(
            r"\b[A-Za-z_]\w*\b",
            lambda m: str(resolve(table[m.group(0)], table))
            if m.group(0) in table and resolve(table[m.group(0)], table) is not None
            else m.group(0),
            text)
        if updated == text:
            break
        text = updated
    if not re.fullmatch(r"[0-9xXa-fA-F\s()+\-*/%]+", text):
        return None
    try:
        return int(eval(text, {"__builtins__": {}}, {}))
    except Exception:
        return None


def function_body(text: str, name: str) -> str | None:
    cleaned = strip_comments(text)
    match = re.search(rf"\b{name}\s*\([^;{{}}]*\)\s*\{{", cleaned)
    if match is None:
        return None
    start = match.end() - 1
    depth = 0
    for index in range(start, len(cleaned)):
        if cleaned[index] == "{":
            depth += 1
        elif cleaned[index] == "}":
            depth -= 1
            if depth == 0:
                return cleaned[start + 1:index]
    return None


def check_fixture(files: dict[str, str]) -> list[str]:
    errors: list[str] = []
    eeprom_h = strip_comments(files["eeprom_h"])
    eeprom_c = strip_comments(files["eeprom_c"])
    default_ms = int_value(macros(eeprom_h).get("ND_EEPROM_DEFAULT_PAGE_WRITE_MS"))
    if default_ms != 5:
        errors.append("ND_EEPROM_DEFAULT_PAGE_WRITE_MS must be 5u, got "
                      f"{default_ms}")

    write_body = function_body(eeprom_c, "nd_eeprom_write")
    if write_body is None:
        errors.append("eeprom.c: nd_eeprom_write function not found")
    else:
        if "2000000" in write_body:
            errors.append("eeprom.c: nd_eeprom_write still contains the "
                          "unbounded 2000000 loop guard")
        if "nd_eeprom_async_abort" not in write_body:
            errors.append("eeprom.c: nd_eeprom_write timeout must call "
                          "nd_eeprom_async_abort")
        for token in ("ND_EEPROM_WRITE_ATTEMPTS", "ND_EEPROM_VERIFY_CHUNK",
                      "page_write_ms", "page_size"):
            if token not in write_body:
                errors.append(f"eeprom.c: nd_eeprom_write deadline misses "
                              f"{token}")
        if "max_ms" not in write_body and "deadline" not in write_body:
            errors.append("eeprom.c: nd_eeprom_write has no millisecond deadline")

    shared_macros = dict(macros(eeprom_h))
    for key, cfg_key in (("idis_board", "idis_cfg"),
                         ("stg_board", "stg_cfg")):
        config_text = strip_comments(files[cfg_key])
        table = dict(shared_macros)
        table.update(macros(config_text))
        match = re.search(r"\.page_write_ms\s*=\s*([^,\s}]+)", files[key])
        if match is None:
            errors.append(f"{FILES[key]}: missing .page_write_ms = 5u")
            continue
        effective = resolve(match.group(1), table)
        if effective != 5:
            errors.append(f"{FILES[key]}: page_write_ms resolves to "
                          f"{effective}, expected 5")
        if default_ms is not None and effective != default_ms:
            errors.append(f"{FILES[key]}: page_write_ms {effective} disagrees "
                          f"with ND_EEPROM_DEFAULT_PAGE_WRITE_MS {default_ms}")
        size_match = re.search(r"\.page_size\s*=\s*([^,\s}]+)", files[key])
        if size_match is None or resolve(size_match.group(1), table) != 128:
            errors.append(f"{FILES[key]}: page_size must be 128 bytes")

    for key in ("idis_cfg", "stg_cfg"):
        text = strip_comments(files[key])
        table = macros(text)
        holdup = int_value(table.get("BOARD_HOLDUP_MS"))
        page_ms = int_value(table.get("BOARD_EEPROM_PAGE_WRITE_MS"))
        page_bytes = int_value(table.get("BOARD_EEPROM_PAGE_BYTES"))
        if (holdup is None or page_ms is None or page_bytes is None
                or page_ms != 5):
            errors.append(f"{FILES[key]}: hold-up/page-write macros invalid")
            continue
        delta_ms = ((128 + page_bytes - 1) // page_bytes) * page_ms + 1
        if delta_ms > holdup // 2:
            errors.append(f"{FILES[key]}: brownout delta {delta_ms} ms exceeds "
                          f"half hold-up {holdup // 2} ms")
        if not re.search(r"_Static_assert\s*\([^;]*ND_BROWNOUT_MAX_WRITE_MS"
                         r"[^;]*BOARD_HOLDUP_MS\s*/\s*2u?[^;]*;", text,
                         re.DOTALL):
            errors.append(f"{FILES[key]}: missing brownout _Static_assert")
        if key == "stg_cfg":
            pages = int_value(table.get("STG_POWEROFF_MAX_PAGES"))
            write_ms = resolve(table.get("STG_POWEROFF_MAX_WRITE_MS"), table)
            budget = int_value(table.get("STG_LEGACY_POWEROFF_HOLDUP_BUDGET_MS"))
            if pages is None or write_ms is None or budget is None:
                errors.append(f"{FILES[key]}: power-off budget macros missing")
            else:
                if write_ms != pages * 5:
                    errors.append(f"{FILES[key]}: STG_POWEROFF_MAX_WRITE_MS "
                                  f"{write_ms} != {pages} * 5")
                if write_ms > budget:
                    errors.append(f"{FILES[key]}: STG_POWEROFF_MAX_WRITE_MS "
                                  f"{write_ms} exceeds budget {budget}")
                if not re.search(r"_Static_assert\s*\([^;]*"
                                 r"STG_POWEROFF_MAX_WRITE_MS[^;]*"
                                 r"STG_LEGACY_POWEROFF_HOLDUP_BUDGET_MS[^;]*;",
                                 text, re.DOTALL):
                    errors.append(f"{FILES[key]}: missing _Static_assert for "
                                  "STG_POWEROFF_MAX_WRITE_MS")

    poweroff = function_body(files["stg_base"], "PowerOff_Save_data")
    if poweroff is None:
        errors.append("PowerOff_Save_data not found in app_meter_base_entry.c")
    else:
        if poweroff.count("mcu_clear_watchdog") < 5:
            errors.append("PowerOff_Save_data: missing stage-boundary "
                          "mcu_clear_watchdog calls")
        if "Energy_Meter_PowerOFF" not in poweroff:
            errors.append("PowerOff_Save_data: Energy_Meter_PowerOFF missing")
        if "nd_storage_persist_block" not in poweroff:
            errors.append("PowerOff_Save_data: nd_storage_persist_block missing")
        if poweroff.count("metering_energy_commit") != 1:
            errors.append("PowerOff_Save_data: expected exactly one "
                          "metering_energy_commit call")
    if "PowerOff_Save_data" not in files["stg_entry"]:
        errors.append("stategrid_meter_entry.c: PowerOff_Save_data not called")
    engine = strip_comments(files["energy_engine"])
    poweroff_energy = function_body(engine, "Energy_Meter_PowerOFF")
    saver = function_body(engine, "save_updates")
    if (poweroff_energy is None
            or not re.search(r"add_pulses\s*\(\s*instance\s*,\s*&update\s*\)",
                             poweroff_energy)):
        errors.append("Energy_Meter_PowerOFF: pulse add missing")
    elif "metering_energy_commit" in poweroff_energy:
        errors.append("Energy_Meter_PowerOFF: must not commit a second snapshot")
    if saver is None or "metering_energy_commit" not in saver:
        errors.append("save_updates: regular threshold commit missing")
    adapter = strip_comments(files["adapter"])
    add_body = function_body(adapter, "metering_energy_add")
    if add_body is None or "persist(" in add_body:
        errors.append("metering_energy_add: must not persist inside add")
    mirror = function_body(adapter, "nd_storage_persist_block")
    if (mirror is None or "nd_storage_write" not in mirror
            or "0x80u" not in mirror):
        errors.append("nd_storage_persist_block: page split mirror missing")
    doc = files["timing_doc"]
    for token in ("STG_POWEROFF_MAX_PAGES", "10 次", "50 ms", "5 ms", "HIL"):
        if token not in doc:
            errors.append(f"timing-budget.md: missing {token!r}")
    return errors


def fixture() -> dict[str, str]:
    eeprom_h = ("#define ND_EEPROM_DEFAULT_PAGE_WRITE_MS 5u\n"
                "#define ND_EEPROM_WRITE_ATTEMPTS 8u\n"
                "#define ND_EEPROM_VERIFY_CHUNK 32u\n")
    eeprom_c = (
        "int nd_eeprom_write(nd_eeprom_t *dev, uint32_t addr, const uint8_t *buf, uint16_t len)\n"
        "{\n"
        "    uint32_t pages = ((uint32_t)len + dev->config.page_size - 1u) / dev->config.page_size + 1u;\n"
        "    uint32_t chunks = ((uint32_t)dev->config.page_size + ND_EEPROM_VERIFY_CHUNK - 1u) / ND_EEPROM_VERIFY_CHUNK;\n"
        "    uint32_t max_ms = pages * (chunks + ND_EEPROM_WRITE_ATTEMPTS * (dev->config.page_write_ms + chunks + 2u));\n"
        "    if (now > max_ms) { nd_eeprom_async_abort(op); return -1; }\n"
        "    return 0;\n}\n")
    board = (".device_address = 0xA0,\n .page_size = 0x80,\n"
             " .size = BOARD_EEPROM_SIZE,\n .page_write_ms = 5u,\n")
    config = (
        "#define BOARD_HOLDUP_MS 20u\n"
        "#define BOARD_EEPROM_PAGE_WRITE_MS 5u\n"
        "#define BOARD_EEPROM_PAGE_BYTES 128u\n"
        "_Static_assert(ND_BROWNOUT_MAX_WRITE_MS(BOARD_EEPROM_PAGE_WRITE_MS, "
        "BOARD_EEPROM_PAGE_BYTES) <= BOARD_HOLDUP_MS / 2u, \"delta\");\n")
    stg_config = config + (
        "#define STG_POWEROFF_MAX_PAGES 10u\n"
        "#define STG_POWEROFF_MAX_WRITE_MS (STG_POWEROFF_MAX_PAGES * 5u)\n"
        "#define STG_LEGACY_POWEROFF_HOLDUP_BUDGET_MS 70u\n"
        "_Static_assert(STG_POWEROFF_MAX_WRITE_MS <= "
        "STG_LEGACY_POWEROFF_HOLDUP_BUDGET_MS, \"legacy\");\n")
    base = (
        "int PowerOff_Save_data(void *instance)\n{\n"
        "    mcu_clear_watchdog();\n"
        "    Energy_Meter_PowerOFF(instance, pipeline); mcu_clear_watchdog();\n"
        "    (void)metering_energy_commit(instance); mcu_clear_watchdog();\n"
        "    (void)nd_storage_persist_block(instance); mcu_clear_watchdog();\n"
        "    nd_mbase_frz_replenish_end(m) = 0; mcu_clear_watchdog();\n"
        "    return 1;\n}\n")
    engine = (
        "static void save_updates(void *instance, const nd_energy_update_t *u)\n"
        "{\n"
        "    if (u->energy_save_due) (void)metering_energy_commit(instance);\n"
        "}\n"
        "void Energy_Meter_PowerOFF(void *instance, void *pipeline)\n{\n"
        "    add_pulses(instance, &update);\n"
        "}\n")
    adapter = (
        "nd_energy_update_t metering_energy_add(nd_energy_ledger_t *h, int d, uint32_t p)\n"
        "{\n"
        "    update = metering_add_pulses(state, d, tariff, p);\n"
        "    return update;\n"
        "}\n"
        "int nd_storage_persist_block(stategrid_context_t *instance)\n"
        "{\n"
        "    len = 0x80u - (addr & 0x7Fu);\n"
        "    nd_storage_write(instance, RES_DEV_EEPROM, addr, src, len);\n"
        "    return 1;\n"
        "}\n")
    doc = ("stategrid 5 ms/页；最坏 STG_POWEROFF_MAX_PAGES = 10 次，"
           "50 ms 下界，真实保持电容 HIL pending。\n")
    return {
        "eeprom_h": eeprom_h,
        "eeprom_c": eeprom_c,
        "idis_board": board,
        "stg_board": board,
        "idis_cfg": config,
        "stg_cfg": stg_config,
        "stg_entry": "PowerOff_Save_data(instance);\n",
        "stg_base": base,
        "energy_engine": engine,
        "adapter": adapter,
        "timing_doc": doc,
    }


def self_check() -> list[str]:
    failures: list[str] = []
    clean = fixture()
    if check_fixture(clean):
        failures.append("self-check: valid fixture rejected: "
                        + "; ".join(check_fixture(clean)))
    cases = []
    bad = dict(clean)
    bad["stg_board"] = clean["stg_board"].replace("5u", "3u")
    bad["idis_board"] = clean["idis_board"].replace("5u", "3u")
    cases.append(("page_write_ms regressed to 3", bad, "page_write_ms"))
    bad = dict(clean)
    bad["eeprom_h"] = clean["eeprom_h"].replace("5u", "3u")
    cases.append(("default mismatch", bad, "ND_EEPROM_DEFAULT_PAGE_WRITE_MS"))
    bad = dict(clean)
    bad["eeprom_c"] = clean["eeprom_c"].replace(
        "return 0;\n}", "if (++guard > 2000000u) return -1;\n    return 0;\n}")
    cases.append(("2000000 magic", bad, "2000000"))
    bad = dict(clean)
    bad["stg_cfg"] = re.sub(
        r"_Static_assert\(STG_POWEROFF_MAX_WRITE_MS[^;]*;\n", "", clean["stg_cfg"])
    cases.append(("missing poweroff assert", bad, "STG_POWEROFF_MAX_WRITE_MS"))
    for name, files, expected in cases:
        errors = check_fixture(files)
        if not errors or not any(expected in error for error in errors):
            failures.append(f"self-check: {name} was not rejected")
    return failures


def load_repository(root: Path = ROOT) -> dict[str, str]:
    files = {}
    for key, relative in FILES.items():
        path = root / relative
        files[key] = path.read_text(encoding="utf-8", errors="replace")
    return files


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    failures = self_check()
    for failure in failures:
        print(failure, file=sys.stderr)
    if failures:
        return 1
    print("brownout budget self-check ok (clean, 3 ms, mismatch, 2000000, "
          "missing poweroff assert)")
    try:
        files = load_repository(args.root)
    except OSError as error:
        print(f"error: {error}", file=sys.stderr)
        return 1
    errors = check_fixture(files)
    for error in errors:
        print(f"error: {error}", file=sys.stderr)
    if errors:
        return 1
    print("brownout budget ok (EEPROM 5 ms/page, bounded write, 10-page "
          "power-off path, watchdog boundaries, dirty mirror, doc synced)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
