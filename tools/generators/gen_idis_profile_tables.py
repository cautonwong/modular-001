#!/usr/bin/env python3
"""Generate compact IDIS profile/register metadata tables from schemas.

The canonical object dictionary lives in idis_obis.yaml.  idis_profile.yaml
only references object keys; this generator resolves every key to its one
canonical six-byte LN and emits the Phase 0 compact const tables as `.inc`
files.  It also enforces the frozen v4 flash layout and validates the
hand-curated nd_idis_ids.h/.c tuples against the canonical dictionary.

Usage:
    tools/generators/gen_idis_profile_tables.py                  # write .inc
    tools/generators/gen_idis_profile_tables.py --check          # byte check
    tools/generators/gen_idis_profile_tables.py --self-check     # fixtures
    tools/generators/gen_idis_profile_tables.py --overlay YAML --out-dir DIR
"""
from __future__ import annotations

import argparse
import copy
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

import yaml

ROOT = Path(__file__).resolve().parents[2]
OBIS_SCHEMA = ROOT / "modules/nd-profiles-idis/schemas/idis_obis.yaml"
PROFILE_SCHEMA = ROOT / "modules/nd-profiles-idis/schemas/idis_profile.yaml"
IDS_HEADER = ROOT / "components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h"
IDS_SOURCE = ROOT / "components/profiles/idis_pack3/mapper_idis/nd_idis_ids.c"
IDS_DEF_HEADER = (ROOT / "components/profiles/idis_pack3/mapper_idis/"
                  "nd_idis_obis_def.h")
CLASSES_HEADER = ROOT / "components/profiles/idis_pack3/cosem/nd_cosem_classes.h"
PROFILE_HEADER = ROOT / "components/profiles/idis_pack3/cosem/nd_idis_profile.h"
SCRIPT_HEADER = (ROOT / "components/profiles/idis_pack3/cosem/classes/"
                 "nd_ic_script_table.h")
REGISTRY_HEADER = (ROOT / "components/profiles/idis_pack3/cosem/"
                   "nd_idis_registry.h")
OUT_DIR = ROOT / "components/profiles/idis_pack3/cosem/generated"
PROFILE_INC = OUT_DIR / "nd_idis_profile_table.inc"
REGISTER_INC = OUT_DIR / "nd_ic_register_params.inc"
REGISTER_OBJECTS_INC = OUT_DIR / "nd_ic_register_objects.inc"
DATA_INC = OUT_DIR / "nd_ic_data_table.inc"
SCRIPT_INC = OUT_DIR / "nd_ic_script_table.inc"
PORT_RULES_INC = OUT_DIR / "nd_cosem_port_rules.inc"
ASSOCIATION_SEEDS_INC = OUT_DIR / "nd_ic_association_seeds.inc"
OVERLAY_DEFAULT = ROOT / "build/idis-profile-overlay"
SERVICE_IDS = {
    "SET": 1,
    "ACTION": 2,
}

REG_FAMILIES = {
    "PQ_STAT": 1,
    "AVERAGE": 2,
    "MEASUREMENT": 3,
}
REG_FAMILY_MACROS = {
    "PQ_STAT": "ND_REG_FAMILY_PQ_STAT",
    "AVERAGE": "ND_REG_FAMILY_AVERAGE",
    "MEASUREMENT": "ND_REG_FAMILY_MEASUREMENT",
}
PQ_STAT_KINDS = {
    "ND_PQ_STAT_SAG_COUNT": 0,
    "ND_PQ_STAT_SAG_DURATION": 1,
    "ND_PQ_STAT_SAG_MAGNITUDE": 2,
    "ND_PQ_STAT_SWELL_COUNT": 3,
    "ND_PQ_STAT_SWELL_DURATION": 4,
    "ND_PQ_STAT_SWELL_MAGNITUDE": 5,
}
MEASURE_QUANTITIES = {
    "ND_MEASURE_VOLTAGE": 0,
    "ND_MEASURE_CURRENT": 1,
    "ND_MEASURE_ACTIVE_POWER": 2,
    "ND_MEASURE_REACTIVE_POWER": 3,
    "ND_MEASURE_APPARENT_POWER": 4,
    "ND_MEASURE_POWER_FACTOR": 5,
    "ND_MEASURE_FREQUENCY": 6,
    "ND_MEASURE_TOTAL_ACTIVE_POWER": 7,
    "ND_MEASURE_ACTIVE_POWER_EXPORT": 8,
    "ND_MEASURE_REACTIVE_POWER_IMPORT": 9,
    "ND_MEASURE_REACTIVE_POWER_EXPORT": 10,
    "ND_MEASURE_APPARENT_POWER_IMPORT": 11,
    "ND_MEASURE_APPARENT_POWER_EXPORT": 12,
    "ND_MEASURE_ACTIVE_POWER_NET": 13,
    "ND_MEASURE_CURRENT_SUM": 14,
    "ND_MEASURE_POWER_FACTOR_MIN": 15,
    "ND_MEASURE_POWER_FACTOR_AVG": 16,
}
REG_OBJ_FLAGS = {
    "HAS_UNIT": 0x01,
}
REG_OBJ_FLAG_MACROS = {
    "HAS_UNIT": "ND_REG_OBJ_FLAG_HAS_UNIT",
}
DATA_KINDS = {
    "SECURITY_FC": 1,
    "FIRMWARE_ID": 2,
    "FIRMWARE_SIG": 3,
    "PROFILE_STATUS": 4,
    "EVENT_OBJECT": 5,
    "ALARM_REG_1": 6,
    "EVENT_COUNTER": 7,
    "U32_SLOT": 8,
    "POWER_FAIL_COUNT": 9,
    "LOCAL_CLOCK": 10,
    "CONSUMER": 11,
    "LDN": 12,
    "DEVICE_ID": 13,
    "MBUS_DEVICE_ID": 14,
    "ACTIVE_TARIFF": 15,
}
DATA_FLAGS = {
    "WRITABLE": 0x01,
    "CAPTURE_U32": 0x02,
}
DATA_FLAG_MACROS = {
    "WRITABLE": "ND_DATA_FLAG_WRITABLE",
    "CAPTURE_U32": "ND_DATA_FLAG_CAPTURE_U32",
}
DATA_INDEX_RANGES = {
    "SECURITY_FC": (0, 1),
    "FIRMWARE_ID": (0, 2),
    "FIRMWARE_SIG": (0, 2),
    "EVENT_OBJECT": (0, 6),
    "ALARM_REG_1": (0, 0),
    "EVENT_COUNTER": (0, 11),
    "U32_SLOT": (0, 5),
    "POWER_FAIL_COUNT": (0, 1),
    "LOCAL_CLOCK": (0, 1),
    "CONSUMER": (0, 1),
    "LDN": (0, 0),
    "DEVICE_ID": (0, 5),
    "MBUS_DEVICE_ID": (0, 3),
    "ACTIVE_TARIFF": (0, 0),
}
DATA_KIND_FLAGS = {
    "SECURITY_FC": [],
    "FIRMWARE_ID": [],
    "FIRMWARE_SIG": [],
    "PROFILE_STATUS": [],
    "EVENT_OBJECT": [],
    "ALARM_REG_1": ["CAPTURE_U32"],
    "EVENT_COUNTER": ["CAPTURE_U32"],
    "U32_SLOT": ["WRITABLE"],
    "POWER_FAIL_COUNT": [],
    "LOCAL_CLOCK": [],
    "CONSUMER": ["WRITABLE"],
    "LDN": [],
    "DEVICE_ID": [],
    "MBUS_DEVICE_ID": ["WRITABLE"],
    "ACTIVE_TARIFF": [],
}

PARAM_KINDS = {
    "PARAM_CLOCK_SHIFT": 1,
    "PARAM_PQ_SAG": 2,
    "PARAM_PQ_SWELL": 3,
    "PARAM_PQ_CUT": 4,
    "PARAM_PQ_SAG_TIME": 5,
    "PARAM_PQ_SWELL_TIME": 6,
    "PARAM_PQ_CUT_TIME": 7,
    "PARAM_POWER_DURATION": 8,
    "PARAM_POWER_THRESHOLD": 9,
    "PARAM_MEASUREMENT_PERIOD": 10,
}
PARAM_FLAGS = {
    "WRITABLE": 0x01,
    "RESETTABLE": 0x02,
    "NEEDS_CLOCK": 0x04,
    "NEEDS_PQ": 0x08,
    "NEEDS_POWER": 0x10,
    "MAX_3600": 0x20,
    "MAX_65535": 0x40,
}
FLAG_MACROS = {
    "WRITABLE": "ND_REG_PARAM_FLAG_WRITABLE",
    "RESETTABLE": "ND_REG_PARAM_FLAG_RESETTABLE",
    "NEEDS_CLOCK": "ND_REG_PARAM_FLAG_NEEDS_CLOCK",
    "NEEDS_PQ": "ND_REG_PARAM_FLAG_NEEDS_PQ",
    "NEEDS_POWER": "ND_REG_PARAM_FLAG_NEEDS_POWER",
    "MAX_3600": "ND_REG_PARAM_FLAG_MAX_3600",
    "MAX_65535": "ND_REG_PARAM_FLAG_MAX_65535",
}
# Frozen v4 contract: every existing profile keeps its exact flash and pre-v4
# legacy offsets while layout_version stays 4.  Only capacity/captures inside
# the reserved region envelope may change.
V4_ANCHORS = {
    "ND_OBIS_BILLING_PROFILE": (0x00000, 0x00000),
    "ND_OBIS_LOAD_PROFILE_1": (0x02000, 0x01000),
    "ND_OBIS_LOAD_PROFILE_2": (0x21000, 0x21000),
    "ND_OBIS_PQ_PROFILE": (0x2A000, 0x29000),
    "ND_OBIS_STANDARD_EVENT_LOG": (0x4F000, 0x51000),
    "ND_OBIS_FRAUD_LOG": (0x54000, 0x55000),
    "ND_OBIS_DISCONNECTOR_LOG": (0x56000, 0x59000),
    "ND_OBIS_MBUS_EVENT_LOG": (0x58000, 0x5D000),
    "ND_OBIS_PQ_LOG": (0x5A000, 0x61000),
    "ND_OBIS_COMM_LOG": (0x5F000, 0x65000),
    "ND_OBIS_COMM_DETAILS_LOG": (0x64000, 0x69000),
    "ND_OBIS_POWER_FAILURE_LOG": (0x69000, 0x6D000),
    "ND_OBIS_MBUS_LOAD_PROFILE_1": (0x6B000, 0x6E000),
    "ND_OBIS_MBUS_LOAD_PROFILE_2": (0x74000, 0x76000),
    "ND_OBIS_MBUS_LOAD_PROFILE_3": (0x7D000, 0x7E000),
    "ND_OBIS_MBUS_LOAD_PROFILE_4": (0x86000, 0x86000),
    "ND_OBIS_MBUS_CONTROL_LOG_1": (0x8F000, 0x8E000),
    "ND_OBIS_MBUS_CONTROL_LOG_2": (0x91000, 0x8F000),
    "ND_OBIS_MBUS_CONTROL_LOG_3": (0x93000, 0x90000),
    "ND_OBIS_MBUS_CONTROL_LOG_4": (0x95000, 0x91000),
    "ND_OBIS_DISPLAY_GENERAL": (0x97000, 0x92000),
    "ND_OBIS_DISPLAY_ALTERNATE": (0x99000, 0x93000),
}


def _int(value, where: str) -> int:
    if isinstance(value, bool) or not isinstance(value, int):
        raise ValueError(f"{where}: expected an integer, got {value!r}")
    return value


def load_yaml(path: Path):
    try:
        return yaml.safe_load(path.read_text(encoding="utf-8"))
    except (OSError, yaml.YAMLError) as exc:
        raise ValueError(f"cannot read {path}: {exc}") from exc


def validate_objects_dict(objects: dict[str, tuple[int, ...]],
                          where: str = "idis_obis.yaml") -> None:
    seen: dict[tuple[int, ...], str] = {}
    for name, values in objects.items():
        if not isinstance(name, str) or not name:
            raise ValueError(f"{where}: invalid object name {name!r}")
        if len(values) != 6 or any(
                not isinstance(v, int) or isinstance(v, bool) or not 0 <= v <= 255
                for v in values):
            raise ValueError(f"{where}: {name}: obis must be six bytes in 0..255")
        if values in seen:
            raise ValueError(f"{where}: duplicate obis for {name} and {seen[values]}")
        seen[values] = name


def load_objects(path: Path = OBIS_SCHEMA) -> dict[str, tuple[int, ...]]:
    data = load_yaml(path)
    if not isinstance(data, dict) or not isinstance(data.get("objects"), list):
        raise ValueError(f"{path}: objects list missing")
    objects: dict[str, tuple[int, ...]] = {}
    for index, entry in enumerate(data["objects"]):
        where = f"{path}: objects[{index}]"
        if not isinstance(entry, dict):
            raise ValueError(f"{where}: expected mapping")
        name = entry.get("name")
        obis = entry.get("obis")
        if not isinstance(name, str) or not name:
            raise ValueError(f"{where}: missing name")
        if not isinstance(obis, list) or len(obis) != 6:
            raise ValueError(f"{name}: obis must be six bytes")
        values = tuple(_int(v, f"{name}.obis") for v in obis)
        if any(not 0 <= v <= 255 for v in values):
            raise ValueError(f"{name}: obis byte out of range")
        if name in objects:
            raise ValueError(f"duplicate object name: {name}")
        objects[name] = values
    validate_objects_dict(objects, str(path))
    return objects


def parse_class_id_map(path: Path = CLASSES_HEADER) -> dict[str, int]:
    text = path.read_text(encoding="utf-8")
    mapping = {m.group(1): int(m.group(2)) for m in re.finditer(
        r"#define\s+(ND_IC_[A-Z0-9_]+)\s+(\d+)", text)}
    if not mapping:
        raise ValueError(f"no ND_IC class ids in {path}")
    return mapping


def parse_class_ids(path: Path = CLASSES_HEADER) -> set[int]:
    return set(parse_class_id_map(path).values())


def parse_script_limits(path: Path = SCRIPT_HEADER) -> tuple[int, int, int]:
    text = path.read_text(encoding="utf-8")
    values = {}
    for name in ("ND_SCRIPT_TABLE_MAX", "ND_SCRIPT_PARAM_MAX",
                 "ND_SCRIPT_RAM_ACTIONS"):
        match = re.search(rf"#define\s+{name}\s+(\d+)", text)
        if not match:
            raise ValueError(f"{name} missing from {path}")
        values[name] = int(match.group(1))
    return (values["ND_SCRIPT_TABLE_MAX"], values["ND_SCRIPT_PARAM_MAX"],
            values["ND_SCRIPT_RAM_ACTIONS"])


def parse_max_captures(path: Path = PROFILE_HEADER) -> int:
    match = re.search(r"#define\s+ND_IDIS_PROFILE_MAX_CAPTURES\s+(\d+)",
                      path.read_text(encoding="utf-8"))
    if not match:
        raise ValueError(f"ND_IDIS_PROFILE_MAX_CAPTURES missing from {path}")
    return int(match.group(1))


def parse_registry_max(path: Path = REGISTRY_HEADER) -> int:
    match = re.search(r"#define\s+ND_IDIS_REGISTRY_MAX\s+(\d+)",
                      path.read_text(encoding="utf-8"))
    if not match:
        raise ValueError(f"ND_IDIS_REGISTRY_MAX missing from {path}")
    return int(match.group(1))


def load_profile(path: Path = PROFILE_SCHEMA) -> dict:
    data = load_yaml(path)
    if not isinstance(data, dict):
        raise ValueError(f"{path}: expected mapping")
    return data


def check_no_raw_obis(value, where: str = "schema") -> None:
    if isinstance(value, dict):
        for key, item in value.items():
            if key == "param":
                continue
            check_no_raw_obis(item, f"{where}.{key}")
    elif isinstance(value, list):
        if (len(value) == 6 and all(
                isinstance(item, int) and not isinstance(item, bool)
                for item in value)):
            raise ValueError(f"{where}: raw six-byte OBIS literal is not allowed; reference a key")
        for index, item in enumerate(value):
            check_no_raw_obis(item, f"{where}[{index}]")


def resolve_class_id(value, class_map: dict[str, int], where: str) -> int:
    if isinstance(value, str):
        if value not in class_map:
            raise ValueError(f"{where}: unknown class_id {value!r}")
        return class_map[value]
    if isinstance(value, bool) or not isinstance(value, int) \
            or value not in set(class_map.values()):
        raise ValueError(f"{where}: unknown class_id {value!r}")
    return value


def parse_ids_tuples(header: Path = IDS_HEADER,
                     source: Path = IDS_SOURCE) -> tuple[set[tuple[int, ...]],
                                                         dict[str, tuple[int, ...]]]:
    header_text = header.read_text(encoding="utf-8")
    source_text = source.read_text(encoding="utf-8")
    def_text = IDS_DEF_HEADER.read_text(encoding="utf-8")
    text = header_text + "\n" + source_text
    tuples = {
        tuple(int(x) for x in match.groups())
        for match in re.finditer(
            r"\{\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,"
            r"\s*(\d+)\s*,\s*(\d+)\s*\}", text)
    }
    named: dict[str, tuple[int, ...]] = {}
    for match in re.finditer(
            r"X\(\s*(\w+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,"
            r"\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*\)", def_text):
        values = tuple(int(match.group(i)) for i in range(2, 8))
        named[match.group(1)] = values
        tuples.add(values)
    for match in re.finditer(
            r"ND_OBIS_CONST\(\s*(\w+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,"
            r"\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*\)", header_text):
        values = tuple(int(match.group(i)) for i in range(2, 8))
        named[match.group(1)] = values
        tuples.add(values)
    for match in re.finditer(
            r"static\s+const\s+nd_obis_t\s+(\w+)\s*=\s*\{\s*(\d+)\s*,\s*(\d+)\s*,"
            r"\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*\}\s*;",
            header_text):
        values = tuple(int(match.group(i)) for i in range(2, 8))
        named[match.group(1)] = values
        tuples.add(values)
    return tuples, named


def check_dual_source_sets(header_tuples: set[tuple[int, ...]],
                           named: dict[str, tuple[int, ...]],
                           objects: dict[str, tuple[int, ...]],
                           where: str = "nd_idis_ids") -> None:
    schema_tuples = set(objects.values())
    missing = sorted(schema_tuples - header_tuples)
    extra = sorted(header_tuples - schema_tuples)
    if missing or extra:
        raise ValueError(
            f"{where}: tuple drift against idis_obis.yaml: "
            f"missing={len(missing)} extra={len(extra)}")
    for name, values in sorted(named.items()):
        if name in objects and objects[name] != values:
            raise ValueError(
                f"{where}: {name} differs from idis_obis.yaml: "
                f"{values} != {objects[name]}")


def merge_overlay(base_model: dict, base_objects: dict[str, tuple[int, ...]],
                  overlay_path: Path) -> tuple[dict, dict[str, tuple[int, ...]]]:
    overlay = load_yaml(overlay_path)
    if not isinstance(overlay, dict):
        raise ValueError(f"{overlay_path}: expected mapping")
    model = copy.deepcopy(base_model)
    objects = dict(base_objects)
    for name in overlay.get("objects_delete", []) or []:
        if not isinstance(name, str) or name not in objects:
            raise ValueError(f"{overlay_path}: cannot delete unknown object {name!r}")
        del objects[name]
    for name, obis in (overlay.get("object_overrides") or {}).items():
        if name not in objects:
            raise ValueError(f"{overlay_path}: unknown object override {name!r}")
        if not isinstance(obis, list) or len(obis) != 6:
            raise ValueError(f"{overlay_path}: {name}: obis must be six bytes")
        objects[name] = tuple(_int(v, f"{overlay_path}:{name}.obis") for v in obis)
    for entry in overlay.get("objects_add", []) or []:
        if not isinstance(entry, dict) or not isinstance(entry.get("name"), str):
            raise ValueError(f"{overlay_path}: invalid objects_add entry")
        name = entry["name"]
        if name in objects:
            raise ValueError(f"{overlay_path}: duplicate object add {name}")
        obis = entry.get("obis")
        if not isinstance(obis, list) or len(obis) != 6:
            raise ValueError(f"{overlay_path}: {name}: obis must be six bytes")
        objects[name] = tuple(_int(v, f"{overlay_path}:{name}.obis") for v in obis)
    if "profiles" in overlay:
        by_key = {p["key"]: p for p in model.get("profiles", [])
                  if isinstance(p, dict) and "key" in p}
        for override in overlay["profiles"] or []:
            if not isinstance(override, dict) or override.get("key") not in by_key:
                raise ValueError(f"{overlay_path}: unknown profile override {override!r}")
            by_key[override["key"]].update(copy.deepcopy(override))
    if "register_params" in overlay or "register_params_delete" in overlay:
        rows = model.get("register_params", [])
        if not isinstance(rows, list):
            raise ValueError(f"{overlay_path}: register_params list missing")
        for key in overlay.get("register_params_delete", []) or []:
            before = len(rows)
            rows[:] = [row for row in rows if row.get("key") != key]
            if len(rows) == before:
                raise ValueError(f"{overlay_path}: cannot delete unknown register param {key}")
        by_key = {row["key"]: row for row in rows
                  if isinstance(row, dict) and "key" in row}
        for override in overlay.get("register_params", []) or []:
            if not isinstance(override, dict) or not isinstance(override.get("key"), str):
                raise ValueError(f"{overlay_path}: invalid register_params override")
            key = override["key"]
            if key in by_key:
                by_key[key].update(copy.deepcopy(override))
            else:
                rows.append(copy.deepcopy(override))
    for field, delete_field, label in (
            ("register_objects", "register_objects_delete", "register object"),
            ("data_objects", "data_objects_delete", "data object"),
            ("script_tables", "script_tables_delete", "script table")):
        if field not in overlay and delete_field not in overlay:
            continue
        rows = model.get(field, [])
        if not isinstance(rows, list):
            raise ValueError(f"{overlay_path}: {field} list missing")
        for key in overlay.get(delete_field, []) or []:
            before = len(rows)
            rows[:] = [row for row in rows if row.get("key") != key]
            if len(rows) == before:
                raise ValueError(
                    f"{overlay_path}: cannot delete unknown {label} {key}")
        by_key = {row["key"]: row for row in rows
                  if isinstance(row, dict) and "key" in row}
        for override in overlay.get(field, []) or []:
            if not isinstance(override, dict) or not isinstance(override.get("key"), str):
                raise ValueError(f"{overlay_path}: invalid {field} override")
            key = override["key"]
            if key in by_key:
                by_key[key].update(copy.deepcopy(override))
            else:
                rows.append(copy.deepcopy(override))
    for field in ("port_rules", "association_fallback"):
        if field not in overlay:
            continue
        override = overlay[field]
        if not isinstance(override, dict):
            raise ValueError(f"{overlay_path}: {field} must be a mapping")
        target = model.get(field)
        if not isinstance(target, dict):
            raise ValueError(f"{overlay_path}: {field} missing in base model")
        target.update(copy.deepcopy(override))
    validate_objects_dict(objects, f"{overlay_path}: merged objects")
    return model, objects


def validate_model(model: dict, objects: dict[str, tuple[int, ...]],
                   class_ids: set[int], max_captures_header: int,
                   overlay: bool = False) -> dict:
    if not overlay:
        check_no_raw_obis(model, "idis_profile.yaml")
    if model.get("version") != 1 or model.get("profile") != "idis_pack3":
        raise ValueError("idis_profile.yaml: expected version 1 / profile idis_pack3")
    layout = model.get("flash_layout")
    if not isinstance(layout, dict):
        raise ValueError("flash_layout missing")
    version = _int(layout.get("layout_version"), "layout_version")
    sector = _int(layout.get("sector_bytes"), "sector_bytes")
    slot = _int(layout.get("slot_bytes"), "slot_bytes")
    budget = _int(layout.get("flash_budget_bytes"), "flash_budget_bytes")
    marker = _int(layout.get("release_marker_offset"), "release_marker_offset")
    marker_bytes = _int(layout.get("release_marker_bytes"), "release_marker_bytes")
    max_captures = _int(layout.get("max_captures_per_profile"),
                        "max_captures_per_profile")
    if sector <= 0 or slot <= 0 or sector % slot != 0:
        raise ValueError("flash layout sector/slot invalid")
    if max_captures < 1 or max_captures > max_captures_header:
        raise ValueError(
            f"max_captures_per_profile {max_captures} exceeds header "
            f"ND_IDIS_PROFILE_MAX_CAPTURES {max_captures_header}")
    if marker % marker_bytes != 0 or marker + marker_bytes > budget:
        raise ValueError("release marker outside flash budget or unaligned")
    if version == 4:
        if layout.get("migration"):
            raise ValueError("layout_version 4 must not carry a migration statement")
    else:
        migration = layout.get("migration")
        if not isinstance(migration, str) or not migration.strip():
            raise ValueError(
                f"layout_version {version} requires a non-empty migration strategy")
    slot_per_sector = sector // slot
    profiles = model.get("profiles")
    if not isinstance(profiles, list) or not profiles:
        raise ValueError("profiles list missing")
    seen_profiles: set[str] = set()
    intervals: list[tuple[int, int, str]] = []
    captures_total = 0
    end_offset = 0
    for index, profile in enumerate(profiles):
        where = f"profiles[{index}]"
        if not isinstance(profile, dict):
            raise ValueError(f"{where}: expected mapping")
        key = profile.get("key")
        if not isinstance(key, str) or key not in objects:
            raise ValueError(f"{where}: unknown profile key {key!r}")
        if key in seen_profiles:
            raise ValueError(f"duplicate profile key {key}")
        seen_profiles.add(key)
        flash_offset = _int(profile.get("flash_offset"), f"{key}.flash_offset")
        region = _int(profile.get("region_bytes"), f"{key}.region_bytes")
        capacity = _int(profile.get("capacity"), f"{key}.capacity")
        envelope = _int(profile.get("capacity_envelope"), f"{key}.capacity_envelope")
        legacy = _int(profile.get("legacy_base_offset"), f"{key}.legacy_base_offset")
        if flash_offset % sector != 0:
            raise ValueError(f"{key}: flash_offset not sector aligned")
        if region % sector != 0 or region < 2 * sector:
            raise ValueError(f"{key}: region_bytes invalid")
        expected_envelope = ((region // sector) - 1) * slot_per_sector
        if envelope != expected_envelope:
            raise ValueError(f"{key}: capacity_envelope does not match region")
        if capacity < 1 or capacity > envelope:
            raise ValueError(f"{key}: capacity exceeds envelope")
        needed = ((capacity + slot_per_sector - 1) // slot_per_sector + 1) * sector
        if needed > region:
            raise ValueError(f"{key}: capacity does not fit region")
        if legacy % sector != 0 or legacy + needed > budget:
            raise ValueError(f"{key}: legacy_base_offset invalid")
        profile_end = flash_offset + region
        if profile_end > marker:
            raise ValueError(f"{key}: region overlaps release marker")
        intervals.append((flash_offset, profile_end, key))
        end_offset = max(end_offset, profile_end)
        captures = profile.get("captures")
        if not isinstance(captures, list) or not 1 <= len(captures) <= max_captures:
            raise ValueError(f"{key}: capture count out of range")
        for capture in captures:
            if not isinstance(capture, dict):
                raise ValueError(f"{key}: invalid capture row")
            cid = _int(capture.get("class_id"), f"{key}.capture.class_id")
            ckey = capture.get("key")
            attr = _int(capture.get("attr_id"), f"{key}.capture.attr_id")
            if cid not in class_ids:
                raise ValueError(f"{key}: unknown capture class_id {cid}")
            if ckey not in objects:
                raise ValueError(f"{key}: unknown capture key {ckey!r}")
            if not 0 < attr <= 255:
                raise ValueError(f"{key}: attr_id out of range")
        captures_total += len(captures)
        period = _int(profile.get("capture_period", 0), f"{key}.capture_period")
        if period < 0 or period > 0xFFFFFFFF:
            raise ValueError(f"{key}: capture_period out of range")
        for field in ("compressed", "delta"):
            value = profile.get(field, False)
            if not isinstance(value, bool):
                raise ValueError(f"{key}.{field}: expected boolean")
    if captures_total > 255:
        raise ValueError(
            f"total capture count {captures_total} exceeds uint8_t index 255")
    if version == 4:
        if seen_profiles != set(V4_ANCHORS):
            raise ValueError("layout_version 4 requires exactly the frozen v4 profiles")
        for profile in profiles:
            key = profile["key"]
            expected = V4_ANCHORS[key]
            actual_flash = profile["flash_offset"]
            actual_legacy = profile["legacy_base_offset"]
            if actual_flash != expected[0]:
                raise ValueError(f"{key}: layout_version 4 flash_offset drift")
            if actual_legacy != expected[1]:
                raise ValueError(f"{key}: layout_version 4 legacy_base_offset drift")
    intervals.sort()
    for (_, left_end, left_key), (right_start, _, right_key) in zip(
            intervals, intervals[1:]):
        if right_start < left_end:
            raise ValueError(
                f"flash regions overlap: {left_key} and {right_key}")
    if end_offset > marker:
        raise ValueError("profile regions run past the release marker")
    rows = model.get("register_params")
    if not isinstance(rows, list) or not rows:
        raise ValueError("register_params list missing")
    if len(rows) > 255:
        raise ValueError(
            f"register param count {len(rows)} exceeds uint8_t index 255")
    seen_keys: set[str] = set()
    seen_kinds: set[int] = set()
    for index, row in enumerate(rows):
        where = f"register_params[{index}]"
        if not isinstance(row, dict):
            raise ValueError(f"{where}: expected mapping")
        key = row.get("key")
        if not isinstance(key, str) or key not in objects:
            raise ValueError(f"{where}: unknown key {key!r}")
        if key in seen_keys:
            raise ValueError(f"duplicate register param key {key}")
        seen_keys.add(key)
        kind = row.get("kind")
        if kind not in PARAM_KINDS:
            raise ValueError(f"{key}: unknown kind {kind!r}")
        if PARAM_KINDS[kind] in seen_kinds:
            raise ValueError(f"{key}: duplicate kind {kind}")
        seen_kinds.add(PARAM_KINDS[kind])
        scaler = _int(row.get("scaler"), f"{key}.scaler")
        unit = _int(row.get("unit"), f"{key}.unit")
        reset = _int(row.get("reset_default"), f"{key}.reset_default")
        if not -128 <= scaler <= 127:
            raise ValueError(f"{key}: scaler out of range")
        if not 0 <= unit <= 255:
            raise ValueError(f"{key}: unit out of range")
        if not 0 <= reset <= 65535:
            raise ValueError(f"{key}: reset_default out of range")
        flags = row.get("flags")
        if not isinstance(flags, list) or not flags:
            raise ValueError(f"{key}: flags missing")
        if len(flags) != len(set(flags)):
            raise ValueError(f"{key}: duplicate flag")
        for flag in flags:
            if flag not in PARAM_FLAGS:
                raise ValueError(f"{key}: unknown flag {flag!r}")
        if "MAX_3600" in flags and "MAX_65535" in flags:
            raise ValueError(f"{key}: conflicting max flags")
        max_value = row.get("max_value")
        if "MAX_3600" in flags:
            if max_value != 3600:
                raise ValueError(f"{key}: max_value must be 3600 for MAX_3600")
        elif "MAX_65535" in flags:
            if max_value != 65535:
                raise ValueError(f"{key}: max_value must be 65535 for MAX_65535")
        elif max_value is not None:
            raise ValueError(f"{key}: max_value needs a MAX_* flag")

    reg_objects = model.get("register_objects")
    if not isinstance(reg_objects, list) or not reg_objects:
        raise ValueError("register_objects list missing")
    if len(reg_objects) > 255:
        raise ValueError(
            f"register object count {len(reg_objects)} exceeds uint8_t index 255")
    seen_obj_keys: set[str] = set()
    for index, row in enumerate(reg_objects):
        where = f"register_objects[{index}]"
        if not isinstance(row, dict):
            raise ValueError(f"{where}: expected mapping")
        key = row.get("key")
        if not isinstance(key, str) or key not in objects:
            raise ValueError(f"{where}: unknown register object key {key!r}")
        if key in seen_obj_keys:
            raise ValueError(f"duplicate register object key {key}")
        if key in seen_keys:
            raise ValueError(
                f"{key}: register object key overlaps register_params")
        seen_obj_keys.add(key)
        family = row.get("family")
        if family not in REG_FAMILIES:
            raise ValueError(f"{key}: unknown register family {family!r}")
        phase = _int(row.get("phase"), f"{key}.phase")
        scaler = _int(row.get("scaler"), f"{key}.scaler")
        unit = _int(row.get("unit"), f"{key}.unit")
        if not -128 <= scaler <= 127:
            raise ValueError(f"{key}: scaler out of range")
        if not 0 <= unit <= 255:
            raise ValueError(f"{key}: unit out of range")
        flags = row.get("flags", [])
        if not isinstance(flags, list):
            raise ValueError(f"{key}: flags must be a list")
        if len(flags) != len(set(flags)):
            raise ValueError(f"{key}: duplicate flag")
        for flag in flags:
            if flag not in REG_OBJ_FLAGS:
                raise ValueError(f"{key}: unknown register object flag {flag!r}")
        sub_id = row.get("sub_id")
        if family == "PQ_STAT":
            if not isinstance(sub_id, str) or sub_id not in PQ_STAT_KINDS:
                raise ValueError(f"{key}: invalid PQ_STAT sub_id {sub_id!r}")
            if not 1 <= phase <= 3:
                raise ValueError(f"{key}: phase out of range")
            has_unit = "HAS_UNIT" in flags
            if has_unit != (unit != 0xFF):
                raise ValueError(
                    f"{key}: HAS_UNIT flag inconsistent with unit")
        elif family == "AVERAGE":
            if isinstance(sub_id, bool) or not isinstance(sub_id, int) \
                    or not 0 <= sub_id <= 5:
                raise ValueError(f"{key}: AVERAGE sub_id out of range")
            if not 1 <= phase <= 3:
                raise ValueError(f"{key}: phase out of range")
            if flags:
                raise ValueError(f"{key}: AVERAGE object cannot carry flags")
            if scaler != 0 or unit != 0:
                raise ValueError(f"{key}: AVERAGE scaler/unit must be zero")
        else:
            if not isinstance(sub_id, str) or sub_id not in MEASURE_QUANTITIES:
                raise ValueError(
                    f"{key}: invalid MEASUREMENT sub_id {sub_id!r}")
            if not 0 <= phase <= 3:
                raise ValueError(f"{key}: phase out of range")
            if flags:
                raise ValueError(f"{key}: MEASUREMENT object cannot carry flags")
            if scaler != 0 or unit != 0:
                raise ValueError(f"{key}: MEASUREMENT scaler/unit must be zero")

    data_rows = model.get("data_objects")
    if not isinstance(data_rows, list) or not data_rows:
        raise ValueError("data_objects list missing")
    if len(data_rows) > 255:
        raise ValueError(
            f"data object count {len(data_rows)} exceeds uint8_t index 255")
    seen_data_keys: set[str] = set()
    seen_target_keys: list[str] = []
    for index, row in enumerate(data_rows):
        where = f"data_objects[{index}]"
        if not isinstance(row, dict):
            raise ValueError(f"{where}: expected mapping")
        key = row.get("key")
        if not isinstance(key, str) or key not in objects:
            raise ValueError(f"{where}: unknown data object key {key!r}")
        if key in seen_data_keys:
            raise ValueError(f"duplicate data object key {key}")
        seen_data_keys.add(key)
        kind = row.get("kind")
        if kind not in DATA_KINDS:
            raise ValueError(f"{key}: unknown data kind {kind!r}")
        flags = row.get("flags", [])
        if not isinstance(flags, list):
            raise ValueError(f"{key}: flags must be a list")
        if len(flags) != len(set(flags)):
            raise ValueError(f"{key}: duplicate flag")
        for flag in flags:
            if flag not in DATA_FLAGS:
                raise ValueError(f"{key}: unknown data flag {flag!r}")
        aux = _int(row.get("aux", 0), f"{key}.aux")
        if not 0 <= aux <= 255:
            raise ValueError(f"{key}: aux out of range")
        if kind == "PROFILE_STATUS":
            target = row.get("target_profile_key")
            if not isinstance(target, str) or target not in seen_profiles:
                raise ValueError(
                    f"{key}: target_profile_key {target!r} is not a profile")
            if target not in seen_target_keys:
                seen_target_keys.append(target)
            if "index" in row:
                raise ValueError(f"{key}: PROFILE_STATUS uses target_profile_key")
            if aux != 0:
                raise ValueError(f"{key}: aux out of range")
            row_index = seen_target_keys.index(target)
        else:
            low, high = DATA_INDEX_RANGES[kind]
            row_index = _int(row.get("index"), f"{key}.index")
            if not low <= row_index <= high:
                raise ValueError(f"{key}: index out of range")
            if kind != "MBUS_DEVICE_ID" and aux != 0:
                raise ValueError(f"{key}: aux out of range")
            if kind == "MBUS_DEVICE_ID" and not 0 <= aux <= 1:
                raise ValueError(f"{key}: aux out of range")
        allowed = DATA_KIND_FLAGS[kind]
        if kind == "EVENT_COUNTER" and row_index != 0:
            allowed = []
        for flag in flags:
            if flag not in allowed:
                raise ValueError(f"{key}: flag {flag} not allowed for {kind}")
    if len(seen_target_keys) > 255:
        raise ValueError(
            f"data profile target count {len(seen_target_keys)} exceeds uint8_t index 255")

    class_map = parse_class_id_map()
    table_max, param_max, ram_actions = parse_script_limits()
    script_tables = model.get("script_tables")
    if not isinstance(script_tables, list) or not script_tables:
        raise ValueError("script_tables list missing")
    local_only_count = sum(
        1 for table in script_tables
        if isinstance(table, dict) and table.get("local_only") is True)
    if local_only_count > 255:
        raise ValueError(
            f"local_only script count {local_only_count} exceeds "
            "uint8_t index 255")
    if len(script_tables) > table_max:
        raise ValueError(
            f"script table count {len(script_tables)} exceeds "
            f"ND_SCRIPT_TABLE_MAX {table_max}")
    seen_script_tables: set[str] = set()
    script_total = 0
    action_total = 0
    for index, table in enumerate(script_tables):
        where = f"script_tables[{index}]"
        if not isinstance(table, dict):
            raise ValueError(f"{where}: expected mapping")
        key = table.get("key")
        if not isinstance(key, str) or key not in objects:
            raise ValueError(f"{where}: unknown script table key {key!r}")
        if key in seen_script_tables:
            raise ValueError(f"duplicate script table key {key}")
        seen_script_tables.add(key)
        local_only = table.get("local_only")
        if not isinstance(local_only, bool):
            raise ValueError(f"{key}: local_only must be boolean")
        scripts = table.get("scripts")
        if not isinstance(scripts, list):
            raise ValueError(f"{key}: scripts must be a list")
        seen_script_ids: set[int] = set()
        for s_index, script in enumerate(scripts):
            s_where = f"{key}.scripts[{s_index}]"
            if not isinstance(script, dict):
                raise ValueError(f"{s_where}: expected mapping")
            script_id = _int(script.get("id"), f"{s_where}.id")
            if not 1 <= script_id <= 65535:
                raise ValueError(f"{key}: script id out of range")
            if script_id in seen_script_ids:
                raise ValueError(f"{key}: duplicate script id {script_id}")
            seen_script_ids.add(script_id)
            actions = script.get("actions")
            if not isinstance(actions, list) \
                    or not 1 <= len(actions) <= ram_actions:
                raise ValueError(f"{key}: script {script_id} action count out of range")
            for a_index, action in enumerate(actions):
                a_where = f"{key}.script[{script_id}].actions[{a_index}]"
                if not isinstance(action, dict):
                    raise ValueError(f"{a_where}: expected mapping")
                service = action.get("service_id")
                if isinstance(service, str):
                    if service not in SERVICE_IDS:
                        raise ValueError(f"{key}: invalid service_id {service!r}")
                    service_value = SERVICE_IDS[service]
                else:
                    service_value = _int(service, f"{a_where}.service_id")
                    if service_value not in (1, 2):
                        raise ValueError(
                            f"{key}: invalid service_id {service_value}")
                resolve_class_id(action.get("class_id"), class_map,
                                 f"{key}.class_id")
                target = action.get("target_key")
                if not isinstance(target, str) or target not in objects:
                    raise ValueError(
                        f"{key}: unknown script target_key {target!r}")
                member = _int(action.get("member"), f"{a_where}.member")
                if not 1 <= member <= 255:
                    raise ValueError(f"{key}: member out of range")
                param = action.get("param", [])
                if not isinstance(param, list):
                    raise ValueError(f"{key}: action param must be a list")
                if len(param) > param_max:
                    raise ValueError(
                        f"{key}: action param length {len(param)} exceeds "
                        f"ND_SCRIPT_PARAM_MAX {param_max}")
                for byte in param:
                    value = _int(byte, f"{a_where}.param")
                    if not 0 <= value <= 255:
                        raise ValueError(f"{key}: action param byte out of range")
                action_total += 1
            script_total += 1

    port_rules = model.get("port_rules")
    if not isinstance(port_rules, dict):
        raise ValueError("port_rules missing")
    calendar_slots = port_rules.get("calendar_slots")
    if not isinstance(calendar_slots, list) or not calendar_slots:
        raise ValueError("port_rules calendar_slots missing")
    if len(calendar_slots) > 255:
        raise ValueError(
            f"calendar_slots count {len(calendar_slots)} exceeds "
            "uint8_t index 255")
    seen_calendar_keys: set[str] = set()
    for index, row in enumerate(calendar_slots):
        where = f"calendar_slots[{index}]"
        if not isinstance(row, dict):
            raise ValueError(f"{where}: expected mapping")
        key = row.get("key")
        if not isinstance(key, str) or key not in objects:
            raise ValueError(f"{where}: unknown calendar key {key!r}")
        if key in seen_calendar_keys:
            raise ValueError(f"duplicate calendar slot key {key}")
        seen_calendar_keys.add(key)
        slot = _int(row.get("slot"), f"{key}.slot")
        if not 0 <= slot <= 3:
            raise ValueError(f"{key}: calendar slot out of range")
    extended = port_rules.get("extended_to_register_keys")
    if not isinstance(extended, list) or not extended:
        raise ValueError("port_rules extended_to_register_keys missing")
    if len(extended) > 255:
        raise ValueError(
            f"extended_to_register_keys count {len(extended)} exceeds "
            "uint8_t index 255")
    seen_extended: set[str] = set()
    for key in extended:
        if not isinstance(key, str) or key not in objects:
            raise ValueError(f"unknown extended key {key!r}")
        if key in seen_extended:
            raise ValueError(f"duplicate extended key {key}")
        seen_extended.add(key)
    billing = port_rules.get("billing_profile_key")
    if not isinstance(billing, str) or billing not in objects \
            or billing not in seen_profiles:
        raise ValueError(
            f"billing_profile_key {billing!r} is not a profile")

    association = model.get("association_fallback")
    if not isinstance(association, dict):
        raise ValueError("association_fallback missing")
    client_sap = _int(association.get("client_sap"),
                      "association_fallback.client_sap")
    if not 0 <= client_sap <= 255:
        raise ValueError("association_fallback client_sap out of range")
    sap_ln_key = association.get("sap_ln_key")
    if not isinstance(sap_ln_key, str) or sap_ln_key not in objects:
        raise ValueError(
            f"unknown association_fallback sap_ln_key {sap_ln_key!r}")
    seeds = association.get("seeds")
    if not isinstance(seeds, list) or not seeds:
        raise ValueError("association_fallback seeds empty")
    registry_max = parse_registry_max()
    if len(seeds) > registry_max:
        raise ValueError(
            f"association seed count {len(seeds)} exceeds "
            f"ND_IDIS_REGISTRY_MAX {registry_max}")
    if len(seeds) > 255:
        raise ValueError(
            f"association seed count {len(seeds)} exceeds "
            "uint8_t index 255")
    for index, seed in enumerate(seeds):
        where = f"association_fallback.seeds[{index}]"
        if not isinstance(seed, dict):
            raise ValueError(f"{where}: expected mapping")
        cls = _int(seed.get("class_id"), f"{where}.class_id")
        ver = _int(seed.get("version"), f"{where}.version")
        if not 0 <= cls <= 255:
            raise ValueError("association_fallback class_id out of range")
        if not 0 <= ver <= 255:
            raise ValueError("association_fallback version out of range")
        key = seed.get("key")
        if not isinstance(key, str) or key not in objects:
            raise ValueError(
                f"unknown association_fallback seed key {key!r}")

    return {
        "layout_version": version,
        "sector_bytes": sector,
        "slot_bytes": slot,
        "end_offset": end_offset,
        "captures_total": captures_total,
        "profile_count": len(profiles),
        "register_count": len(rows),
        "register_object_count": len(reg_objects),
        "data_count": len(data_rows),
        "data_target_count": len(seen_target_keys),
        "script_table_count": len(script_tables),
        "script_count": script_total,
        "action_count": action_total,
        "local_only_count": local_only_count,
    }


def _obis_literal(obis: tuple[int, ...]) -> str:
    return "{ " + ", ".join(str(v) for v in obis) + " }"


def _hex32(value: int) -> str:
    return f"0x{value:08X}u"


def render_profile_inc(model: dict, objects: dict[str, tuple[int, ...]]) -> str:
    layout = model["flash_layout"]
    profiles = model["profiles"]
    profiles = sorted(profiles, key=lambda item: int(item["flash_offset"], 0)
                      if isinstance(item["flash_offset"], str)
                      else item["flash_offset"])
    capture_rows: list[tuple[int, tuple[int, ...], int]] = []
    desc_rows: list[tuple[tuple[int, ...], int, int, int, int, int, int]] = []
    legacy_rows: list[int] = []
    slot_bytes = layout["slot_bytes"]
    for profile in profiles:
        key = profile["key"]
        ln = objects[key]
        flat_offset = profile["flash_offset"]
        if isinstance(flat_offset, str):
            flat_offset = int(flat_offset, 0)
        legacy = profile["legacy_base_offset"]
        if isinstance(legacy, str):
            legacy = int(legacy, 0)
        first = len(capture_rows)
        for capture in profile["captures"]:
            capture_rows.append((capture["class_id"], objects[capture["key"]],
                                 capture["attr_id"]))
        desc_rows.append((
            ln,
            flat_offset,
            profile["capacity"],
            slot_bytes,
            profile.get("capture_period", 0),
            1 if profile.get("compressed", False) else 0,
            1 if profile.get("delta", False) else 0,
            len(profile["captures"]),
            first,
        ))
        legacy_rows.append(legacy)
    lines = [
        "/* Generated by tools/generators/gen_idis_profile_tables.py from",
        " * modules/nd-profiles-idis/schemas/idis_profile.yaml; do not edit. */",
        f"#define ND_IDIS_PROFILE_GEN_LAYOUT_VERSION {layout['layout_version']}u",
        f"#define ND_IDIS_PROFILE_GEN_COUNT {len(desc_rows)}u",
        f"#define ND_IDIS_PROFILE_GEN_CAPTURE_COUNT {len(capture_rows)}u",
        f"#define ND_IDIS_PROFILE_GEN_END_OFFSET 0x{max(end for _, _, end in _intervals(model)):X}u",
        "",
        "static const nd_capture_object_t capture_pool[ND_IDIS_PROFILE_GEN_CAPTURE_COUNT] = {",
    ]
    for class_id, ln, attr in capture_rows:
        lines.append(
            f"    {{ .class_id = {class_id}u, .ln = {_obis_literal(ln)}, "
            f".attribute_id = {attr}u, .data_index = 0u }},")
    lines += ["};", "",
              "static const nd_idis_profile_desc_t table[ND_IDIS_PROFILE_GEN_COUNT] = {"]
    for (ln, base, cap, slot, period, compressed, delta, count, first) in desc_rows:
        lines += [
            "    {",
            f"        .ln = {_obis_literal(ln)},",
            f"        .base_offset = 0x{base:05X}u,",
            f"        .capacity = {cap}u,",
            f"        .slot_size = {slot}u,",
            f"        .capture_period = {period}u,",
            f"        .compressed = {compressed}u,",
            f"        .delta = {delta}u,",
            f"        .capture_count = {count}u,",
            f"        .capture_first = {first}u,",
            "    },",
        ]
    lines += ["};", "",
              "static const uint32_t legacy_base_offsets[ND_IDIS_PROFILE_GEN_COUNT] = {"]
    for offset in legacy_rows:
        lines.append(f"    {_hex32(offset)},")
    lines += ["};", ""]
    return "\n".join(lines)


def _intervals(model: dict):
    intervals = []
    for profile in model["profiles"]:
        off = profile["flash_offset"]
        if isinstance(off, str):
            off = int(off, 0)
        intervals.append((profile["key"], off, off + profile["region_bytes"]))
    return sorted(intervals, key=lambda item: item[1])


def render_register_inc(model: dict, objects: dict[str, tuple[int, ...]]) -> str:
    rows = model["register_params"]
    ordered = sorted(rows, key=lambda row: objects[row["key"]])
    lines = [
        "/* Generated by tools/generators/gen_idis_profile_tables.py from",
        " * modules/nd-profiles-idis/schemas/idis_profile.yaml; do not edit. */",
        f"#define ND_IDIS_REG_PARAM_COUNT {len(ordered)}u",
        "",
        "static const nd_reg_param_row_t nd_reg_param_rows[ND_IDIS_REG_PARAM_COUNT] = {",
    ]
    for row in ordered:
        flags = " | ".join(FLAG_MACROS[flag] for flag in row["flags"])
        lines += [
            "    {",
            f"        .ln = {_obis_literal(objects[row['key']])},",
            f"        .kind = {row['kind']},",
            f"        .scaler = {row['scaler']},",
            f"        .unit = {row['unit']}u,",
            f"        .flags = ({flags}),",
            f"        .reset_val = {row['reset_default']}u,",
            "    },",
        ]
    lines += ["};", ""]
    return "\n".join(lines)


def render_register_objects_inc(model: dict,
                                objects: dict[str, tuple[int, ...]]) -> str:
    rows = model["register_objects"]
    ordered = sorted(rows, key=lambda row: objects[row["key"]])
    lines = [
        "/* Generated by tools/generators/gen_idis_profile_tables.py from",
        " * modules/nd-profiles-idis/schemas/idis_profile.yaml; do not edit. */",
        f"#define ND_IDIS_REG_OBJ_COUNT {len(ordered)}u",
        "",
        "static const nd_reg_obj_row_t nd_reg_obj_rows[ND_IDIS_REG_OBJ_COUNT] = {",
    ]
    for row in ordered:
        flags = row.get("flags", [])
        flag_expr = ("(" + " | ".join(REG_OBJ_FLAG_MACROS[f] for f in flags)
                     + ")") if flags else "0u"
        sub_id = row["sub_id"]
        sub_id_text = sub_id if isinstance(sub_id, str) else f"{sub_id}u"
        lines += [
            "    {",
            f"        .ln = {_obis_literal(objects[row['key']])},",
            f"        .family = {REG_FAMILY_MACROS[row['family']]},",
            f"        .sub_id = {sub_id_text},",
            f"        .phase = {row['phase']}u,",
            f"        .scaler = {row['scaler']},",
            f"        .unit = {row['unit']}u,",
            f"        .flags = {flag_expr},",
            "    },",
        ]
    lines += ["};", ""]
    return "\n".join(lines)


def _data_target_keys(model: dict) -> list[str]:
    targets: list[str] = []
    for row in model["data_objects"]:
        if row["kind"] != "PROFILE_STATUS":
            continue
        target = row["target_profile_key"]
        if target not in targets:
            targets.append(target)
    return targets


def render_data_inc(model: dict,
                    objects: dict[str, tuple[int, ...]]) -> str:
    targets = _data_target_keys(model)
    rows = sorted(model["data_objects"],
                  key=lambda row: objects[row["key"]])
    lines = [
        "/* Generated by tools/generators/gen_idis_profile_tables.py from",
        " * modules/nd-profiles-idis/schemas/idis_profile.yaml; do not edit. */",
        f"#define ND_IDIS_DATA_PROFILE_TARGET_COUNT {len(targets)}u",
        f"#define ND_IDIS_DATA_COUNT {len(rows)}u",
        "",
        "static const nd_obis_t nd_data_profile_targets"
        "[ND_IDIS_DATA_PROFILE_TARGET_COUNT] = {",
    ]
    for target in targets:
        lines.append(f"    {_obis_literal(objects[target])},")
    lines += [
        "};",
        "",
        "static const nd_data_row_t nd_data_rows[ND_IDIS_DATA_COUNT] = {",
    ]
    for row in rows:
        if row["kind"] == "PROFILE_STATUS":
            target_index = targets.index(row["target_profile_key"])
        else:
            target_index = row["index"]
        flags = row.get("flags", [])
        flag_expr = ("(" + " | ".join(DATA_FLAG_MACROS[f] for f in flags)
                     + ")") if flags else "0u"
        lines.append(
            f"    {{ .ln = {_obis_literal(objects[row['key']])}, "
            f".kind = ND_DATA_KIND_{row['kind']}, "
            f".index = {target_index}u, .flags = {flag_expr}, "
            f".aux = {row.get('aux', 0)}u }},")
    lines += ["};", ""]
    return "\n".join(lines)


def render_script_table_inc(model: dict,
                            objects: dict[str, tuple[int, ...]]) -> str:
    class_map = parse_class_id_map()
    class_names = {value: name for name, value in class_map.items()}
    tables = model["script_tables"]
    script_total = sum(len(table["scripts"]) for table in tables)
    action_total = sum(len(script["actions"]) for table in tables
                       for script in table["scripts"])
    lines = [
        "/* Generated by tools/generators/gen_idis_profile_tables.py from",
        " * modules/nd-profiles-idis/schemas/idis_profile.yaml; do not edit. */",
        f"#define ND_IDIS_SCRIPT_GEN_TABLE_COUNT {len(tables)}u",
        f"#define ND_IDIS_SCRIPT_GEN_SCRIPT_COUNT {script_total}u",
        f"#define ND_IDIS_SCRIPT_GEN_ACTION_COUNT {action_total}u",
        "",
    ]
    for t_index, table in enumerate(tables):
        for s_index, script in enumerate(table["scripts"]):
            actions = script["actions"]
            action_name = f"nd_script_actions_{t_index}_{s_index}"
            lines.append(
                f"static const nd_script_action_t {action_name}"
                f"[{len(actions)}] = {{")
            for action in actions:
                service = action["service_id"]
                if isinstance(service, str):
                    service_value = SERVICE_IDS[service]
                else:
                    service_value = service
                class_value = resolve_class_id(
                    action["class_id"], class_map, table["key"])
                param = action.get("param", [])
                param_text = ("{ " + ", ".join(f"0x{b:02X}" for b in param)
                              + " }") if param else "{ 0x00 }"
                lines.append(
                    f"    {{ {service_value}u, {class_names[class_value]}, "
                    f"{_obis_literal(objects[action['target_key']])}, "
                    f"{action['member']}u, {len(param)}u, {param_text} }},")
            lines += ["};", ""]
        if table["scripts"]:
            script_name = f"nd_script_scripts_{t_index}"
            lines.append(
                f"static const nd_script_t {script_name}"
                f"[{len(table['scripts'])}] = {{")
            for s_index, script in enumerate(table["scripts"]):
                lines.append(
                    f"    {{ {script['id']}u, {len(script['actions'])}u, "
                    f"nd_script_actions_{t_index}_{s_index} }},")
            lines += ["};", ""]
    lines.append(
        "static const nd_script_table_t predefined_tables"
        "[ND_IDIS_SCRIPT_GEN_TABLE_COUNT] = {")
    for t_index, table in enumerate(tables):
        count = len(table["scripts"])
        pointer = f"nd_script_scripts_{t_index}" if count else "NULL"
        lines.append(
            f"    {{ {_obis_literal(objects[table['key']])}, {count}u, "
            f"{pointer} }},")
    lines += ["};", ""]
    return "\n".join(lines)


def render_port_rules_inc(model: dict,
                          objects: dict[str, tuple[int, ...]]) -> str:
    local_keys = sorted(
        (table["key"] for table in model["script_tables"]
         if table["local_only"]),
        key=lambda key: objects[key])
    calendar_rows = sorted(
        model["port_rules"]["calendar_slots"],
        key=lambda row: objects[row["key"]])
    extended_keys = sorted(
        model["port_rules"]["extended_to_register_keys"],
        key=lambda key: objects[key])
    billing_key = model["port_rules"]["billing_profile_key"]
    lines = [
        "/* Generated by tools/generators/gen_idis_profile_tables.py from",
        " * modules/nd-profiles-idis/schemas/idis_profile.yaml; do not edit. */",
        f"#define ND_PORT_LOCAL_ONLY_SCRIPT_COUNT {len(local_keys)}u",
        f"#define ND_PORT_CALENDAR_SLOT_COUNT {len(calendar_rows)}u",
        f"#define ND_PORT_EXTENDED_TO_REGISTER_COUNT {len(extended_keys)}u",
        "",
    ]
    if local_keys:
        lines.append(
            "static const nd_obis_t nd_port_local_only_script_lns"
            "[ND_PORT_LOCAL_ONLY_SCRIPT_COUNT] = {")
        for key in local_keys:
            lines.append(f"    {_obis_literal(objects[key])},")
        lines += ["};", ""]
    lines += [
        "static const nd_port_calendar_row_t nd_port_calendar_slots"
        "[ND_PORT_CALENDAR_SLOT_COUNT] = {",
    ]
    for row in calendar_rows:
        lines.append(
            f"    {{ .ln = {_obis_literal(objects[row['key']])}, "
            f".slot = {row['slot']}u, .pad = 0u }},")
    lines += ["};", "",
              "static const nd_obis_t nd_port_extended_to_register_lns"
              "[ND_PORT_EXTENDED_TO_REGISTER_COUNT] = {"]
    for key in extended_keys:
        lines.append(f"    {_obis_literal(objects[key])},")
    lines += ["};", "",
              f"static const nd_obis_t nd_port_billing_profile_ln = "
              f"{_obis_literal(objects[billing_key])};", ""]
    return "\n".join(lines)


def render_association_seeds_inc(model: dict,
                                 objects: dict[str, tuple[int, ...]]) -> str:
    association = model["association_fallback"]
    seeds = association["seeds"]
    lines = [
        "/* Generated by tools/generators/gen_idis_profile_tables.py from",
        " * modules/nd-profiles-idis/schemas/idis_profile.yaml; do not edit. */",
        f"#define ND_ASSOC_DEFAULT_CLIENT_SAP {association['client_sap']}u",
        f"#define ND_ASSOC_SEED_COUNT {len(seeds)}u",
        "",
        "static const nd_assoc_seed_row_t nd_assoc_seed_rows"
        "[ND_ASSOC_SEED_COUNT] = {",
    ]
    for seed in seeds:
        lines.append(
            f"    {{ .ln = {_obis_literal(objects[seed['key']])}, "
            f".class_id = {seed['class_id']}u, "
            f".version = {seed['version']}u }},")
    lines += [
        "};",
        "",
        f"static const nd_obis_t nd_assoc_default_sap_ln = "
        f"{_obis_literal(objects[association['sap_ln_key']])};",
        "",
    ]
    return "\n".join(lines)


def generate(model: dict, objects: dict[str, tuple[int, ...]],
             overlay: bool = False) -> tuple[str, str, str, str, str, str, str]:
    check_no_raw_obis({k: v for k, v in model.items()
                       if k not in ("objects", "object_overrides")},
                      "idis_profile.yaml")
    validate_model(model, objects, parse_class_ids(),
                   parse_max_captures(), overlay=overlay)
    profile_text = render_profile_inc(model, objects)
    register_text = render_register_inc(model, objects)
    register_objects_text = render_register_objects_inc(model, objects)
    data_text = render_data_inc(model, objects)
    script_text = render_script_table_inc(model, objects)
    port_rules_text = render_port_rules_inc(model, objects)
    association_text = render_association_seeds_inc(model, objects)
    return (profile_text, register_text, register_objects_text, data_text,
            script_text, port_rules_text, association_text)


def _expect_error(label: str, substring: str, action) -> None:
    try:
        action()
    except ValueError as exc:
        if substring not in str(exc):
            raise AssertionError(f"self-check {label}: wrong error: {exc}")
        return
    raise AssertionError(f"self-check {label}: expected failure")


def self_check() -> int:
    objects = load_objects()
    if len(objects) != 245:
        raise ValueError(f"self-check: expected 245 objects, got {len(objects)}")
    model = load_profile()
    class_ids = parse_class_ids()
    max_captures = parse_max_captures()
    base = copy.deepcopy(model)
    validate_model(base, objects, class_ids, max_captures)
    (profile_text, register_text, register_objects_text, data_text,
     script_text, port_rules_text, association_text) = generate(base, objects)
    if "ND_IDIS_PROFILE_GEN_COUNT 22u" not in profile_text:
        raise AssertionError("self-check: profile count missing")
    if "ND_IDIS_REG_PARAM_COUNT 10u" not in register_text:
        raise AssertionError("self-check: register count missing")
    if "ND_IDIS_REG_OBJ_COUNT 43u" not in register_objects_text:
        raise AssertionError("self-check: register object count missing")
    if "ND_IDIS_DATA_COUNT 68u" not in data_text:
        raise AssertionError("self-check: data count missing")
    if "ND_IDIS_DATA_PROFILE_TARGET_COUNT 7u" not in data_text:
        raise AssertionError("self-check: data target count missing")
    if "ND_IDIS_SCRIPT_GEN_TABLE_COUNT 10u" not in script_text \
            or "ND_IDIS_SCRIPT_GEN_SCRIPT_COUNT 50u" not in script_text \
            or "ND_IDIS_SCRIPT_GEN_ACTION_COUNT 54u" not in script_text:
        raise AssertionError("self-check: script table counts missing")
    if "ND_PORT_LOCAL_ONLY_SCRIPT_COUNT 5u" not in port_rules_text \
            or "ND_PORT_CALENDAR_SLOT_COUNT 8u" not in port_rules_text \
            or "ND_PORT_EXTENDED_TO_REGISTER_COUNT 2u" not in port_rules_text:
        raise AssertionError("self-check: port rule counts missing")
    if "ND_ASSOC_SEED_COUNT 5u" not in association_text \
            or "ND_ASSOC_DEFAULT_CLIENT_SAP 16u" not in association_text:
        raise AssertionError("self-check: association seed counts missing")
    # Zero local-only scripts must stay legal C11 (no zero-length array).
    zero_local = copy.deepcopy(base)
    for table in zero_local["script_tables"]:
        table["local_only"] = False
    zero_stats = validate_model(zero_local, objects, class_ids, max_captures)
    if zero_stats["local_only_count"] != 0:
        raise AssertionError("self-check: zero local_only count mismatch")
    zero_texts = generate(zero_local, objects)
    if "ND_PORT_LOCAL_ONLY_SCRIPT_COUNT 0u" not in zero_texts[5] \
            or "nd_port_local_only_script_lns" in zero_texts[5]:
        raise AssertionError(
            "self-check: zero local_only rule list must be omitted")
    with tempfile.TemporaryDirectory() as temp:
        probe = Path(temp) / "zero_local_only.c"
        probe.write_text(
            "typedef struct { unsigned char a, b, c, d, e, f; } nd_obis_t;\n"
            "typedef struct { nd_obis_t ln; unsigned char slot; "
            "unsigned char pad; } nd_port_calendar_row_t;\n"
            + zero_texts[5], encoding="utf-8")
        compile_result = subprocess.run(
            [os.environ.get("CC", "cc"), "-std=c11", "-pedantic-errors",
             "-fsyntax-only", str(probe)],
            capture_output=True, text=True)
        if compile_result.returncode != 0:
            raise AssertionError(
                "self-check: zero local_only table is not C11: "
                + compile_result.stderr.strip())
    # Dual-source set mismatch ("0 silent loss").
    header_tuples, named = parse_ids_tuples()
    check_dual_source_sets(header_tuples, named, objects)
    _expect_error("dual-source", "tuple drift", lambda: check_dual_source_sets(
        header_tuples | {(9, 9, 9, 9, 9, 9)}, named, objects))
    # Object dictionary negatives.
    extra_objs = dict(objects)
    extra_objs["ND_OBIS_BAD_DUP"] = extra_objs["ND_OBIS_CLOCK"]
    _expect_error("dup-obis", "duplicate obis",
                  lambda: validate_objects_dict(extra_objs))
    # Profile/reference negatives.
    bad = copy.deepcopy(base)
    bad["profiles"][0]["captures"][0]["key"] = "ND_OBIS_MISSING"
    _expect_error("unknown-key", "unknown capture key",
                  lambda: validate_model(bad, objects, class_ids, max_captures))
    bad = copy.deepcopy(base)
    bad["profiles"][1]["capacity"] = bad["profiles"][1]["capacity_envelope"] + 1
    _expect_error("envelope", "capacity exceeds envelope",
                  lambda: validate_model(bad, objects, class_ids, max_captures))
    bad = copy.deepcopy(base)
    bad["profiles"][1]["flash_offset"] = 0x03000
    _expect_error("offset-drift", "flash_offset drift",
                  lambda: validate_model(bad, objects, class_ids, max_captures))
    bad = copy.deepcopy(base)
    bad["profiles"][1]["legacy_base_offset"] = 0x02000
    _expect_error("legacy-drift", "legacy_base_offset drift",
                  lambda: validate_model(bad, objects, class_ids, max_captures))
    bad = copy.deepcopy(base)
    bad["flash_layout"]["layout_version"] = 5
    _expect_error("migration-missing", "requires a non-empty migration",
                  lambda: validate_model(bad, objects, class_ids, max_captures))
    good = copy.deepcopy(base)
    good["flash_layout"]["layout_version"] = 5
    good["flash_layout"]["migration"] = "test migration plan"
    validate_model(good, objects, class_ids, max_captures)
    bad = copy.deepcopy(base)
    bad["profiles"][1]["flash_offset"] = 0x03000
    bad["flash_layout"]["layout_version"] = 5
    bad["flash_layout"]["migration"] = "test migration plan"
    _expect_error("overlap-or-shift", "overlap",
                  lambda: validate_model(bad, objects, class_ids, max_captures))
    bad = copy.deepcopy(base)
    bad["profiles"][0]["captures"] = []
    _expect_error("capture-empty", "capture count out of range",
                  lambda: validate_model(bad, objects, class_ids, max_captures))
    bad = copy.deepcopy(base)
    bad["profiles"][0]["captures"] = [
        copy.deepcopy(bad["profiles"][0]["captures"][0]) for _ in range(13)]
    _expect_error("capture-over-max", "capture count out of range",
                  lambda: validate_model(bad, objects, class_ids, max_captures))
    bad = copy.deepcopy(base)
    for profile in bad["profiles"]:
        profile["captures"] = [
            copy.deepcopy(profile["captures"][0]) for _ in range(12)]
    _expect_error("capture-total", "exceeds uint8_t index 255",
                  lambda: validate_model(bad, objects, class_ids, max_captures))
    bad = copy.deepcopy(base)
    bad["flash_layout"]["release_marker_offset"] = 0x90000
    _expect_error("region-end", "overlaps release marker",
                  lambda: validate_model(bad, objects, class_ids, max_captures))
    bad = copy.deepcopy(base)
    bad["profiles"][0]["captures"][0]["class_id"] = 255
    _expect_error("capture-class", "unknown capture class_id",
                  lambda: validate_model(bad, objects, class_ids, max_captures))
    bad = copy.deepcopy(base)
    bad["register_params"][0]["scaler"] = 128
    _expect_error("scaler", "scaler out of range",
                  lambda: validate_model(bad, objects, class_ids, max_captures))
    bad = copy.deepcopy(base)
    bad["register_params"][0]["unit"] = 256
    _expect_error("unit", "unit out of range",
                  lambda: validate_model(bad, objects, class_ids, max_captures))
    bad = copy.deepcopy(base)
    bad["register_params"][0]["kind"] = "PARAM_NOPE"
    _expect_error("kind", "unknown kind",
                  lambda: validate_model(bad, objects, class_ids, max_captures))
    bad = copy.deepcopy(base)
    bad["register_params"][1]["kind"] = bad["register_params"][0]["kind"]
    _expect_error("dup-kind", "duplicate kind",
                  lambda: validate_model(bad, objects, class_ids, max_captures))
    bad = copy.deepcopy(base)
    bad["register_params"] = [
        copy.deepcopy(bad["register_params"][0]) for _ in range(256)]
    _expect_error("register-param-count", "register param count 256",
                  lambda: validate_model(bad, objects, class_ids, max_captures))
    def expect_bad(label: str, substring: str, mutate) -> None:
        bad = copy.deepcopy(base)
        mutate(bad)
        _expect_error(label, substring,
                      lambda: validate_model(bad, objects, class_ids,
                                             max_captures))

    def reg_obj(model: dict, key: str) -> dict:
        return next(row for row in model["register_objects"]
                    if row["key"] == key)

    def data_obj(model: dict, key: str) -> dict:
        return next(row for row in model["data_objects"]
                    if row["key"] == key)

    expect_bad("reg-obj-count", "register object count 256",
               lambda m: m.__setitem__(
                   "register_objects",
                   [copy.deepcopy(m["register_objects"][0])
                    for _ in range(256)]))
    expect_bad("reg-obj-key", "unknown register object key",
               lambda m: reg_obj(m, "ND_OBIS_VOLTAGE_L1")
               .__setitem__("key", "ND_OBIS_MISSING"))
    expect_bad("reg-obj-dup", "duplicate register object key",
               lambda m: m["register_objects"][1]
               .__setitem__("key", m["register_objects"][0]["key"]))
    expect_bad("reg-obj-overlap", "overlaps register_params",
               lambda m: reg_obj(m, "ND_OBIS_VOLTAGE_L1")
               .__setitem__("key", "ND_OBIS_CLOCK_SHIFT_LIMIT"))
    expect_bad("reg-obj-family", "unknown register family",
               lambda m: reg_obj(m, "ND_OBIS_VOLTAGE_L1")
               .__setitem__("family", "NOPE"))
    expect_bad("reg-obj-subid", "invalid PQ_STAT sub_id",
               lambda m: reg_obj(m, "ND_OBIS_PQ_SAG_COUNT_L1")
               .__setitem__("sub_id", "ND_PQ_STAT_NOPE"))
    expect_bad("reg-obj-phase", "phase out of range",
               lambda m: reg_obj(m, "ND_OBIS_PQ_SAG_COUNT_L1")
               .__setitem__("phase", 0))
    expect_bad("reg-obj-has-unit", "HAS_UNIT flag inconsistent",
               lambda m: reg_obj(m, "ND_OBIS_PQ_SAG_DURATION_L1")
               .__setitem__("flags", []))
    expect_bad("reg-obj-has-unit-rev", "HAS_UNIT flag inconsistent",
               lambda m: reg_obj(m, "ND_OBIS_PQ_SAG_COUNT_L1")
               .__setitem__("flags", ["HAS_UNIT"]))
    expect_bad("reg-obj-scaler", "scaler out of range",
               lambda m: reg_obj(m, "ND_OBIS_PQ_SAG_COUNT_L1")
               .__setitem__("scaler", 128))
    expect_bad("reg-obj-unit", "unit out of range",
               lambda m: reg_obj(m, "ND_OBIS_PQ_SAG_COUNT_L1")
               .__setitem__("unit", 256))
    expect_bad("reg-obj-flag", "unknown register object flag",
               lambda m: reg_obj(m, "ND_OBIS_PQ_SAG_COUNT_L1")
               .__setitem__("flags", ["BOGUS"]))
    expect_bad("reg-obj-dup-flag", "duplicate flag",
               lambda m: reg_obj(m, "ND_OBIS_PQ_SAG_DURATION_L1")
               .__setitem__("flags", ["HAS_UNIT", "HAS_UNIT"]))
    expect_bad("reg-avg-subid", "AVERAGE sub_id out of range",
               lambda m: reg_obj(m, "ND_OBIS_AVERAGE_VOLTAGE_L1")
               .__setitem__("sub_id", 6))
    expect_bad("reg-avg-phase", "phase out of range",
               lambda m: reg_obj(m, "ND_OBIS_AVERAGE_VOLTAGE_L1")
               .__setitem__("phase", 4))
    expect_bad("reg-avg-flags", "AVERAGE object cannot carry flags",
               lambda m: reg_obj(m, "ND_OBIS_AVERAGE_VOLTAGE_L1")
               .__setitem__("flags", ["HAS_UNIT"]))
    expect_bad("reg-avg-scaler", "AVERAGE scaler/unit must be zero",
               lambda m: reg_obj(m, "ND_OBIS_AVERAGE_VOLTAGE_L1")
               .__setitem__("scaler", 1))
    expect_bad("reg-meas-subid", "invalid MEASUREMENT sub_id",
               lambda m: reg_obj(m, "ND_OBIS_VOLTAGE_L1")
               .__setitem__("sub_id", "ND_MEASURE_NOPE"))
    expect_bad("reg-meas-phase", "phase out of range",
               lambda m: reg_obj(m, "ND_OBIS_VOLTAGE_L1")
               .__setitem__("phase", 4))
    expect_bad("reg-meas-flags", "MEASUREMENT object cannot carry flags",
               lambda m: reg_obj(m, "ND_OBIS_VOLTAGE_L1")
               .__setitem__("flags", ["HAS_UNIT"]))
    expect_bad("reg-meas-unit", "MEASUREMENT scaler/unit must be zero",
               lambda m: reg_obj(m, "ND_OBIS_VOLTAGE_L1")
               .__setitem__("unit", 1))
    expect_bad("data-count", "data object count 256",
               lambda m: m.__setitem__(
                   "data_objects",
                   [copy.deepcopy(m["data_objects"][0])
                    for _ in range(256)]))
    expect_bad("data-key", "unknown data object key",
               lambda m: data_obj(m, "ND_OBIS_LDN")
               .__setitem__("key", "ND_OBIS_MISSING"))
    expect_bad("data-dup", "duplicate data object key",
               lambda m: m["data_objects"][1]
               .__setitem__("key", m["data_objects"][0]["key"]))
    expect_bad("data-kind", "unknown data kind",
               lambda m: data_obj(m, "ND_OBIS_LDN")
               .__setitem__("kind", "NOPE"))
    expect_bad("data-flag", "unknown data flag",
               lambda m: data_obj(m, "ND_OBIS_LDN")
               .__setitem__("flags", ["BOGUS"]))
    expect_bad("data-dup-flag", "duplicate flag",
               lambda m: data_obj(m, "ND_OBIS_ERROR_REGISTER")
               .__setitem__("flags", ["WRITABLE", "WRITABLE"]))
    expect_bad("data-fc-index", "index out of range",
               lambda m: data_obj(m, "ND_OBIS_SECURITY_FC_UNICAST")
               .__setitem__("index", 2))
    expect_bad("data-counter-index", "index out of range",
               lambda m: data_obj(m, "ND_OBIS_EVENT_COUNTER_12")
               .__setitem__("index", 12))
    expect_bad("data-slot-index", "index out of range",
               lambda m: data_obj(m, "ND_OBIS_ERROR_REGISTER")
               .__setitem__("index", 6))
    expect_bad("data-device-index", "index out of range",
               lambda m: data_obj(m, "ND_OBIS_DEVICE_ID_5")
               .__setitem__("index", 6))
    expect_bad("data-mbus-index", "index out of range",
               lambda m: data_obj(m, "ND_OBIS_MBUS_DEVICE_ID_4_1")
               .__setitem__("index", 4))
    expect_bad("data-mbus-aux", "aux out of range",
               lambda m: data_obj(m, "ND_OBIS_MBUS_DEVICE_ID_4_1")
               .__setitem__("aux", 2))
    expect_bad("data-ldn-aux", "aux out of range",
               lambda m: data_obj(m, "ND_OBIS_LDN")
               .__setitem__("aux", 1))
    expect_bad("data-event-index", "index out of range",
               lambda m: data_obj(m, "ND_OBIS_EVENT_OBJECT_STANDARD")
               .__setitem__("index", 7))
    expect_bad("data-status-target", "not a profile",
               lambda m: data_obj(m, "ND_OBIS_PROFILE_STATUS_1")
               .__setitem__("target_profile_key", "ND_OBIS_NOPE"))
    expect_bad("data-status-object", "not a profile",
               lambda m: data_obj(m, "ND_OBIS_PROFILE_STATUS_1")
               .__setitem__("target_profile_key", "ND_OBIS_CLOCK"))
    expect_bad("data-status-index", "PROFILE_STATUS uses target_profile_key",
               lambda m: data_obj(m, "ND_OBIS_PROFILE_STATUS_1")
               .__setitem__("index", 0))
    expect_bad("data-slot-flag", "flag CAPTURE_U32 not allowed",
               lambda m: data_obj(m, "ND_OBIS_ERROR_REGISTER")
               .__setitem__("flags", ["CAPTURE_U32"]))
    expect_bad("data-counter-flag", "flag CAPTURE_U32 not allowed",
               lambda m: data_obj(m, "ND_OBIS_EVENT_COUNTER_2")
               .__setitem__("flags", ["CAPTURE_U32"]))
    expect_bad("data-ldn-flag", "flag WRITABLE not allowed",
               lambda m: data_obj(m, "ND_OBIS_LDN")
               .__setitem__("flags", ["WRITABLE"]))

    def script_table(model: dict, key: str) -> dict:
        return next(row for row in model["script_tables"]
                    if row["key"] == key)

    expect_bad("script-count", "exceeds ND_SCRIPT_TABLE_MAX",
               lambda m: m.__setitem__(
                   "script_tables",
                   m["script_tables"]
                   + [copy.deepcopy(m["script_tables"][0])]))
    expect_bad("script-key", "unknown script table key",
               lambda m: script_table(m, "ND_OBIS_SCRIPT_MDI")
               .__setitem__("key", "ND_OBIS_MISSING"))
    expect_bad("script-dup-table", "duplicate script table key",
               lambda m: m["script_tables"][1]
               .__setitem__("key", m["script_tables"][0]["key"]))
    expect_bad("script-local-only", "local_only must be boolean",
               lambda m: script_table(m, "ND_OBIS_SCRIPT_MDI")
               .__setitem__("local_only", 1))
    expect_bad("local-only-count", "local_only script count 256",
               lambda m: m.__setitem__(
                   "script_tables",
                   [copy.deepcopy(script_table(m, "ND_OBIS_SCRIPT_LOAD_MGMT"))
                    for _ in range(256)]))
    expect_bad("script-dup-id", "duplicate script id",
               lambda m: script_table(m, "ND_OBIS_SCRIPT_TARIFF")
               ["scripts"][1].__setitem__(
                   "id", m["script_tables"][0]["scripts"][0]["id"]))
    expect_bad("script-id-range", "script id out of range",
               lambda m: script_table(m, "ND_OBIS_SCRIPT_MDI")
               ["scripts"][0].__setitem__("id", 0))
    expect_bad("script-actions-empty", "action count out of range",
               lambda m: script_table(m, "ND_OBIS_SCRIPT_MDI")
               ["scripts"][0].__setitem__("actions", []))
    expect_bad("script-service", "invalid service_id",
               lambda m: script_table(m, "ND_OBIS_SCRIPT_MDI")
               ["scripts"][0]["actions"][0].__setitem__("service_id", 3))
    expect_bad("script-class", "unknown class_id",
               lambda m: script_table(m, "ND_OBIS_SCRIPT_MDI")
               ["scripts"][0]["actions"][0].__setitem__("class_id", 255))
    expect_bad("script-target", "unknown script target_key",
               lambda m: script_table(m, "ND_OBIS_SCRIPT_MDI")
               ["scripts"][0]["actions"][0].__setitem__(
                   "target_key", "ND_OBIS_MISSING"))
    expect_bad("script-member", "member out of range",
               lambda m: script_table(m, "ND_OBIS_SCRIPT_MDI")
               ["scripts"][0]["actions"][0].__setitem__("member", 0))
    expect_bad("script-param-len", "exceeds ND_SCRIPT_PARAM_MAX",
               lambda m: script_table(m, "ND_OBIS_SCRIPT_MDI")
               ["scripts"][0]["actions"][0].__setitem__(
                   "param", [0] * 33))
    expect_bad("script-param-byte", "action param byte out of range",
               lambda m: script_table(m, "ND_OBIS_SCRIPT_MDI")
               ["scripts"][0]["actions"][0].__setitem__(
                   "param", [256]))
    expect_bad("calendar-slot", "calendar slot out of range",
               lambda m: m["port_rules"]["calendar_slots"][0]
               .__setitem__("slot", 4))
    expect_bad("calendar-key", "unknown calendar key",
               lambda m: m["port_rules"]["calendar_slots"][0]
               .__setitem__("key", "ND_OBIS_MISSING"))
    expect_bad("calendar-dup", "duplicate calendar slot key",
               lambda m: m["port_rules"]["calendar_slots"][1]
               .__setitem__("key",
                            m["port_rules"]["calendar_slots"][0]["key"]))
    expect_bad("calendar-count", "calendar_slots count 256",
               lambda m: m["port_rules"].__setitem__(
                   "calendar_slots",
                   [copy.deepcopy(m["port_rules"]["calendar_slots"][0])
                    for _ in range(256)]))
    expect_bad("extended-key", "unknown extended key",
               lambda m: m["port_rules"]["extended_to_register_keys"]
               .__setitem__(0, "ND_OBIS_MISSING"))
    expect_bad("extended-dup", "duplicate extended key",
               lambda m: m["port_rules"]["extended_to_register_keys"]
               .__setitem__(1, m["port_rules"]
                            ["extended_to_register_keys"][0]))
    expect_bad("extended-count", "extended_to_register_keys count 256",
               lambda m: m["port_rules"].__setitem__(
                   "extended_to_register_keys",
                   [m["port_rules"]["extended_to_register_keys"][0]] * 256))
    expect_bad("billing-unknown", "billing_profile_key",
               lambda m: m["port_rules"].__setitem__(
                   "billing_profile_key", "ND_OBIS_MISSING"))
    expect_bad("billing-object", "is not a profile",
               lambda m: m["port_rules"].__setitem__(
                   "billing_profile_key", "ND_OBIS_CLOCK"))
    expect_bad("assoc-sap", "client_sap out of range",
               lambda m: m["association_fallback"].__setitem__(
                   "client_sap", 256))
    expect_bad("assoc-sap-key", "unknown association_fallback sap_ln_key",
               lambda m: m["association_fallback"].__setitem__(
                   "sap_ln_key", "ND_OBIS_MISSING"))
    expect_bad("assoc-seeds-empty", "association_fallback seeds empty",
               lambda m: m["association_fallback"].__setitem__("seeds", []))
    expect_bad("assoc-seed-key", "unknown association_fallback seed key",
               lambda m: m["association_fallback"]["seeds"][0]
               .__setitem__("key", "ND_OBIS_MISSING"))
    expect_bad("assoc-seed-class", "association_fallback class_id out of range",
               lambda m: m["association_fallback"]["seeds"][0]
               .__setitem__("class_id", 256))
    expect_bad("assoc-seed-version", "association_fallback version out of range",
               lambda m: m["association_fallback"]["seeds"][0]
               .__setitem__("version", 256))
    expect_bad("assoc-seed-count", "association seed count 256",
               lambda m: m["association_fallback"].__setitem__(
                   "seeds",
                   [copy.deepcopy(m["association_fallback"]["seeds"][0])
                    for _ in range(256)]))
    expect_bad("assoc-seed-registry", "ND_IDIS_REGISTRY_MAX 360",
               lambda m: m["association_fallback"].__setitem__(
                   "seeds",
                   [copy.deepcopy(m["association_fallback"]["seeds"][0])
                    for _ in range(361)]))
    bad = copy.deepcopy(base)
    script_table(bad, "ND_OBIS_SCRIPT_MDI")["scripts"][0]["actions"][0][
        "param"] = [0, 0, 1, 0, 0, 255]
    validate_model(bad, objects, class_ids, max_captures)
    bad = copy.deepcopy(base)
    script_table(bad, "ND_OBIS_SCRIPT_MDI")["scripts"][0]["actions"][0][
        "ln"] = [0, 0, 1, 0, 0, 255]
    _expect_error("script-raw-obis", "raw six-byte OBIS",
                  lambda: check_no_raw_obis(bad))
    check_raw = copy.deepcopy(base)
    check_raw["profiles"][0]["captures"][0]["obis"] = [0, 0, 1, 0, 0, 255]
    _expect_error("raw-obis", "raw six-byte OBIS",
                  lambda: check_no_raw_obis(check_raw))
    # Overlay fixture integration check when present.
    fixture = ROOT / "tests/fixtures/idis_order_overlay_synthetic.yaml"
    if fixture.is_file():
        merged, overlay_objects = merge_overlay(base, objects, fixture)
        (overlay_profile, overlay_register, overlay_register_objects,
         overlay_data, overlay_script, overlay_port_rules,
         overlay_association) = generate(merged, overlay_objects, overlay=True)
        if "ND_IDIS_REG_PARAM_COUNT 9u" not in overlay_register:
            raise AssertionError("self-check: overlay register count")
        if "ND_IDIS_REG_OBJ_COUNT 43u" not in overlay_register_objects:
            raise AssertionError("self-check: overlay register object count")
        if "ND_IDIS_DATA_COUNT 68u" not in overlay_data:
            raise AssertionError("self-check: overlay data count")
        if "ND_IDIS_DATA_PROFILE_TARGET_COUNT 7u" not in overlay_data:
            raise AssertionError("self-check: overlay data target count")
        if "ND_IDIS_SCRIPT_GEN_TABLE_COUNT 10u" not in overlay_script:
            raise AssertionError("self-check: overlay script table count")
        if "ND_PORT_LOCAL_ONLY_SCRIPT_COUNT 6u" not in overlay_port_rules \
                or "ND_PORT_EXTENDED_TO_REGISTER_COUNT 3u" \
                not in overlay_port_rules:
            raise AssertionError("self-check: overlay port rule counts")
        if merged["port_rules"]["extended_to_register_keys"][-1] \
                != "ND_OBIS_PQ_SAG_DURATION_L1":
            raise AssertionError(
                "self-check: overlay extended key append missing")
        if "ND_ASSOC_SEED_COUNT 5u" not in overlay_association:
            raise AssertionError("self-check: overlay association count")
        _expect_error(
            "overlay-delete-reg-obj", "cannot delete unknown register object",
            lambda: merge_overlay_with_temp(base, objects,
                {"register_objects_delete": ["ND_OBIS_NOPE"]}))
        _expect_error(
            "overlay-delete-data", "cannot delete unknown data object",
            lambda: merge_overlay_with_temp(base, objects,
                {"data_objects_delete": ["ND_OBIS_NOPE"]}))
        _expect_error(
            "overlay-delete-script", "cannot delete unknown script table",
            lambda: merge_overlay_with_temp(base, objects,
                {"script_tables_delete": ["ND_OBIS_NOPE"]}))
        merged_port, _ = merge_overlay_with_temp(
            base, objects,
            {"port_rules": {"billing_profile_key": "ND_OBIS_LOAD_PROFILE_1"}})
        if merged_port["port_rules"]["billing_profile_key"] \
                != "ND_OBIS_LOAD_PROFILE_1":
            raise AssertionError("self-check: overlay port_rules update missing")
        merged_assoc, _ = merge_overlay_with_temp(
            base, objects,
            {"association_fallback": {"client_sap": 17}})
        if merged_assoc["association_fallback"]["client_sap"] != 17:
            raise AssertionError(
                "self-check: overlay association_fallback update missing")
    print("idis profile tables self-check ok (245 objects, 22 profiles, "
          "10 register params, 43 register objects, 68 data objects, "
          "10 script tables / 50 scripts / 54 actions, 5 local-only rules, "
          "8 calendar slots, 5 association seeds, negative fixtures rejected)")
    return 0


def merge_overlay_with_temp(base: dict, objects: dict[str, tuple[int, ...]],
                            mapping: dict):
    import tempfile
    handle = tempfile.NamedTemporaryFile("w", suffix=".yaml", delete=False,
                                         encoding="utf-8")
    try:
        with handle:
            handle.write("version: 1\nprofile: idis_pack3\n")
            for key, value in mapping.items():
                handle.write(f"{key}: {value!r}\n")
        return merge_overlay(base, objects, Path(handle.name))
    finally:
        Path(handle.name).unlink(missing_ok=True)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--self-check", action="store_true")
    parser.add_argument("--overlay", type=Path)
    parser.add_argument("--out-dir", type=Path)
    args = parser.parse_args(argv[1:])
    if args.self_check:
        return self_check()
    base_objects = load_objects()
    base_model = load_profile()
    class_ids = parse_class_ids()
    max_captures = parse_max_captures()
    if args.overlay is not None:
        overlay_path = args.overlay
        if not overlay_path.is_absolute():
            overlay_path = ROOT / overlay_path
        model, objects = merge_overlay(base_model, base_objects, overlay_path)
        validate_model(model, objects, class_ids, max_captures, overlay=True)
        check_no_raw_obis({k: v for k, v in model.items()
                           if k not in ("objects", "object_overrides")},
                          "idis_profile.yaml overlay")
        profile_text = render_profile_inc(model, objects)
        register_text = render_register_inc(model, objects)
        register_objects_text = render_register_objects_inc(model, objects)
        data_text = render_data_inc(model, objects)
        script_text = render_script_table_inc(model, objects)
        port_rules_text = render_port_rules_inc(model, objects)
        association_text = render_association_seeds_inc(model, objects)
        out_dir = args.out_dir or OVERLAY_DEFAULT
        if not out_dir.is_absolute():
            out_dir = ROOT / out_dir
        out_dir.mkdir(parents=True, exist_ok=True)
        (out_dir / "nd_idis_profile_table.inc").write_text(profile_text, encoding="utf-8")
        (out_dir / "nd_ic_register_params.inc").write_text(register_text, encoding="utf-8")
        (out_dir / "nd_ic_register_objects.inc").write_text(register_objects_text, encoding="utf-8")
        (out_dir / "nd_ic_data_table.inc").write_text(data_text, encoding="utf-8")
        (out_dir / "nd_ic_script_table.inc").write_text(script_text, encoding="utf-8")
        (out_dir / "nd_cosem_port_rules.inc").write_text(port_rules_text, encoding="utf-8")
        (out_dir / "nd_ic_association_seeds.inc").write_text(association_text, encoding="utf-8")
        print(f"wrote overlay tables to {out_dir.relative_to(ROOT) if out_dir.is_relative_to(ROOT) else out_dir}")
        return 0
    validate_model(base_model, base_objects, class_ids, max_captures)
    if not args.overlay:
        header_tuples, named = parse_ids_tuples()
        check_dual_source_sets(header_tuples, named, base_objects)
    profile_text = render_profile_inc(base_model, base_objects)
    register_text = render_register_inc(base_model, base_objects)
    register_objects_text = render_register_objects_inc(base_model, base_objects)
    data_text = render_data_inc(base_model, base_objects)
    script_text = render_script_table_inc(base_model, base_objects)
    port_rules_text = render_port_rules_inc(base_model, base_objects)
    association_text = render_association_seeds_inc(base_model, base_objects)
    if args.check:
        for path, expected in ((PROFILE_INC, profile_text),
                               (REGISTER_INC, register_text),
                               (REGISTER_OBJECTS_INC, register_objects_text),
                               (DATA_INC, data_text),
                               (SCRIPT_INC, script_text),
                               (PORT_RULES_INC, port_rules_text),
                               (ASSOCIATION_SEEDS_INC, association_text)):
            current = path.read_text(encoding="utf-8") if path.is_file() else ""
            if current != expected:
                print(f"{path.relative_to(ROOT)} is stale; run "
                      "tools/generators/gen_idis_profile_tables.py", file=sys.stderr)
                return 1
        print(f"idis profile tables ok ({len(base_model['profiles'])} profiles, "
              f"{sum(len(p['captures']) for p in base_model['profiles'])} captures, "
              f"{len(base_model['register_params'])} register params, "
              f"{len(base_model['register_objects'])} register objects, "
              f"{len(base_model['data_objects'])} data objects, "
              f"{len(base_model['script_tables'])} script tables)")
        return 0
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    PROFILE_INC.write_text(profile_text, encoding="utf-8")
    REGISTER_INC.write_text(register_text, encoding="utf-8")
    REGISTER_OBJECTS_INC.write_text(register_objects_text, encoding="utf-8")
    DATA_INC.write_text(data_text, encoding="utf-8")
    SCRIPT_INC.write_text(script_text, encoding="utf-8")
    PORT_RULES_INC.write_text(port_rules_text, encoding="utf-8")
    ASSOCIATION_SEEDS_INC.write_text(association_text, encoding="utf-8")
    print(f"wrote {PROFILE_INC.relative_to(ROOT)}, "
          f"{REGISTER_INC.relative_to(ROOT)}, "
          f"{REGISTER_OBJECTS_INC.relative_to(ROOT)}, "
          f"{DATA_INC.relative_to(ROOT)}, "
          f"{SCRIPT_INC.relative_to(ROOT)}, "
          f"{PORT_RULES_INC.relative_to(ROOT)} and "
          f"{ASSOCIATION_SEEDS_INC.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main(sys.argv))
    except ValueError as exc:
        print(f"idis profile tables: {exc}", file=sys.stderr)
        raise SystemExit(1)
