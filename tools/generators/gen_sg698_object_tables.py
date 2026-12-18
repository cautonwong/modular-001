#!/usr/bin/env python3
"""Generate State Grid object metadata `.inc` tables from the order schema.

`modules/nd-profiles-stategrid/schemas/stategrid_698_meta.yaml` is the only
source for the five hand-written product metadata tables under
`components/profiles/stategrid_single/object/`.  The generator emits compact
const `.inc` snippets into the `generated/meta/` subdirectory (the parent
`generated/` directory is owned by `hx schema hfp-bundle --object-gen`) and
validates all symbol references and OAD/ID bounds.

Usage:
    tools/generators/gen_sg698_object_tables.py                  # write .inc
    tools/generators/gen_sg698_object_tables.py --check          # byte check
    tools/generators/gen_sg698_object_tables.py --self-check     # fixtures
    tools/generators/gen_sg698_object_tables.py --overlay YAML --out-dir DIR
"""
from __future__ import annotations

import argparse
import copy
import re
import sys
from pathlib import Path

import yaml

ROOT = Path(__file__).resolve().parents[2]
SCHEMA = ROOT / "modules/nd-profiles-stategrid/schemas/stategrid_698_meta.yaml"
CATALOG_IDS = (
    ROOT / "components/profiles/stategrid_single/object/generated/"
    "nd_obj_catalog_ids.h")
DL698_TYPES = ROOT / "components/protocol/dl698/nd698_types.h"
OUT_DIR = (ROOT / "components/profiles/stategrid_single/object/generated/"
           "meta")
VARIABLE_INC = OUT_DIR / "nd_obj_variable_scalers.inc"
PREPAID_INC = OUT_DIR / "nd_obj_prepaid_oi.inc"
EVENT_INC = OUT_DIR / "nd_obj_event_oad_list.inc"
RECORD_HEADS_INC = OUT_DIR / "nd_obj_record_heads.inc"
PARAMETER_INC = OUT_DIR / "nd_obj_parameter_tables.inc"
OVERLAY_DEFAULT = ROOT / "build/sg698-object-overlay"

HEAD_NAMES = (
    "head_freez",
    "head_t0",
    "head_t1",
    "head_t3",
    "head_t4",
    "head_t5",
    "head_t6",
    "head_t9",
)
IDENTIFIER = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*$")
OUTPUTS = (
    VARIABLE_INC,
    PREPAID_INC,
    EVENT_INC,
    RECORD_HEADS_INC,
    PARAMETER_INC,
)


def _int(value, where: str, low: int | None = None,
         high: int | None = None) -> int:
    if isinstance(value, bool) or not isinstance(value, int):
        raise ValueError(f"{where}: expected an integer, got {value!r}")
    if low is not None and value < low:
        raise ValueError(f"{where}: value {value} below {low}")
    if high is not None and value > high:
        raise ValueError(f"{where}: value {value} above {high}")
    return value


def _identifier(value, where: str) -> str:
    if not isinstance(value, str) or not IDENTIFIER.match(value):
        raise ValueError(f"{where}: invalid identifier {value!r}")
    return value


def load_yaml(path: Path):
    try:
        return yaml.safe_load(path.read_text(encoding="utf-8"))
    except (OSError, yaml.YAMLError) as exc:
        raise ValueError(f"cannot read {path}: {exc}") from exc


def load_schema(path: Path = SCHEMA) -> dict:
    data = load_yaml(path)
    if not isinstance(data, dict):
        raise ValueError(f"{path}: expected mapping")
    return data


def load_catalog_sources(path: Path = CATALOG_IDS) -> set[str]:
    text = path.read_text(encoding="utf-8")
    names = set(re.findall(r"\bND_OBJ_SRC_[A-Za-z0-9_]+\b", text))
    if not names:
        raise ValueError(f"no ND_OBJ_SRC_* symbols in {path}")
    return names


def load_dl698_symbols(path: Path = DL698_TYPES) -> tuple[dict[str, int],
                                                            set[str]]:
    text = path.read_text(encoding="utf-8")
    units = {match.group(1): int(match.group(2)) for match in re.finditer(
        r"\b(unit_[A-Za-z0-9_]+)\s*=\s*(\d+)", text)}
    tags = set(re.findall(r"\bTYPE_[A-Za-z0-9_]+\b", text))
    if not units or not tags:
        raise ValueError(f"unit/TYPE symbols missing from {path}")
    return units, tags


def _resolve_unit(value, units: dict[str, int], where: str) -> int:
    if isinstance(value, str):
        if value not in units:
            raise ValueError(f"{where}: unknown unit symbol {value!r}")
        return units[value]
    return _int(value, where, 0, 255)


def validate_model(model: dict, catalog_srcs: set[str],
                   units: dict[str, int], tags: set[str]) -> dict:
    if model.get("version") != 1 \
            or model.get("profile") != "stategrid_single":
        raise ValueError(
            "stategrid_698_meta.yaml: expected version 1 / "
            "profile stategrid_single")

    scalers = model.get("variable_scalers")
    if not isinstance(scalers, list) or not scalers:
        raise ValueError("variable_scalers list missing")
    seen_oi: set[int] = set()
    for index, row in enumerate(scalers):
        where = f"variable_scalers[{index}]"
        if not isinstance(row, dict):
            raise ValueError(f"{where}: expected mapping")
        oi = _int(row.get("oi"), f"{where}.oi", 0, 0xFFFF)
        if oi in seen_oi:
            raise ValueError(f"duplicate variable scaler oi 0x{oi:04X}")
        seen_oi.add(oi)
        _int(row.get("convert"), f"{where}.convert", -128, 127)
        _resolve_unit(row.get("unit"), units, f"{where}.unit")

    prepaid = model.get("prepaid_ois")
    if not isinstance(prepaid, list) or not prepaid:
        raise ValueError("prepaid_ois list missing")
    seen_prepaid: set[int] = set()
    for index, value in enumerate(prepaid):
        oi = _int(value, f"prepaid_ois[{index}]", 0, 0xFFFF)
        if oi in seen_prepaid:
            raise ValueError(f"duplicate prepaid oi 0x{oi:04X}")
        seen_prepaid.add(oi)

    events = model.get("event_oad_list")
    if not isinstance(events, list) or not events:
        raise ValueError("event_oad_list list missing")
    seen_oad: set[int] = set()
    for index, value in enumerate(events):
        oad = _int(value, f"event_oad_list[{index}]", 0, 0xFFFFFFFF)
        if oad in seen_oad:
            raise ValueError(f"duplicate event oad 0x{oad:08X}")
        seen_oad.add(oad)

    heads = model.get("record_heads")
    if not isinstance(heads, dict):
        raise ValueError("record_heads mapping missing")
    missing = [name for name in HEAD_NAMES if name not in heads]
    if missing:
        raise ValueError(f"record_heads missing required head {missing[0]}")
    extra = sorted(set(heads) - set(HEAD_NAMES))
    if extra:
        raise ValueError(f"record_heads unknown head {extra[0]}")
    for name in HEAD_NAMES:
        oads = heads[name]
        if not isinstance(oads, list) or not 1 <= len(oads) <= 32:
            raise ValueError(
                f"record_heads.{name}: OAD count out of range 1..32")
        seen: set[int] = set()
        for index, raw in enumerate(oads):
            oad = _int(raw, f"record_heads.{name}[{index}]", 0, 0xFFFFFFFF)
            if oad in seen:
                raise ValueError(
                    f"record_heads.{name}: duplicate record head OAD "
                    f"0x{oad:08X}")
            seen.add(oad)

    items = model.get("parameter_items")
    if not isinstance(items, list) or not items:
        raise ValueError("parameter_items list missing")
    seen_src: set[str] = set()
    for index, row in enumerate(items):
        where = f"parameter_items[{index}]"
        if not isinstance(row, dict):
            raise ValueError(f"{where}: expected mapping")
        src = row.get("src")
        if not isinstance(src, str) or src not in catalog_srcs:
            raise ValueError(f"{where}: unknown parameter src {src!r}")
        if src in seen_src:
            raise ValueError(f"duplicate parameter item src {src}")
        seen_src.add(src)
        _int(row.get("len"), f"{where}.len", 1, 255)
        _identifier(row.get("index"), f"{where}.index")

    items_4300 = model.get("parameter_4300_items")
    if not isinstance(items_4300, list) or not items_4300:
        raise ValueError("parameter_4300_items list missing")
    seen_ids: set[int] = set()
    for index, row in enumerate(items_4300):
        where = f"parameter_4300_items[{index}]"
        if not isinstance(row, dict):
            raise ValueError(f"{where}: expected mapping")
        item_id = _int(row.get("id"), f"{where}.id", 0, 0xFFFF)
        if item_id in seen_ids:
            raise ValueError(f"duplicate parameter 4300 id 0x{item_id:04X}")
        seen_ids.add(item_id)
        tag = row.get("tag")
        if not isinstance(tag, str) or tag not in tags:
            raise ValueError(f"{where}: unknown TYPE_* tag {tag!r}")
        _int(row.get("len"), f"{where}.len", 1, 255)
        _identifier(row.get("index"), f"{where}.index")

    return {
        "scaler_count": len(scalers),
        "prepaid_count": len(prepaid),
        "event_count": len(events),
        "head_count": len(heads),
        "parameter_count": len(items),
        "parameter_4300_count": len(items_4300),
    }


def merge_overlay(base_model: dict, overlay_path: Path) -> dict:
    overlay = load_yaml(overlay_path)
    if not isinstance(overlay, dict):
        raise ValueError(f"{overlay_path}: expected mapping")
    model = copy.deepcopy(base_model)
    if "variable_scalers" in overlay:
        rows = model.get("variable_scalers", [])
        by_oi = {row["oi"]: row for row in rows
                 if isinstance(row, dict) and "oi" in row}
        for override in overlay.get("variable_scalers", []) or []:
            if not isinstance(override, dict) or "oi" not in override:
                raise ValueError(f"{overlay_path}: invalid variable_scalers override")
            oi = override["oi"]
            if oi in by_oi:
                by_oi[oi].update(copy.deepcopy(override))
            else:
                rows.append(copy.deepcopy(override))
    if "prepaid_ois_delete" in overlay or "prepaid_ois_add" in overlay:
        rows = model.get("prepaid_ois", [])
        for value in overlay.get("prepaid_ois_delete", []) or []:
            before = len(rows)
            rows[:] = [row for row in rows if row != value]
            if len(rows) == before:
                raise ValueError(f"{overlay_path}: cannot delete unknown prepaid oi {value!r}")
        for value in overlay.get("prepaid_ois_add", []) or []:
            rows.append(value)
    if "event_oad_list" in overlay:
        if not isinstance(overlay["event_oad_list"], list):
            raise ValueError(f"{overlay_path}: event_oad_list must be a list")
        model["event_oad_list"] = copy.deepcopy(overlay["event_oad_list"])
    if "record_heads" in overlay:
        heads = overlay["record_heads"]
        if not isinstance(heads, dict):
            raise ValueError(f"{overlay_path}: record_heads must be a mapping")
        target = model.get("record_heads", {})
        for name, oads in heads.items():
            target[name] = copy.deepcopy(oads)
    for field, key, label in (
            ("parameter_items", "src", "parameter item"),
            ("parameter_4300_items", "id", "parameter 4300 item")):
        if field not in overlay:
            continue
        rows = model.get(field, [])
        by_key = {row[key]: row for row in rows
                  if isinstance(row, dict) and key in row}
        for override in overlay.get(field, []) or []:
            if not isinstance(override, dict) or key not in override:
                raise ValueError(f"{overlay_path}: invalid {field} override")
            value = override[key]
            if value in by_key:
                by_key[value].update(copy.deepcopy(override))
            else:
                rows.append(copy.deepcopy(override))
    return model


def _header() -> list[str]:
    return [
        "/* Generated by tools/generators/gen_sg698_object_tables.py from",
        " * modules/nd-profiles-stategrid/schemas/stategrid_698_meta.yaml; "
        "do not edit. */",
    ]


def _unit_text(value) -> str:
    return value if isinstance(value, str) else str(int(value))


def render_variable_scalers(model: dict) -> str:
    rows = model["variable_scalers"]
    lines = _header() + [
        f"#define ND_OBJ_VARIABLE_SCALER_COUNT {len(rows)}u",
        "",
        "static const struct {",
        "    uint16_t oi;",
        "    int8_t convert;",
        "    uint8_t unit;",
        "} variable_scalers[ND_OBJ_VARIABLE_SCALER_COUNT] = {",
    ]
    for row in rows:
        lines.append(
            f"    {{ 0x{row['oi']:04X}, {row['convert']}, "
            f"{_unit_text(row['unit'])} }},")
    lines += ["};", ""]
    return "\n".join(lines)


def _wrap_hex(values: list[str], per_line: int, indent: str) -> list[str]:
    lines = []
    for start in range(0, len(values), per_line):
        lines.append(indent + ", ".join(values[start:start + per_line]) + ",")
    return lines


def render_prepaid_oi(model: dict) -> str:
    rows = model["prepaid_ois"]
    lines = _header() + [
        f"#define ND_OBJ_PREPAID_OI_COUNT {len(rows)}u",
        "",
        "static const uint16_t prepaid_oi[ND_OBJ_PREPAID_OI_COUNT] = {",
    ]
    lines += _wrap_hex([f"0x{value:04X}u" for value in rows], 7, "    ")
    lines += ["};", ""]
    return "\n".join(lines)


def render_event_oad_list(model: dict) -> str:
    rows = model["event_oad_list"]
    lines = _header() + [
        f"#define ND_OBJ_EVENT_OAD_COUNT {len(rows)}u",
        "",
        "static const uint32_t event_oad_list[ND_OBJ_EVENT_OAD_COUNT] = {",
    ]
    lines += _wrap_hex([f"0x{value:08X}u" for value in rows], 6, "    ")
    lines += ["};", ""]
    return "\n".join(lines)


def render_record_heads(model: dict) -> str:
    heads = model["record_heads"]
    lines = _header() + [""]
    for name in HEAD_NAMES:
        oads = heads[name]
        values = [f"{len(oads)}u"] + [f"0x{oad:08X}u" for oad in oads]
        lines.append(
            f"static const uint32_t {name}[] = {{ "
            + ", ".join(values) + " };")
    lines.append("")
    return "\n".join(lines)


def render_parameter_tables(model: dict) -> str:
    items = model["parameter_items"]
    items_4300 = model["parameter_4300_items"]
    lines = _header() + [
        f"#define ND_OBJ_PARAM_ITEM_COUNT {len(items)}u",
        f"#define ND_OBJ_PARAM_4300_ITEM_COUNT {len(items_4300)}u",
        "",
        "static const param_item_t param_items[ND_OBJ_PARAM_ITEM_COUNT] = {",
    ]
    for row in items:
        lines.append(
            f"    {{ {row['src']}, {row['index']}, {row['len']}u }},")
    lines += [
        "};",
        "",
        "static const param_get4300_item_t "
        "param_get4300_items[ND_OBJ_PARAM_4300_ITEM_COUNT] = {",
    ]
    for row in items_4300:
        lines.append(
            f"    {{ 0x{row['id']:04X}u, {row['tag']}, "
            f"{row['len']}u, {row['index']} }},")
    lines += ["};", ""]
    return "\n".join(lines)


def render_all(model: dict) -> tuple[str, str, str, str, str]:
    return (
        render_variable_scalers(model),
        render_prepaid_oi(model),
        render_event_oad_list(model),
        render_record_heads(model),
        render_parameter_tables(model),
    )


def generate(model: dict, catalog_srcs: set[str], units: dict[str, int],
             tags: set[str]) -> tuple[str, str, str, str, str]:
    validate_model(model, catalog_srcs, units, tags)
    return render_all(model)


def _expect_error(label: str, substring: str, action) -> None:
    try:
        action()
    except ValueError as exc:
        if substring not in str(exc):
            raise AssertionError(f"self-check {label}: wrong error: {exc}")
        return
    raise AssertionError(f"self-check {label}: expected failure")


def self_check() -> int:
    model = load_schema()
    catalog_srcs = load_catalog_sources()
    units, tags = load_dl698_symbols()
    base = copy.deepcopy(model)
    stats = validate_model(base, catalog_srcs, units, tags)
    expected = {
        "scaler_count": 15,
        "prepaid_count": 27,
        "event_count": 23,
        "head_count": 8,
        "parameter_count": 16,
        "parameter_4300_count": 10,
    }
    if stats != expected:
        raise AssertionError(f"self-check: counts {stats} != {expected}")
    texts = generate(base, catalog_srcs, units, tags)
    if "ND_OBJ_VARIABLE_SCALER_COUNT 15u" not in texts[0] \
            or "ND_OBJ_PREPAID_OI_COUNT 27u" not in texts[1] \
            or "ND_OBJ_EVENT_OAD_COUNT 23u" not in texts[2] \
            or "head_freez[] = { 2u," not in texts[3] \
            or "ND_OBJ_PARAM_ITEM_COUNT 16u" not in texts[4] \
            or "ND_OBJ_PARAM_4300_ITEM_COUNT 10u" not in texts[4]:
        raise AssertionError("self-check: generated counts missing")

    def expect_bad(label: str, substring: str, mutate) -> None:
        bad = copy.deepcopy(base)
        mutate(bad)
        _expect_error(label, substring,
                      lambda: validate_model(bad, catalog_srcs, units, tags))

    expect_bad("scaler-dup", "duplicate variable scaler oi",
               lambda m: m["variable_scalers"].append(
                   copy.deepcopy(m["variable_scalers"][0])))
    expect_bad("scaler-oi", "above 65535",
               lambda m: m["variable_scalers"][0].__setitem__("oi", 0x10000))
    expect_bad("scaler-convert-low", "below -128",
               lambda m: m["variable_scalers"][0].__setitem__("convert", -129))
    expect_bad("scaler-convert-high", "above 127",
               lambda m: m["variable_scalers"][0].__setitem__("convert", 128))
    expect_bad("scaler-unit-symbol", "unknown unit symbol",
               lambda m: m["variable_scalers"][0].__setitem__("unit", "unit_NOPE"))
    expect_bad("scaler-unit-range", "above 255",
               lambda m: m["variable_scalers"][0].__setitem__("unit", 256))
    expect_bad("prepaid-dup", "duplicate prepaid oi",
               lambda m: m["prepaid_ois"].append(m["prepaid_ois"][0]))
    expect_bad("prepaid-range", "above 65535",
               lambda m: m["prepaid_ois"].__setitem__(0, 0x10000))
    expect_bad("prepaid-empty", "prepaid_ois list missing",
               lambda m: m.__setitem__("prepaid_ois", []))
    expect_bad("event-dup", "duplicate event oad",
               lambda m: m["event_oad_list"].append(m["event_oad_list"][0]))
    expect_bad("event-range", "above 4294967295",
               lambda m: m["event_oad_list"].__setitem__(0, 0x100000000))
    expect_bad("event-empty", "event_oad_list list missing",
               lambda m: m.__setitem__("event_oad_list", []))
    expect_bad("head-missing", "missing required head",
               lambda m: m["record_heads"].pop("head_t9"))
    expect_bad("head-empty", "OAD count out of range",
               lambda m: m["record_heads"].__setitem__("head_freez", []))
    expect_bad("head-over", "OAD count out of range",
               lambda m: m["record_heads"].__setitem__(
                   "head_freez", list(range(33))))
    expect_bad("head-dup", "duplicate record head OAD",
               lambda m: m["record_heads"]["head_freez"].append(0x20230200))
    expect_bad("head-range", "above 4294967295",
               lambda m: m["record_heads"]["head_freez"].__setitem__(
                   0, 0x100000000))
    expect_bad("param-src", "unknown parameter src",
               lambda m: m["parameter_items"][0].__setitem__(
                   "src", "ND_OBJ_SRC_NOPE"))
    expect_bad("param-dup", "duplicate parameter item src",
               lambda m: m["parameter_items"][1].__setitem__(
                   "src", m["parameter_items"][0]["src"]))
    expect_bad("param-len-low", "below 1",
               lambda m: m["parameter_items"][0].__setitem__("len", 0))
    expect_bad("param-len-high", "above 255",
               lambda m: m["parameter_items"][0].__setitem__("len", 256))
    expect_bad("param-index", "invalid identifier",
               lambda m: m["parameter_items"][0].__setitem__("index", "1bad"))
    expect_bad("p4300-dup", "duplicate parameter 4300 id",
               lambda m: m["parameter_4300_items"].append(
                   copy.deepcopy(m["parameter_4300_items"][0])))
    expect_bad("p4300-id", "above 65535",
               lambda m: m["parameter_4300_items"][0].__setitem__(
                   "id", 0x10000))
    expect_bad("p4300-tag", "unknown TYPE_* tag",
               lambda m: m["parameter_4300_items"][0].__setitem__(
                   "tag", "TYPE_NOPE"))
    expect_bad("p4300-len-low", "below 1",
               lambda m: m["parameter_4300_items"][0].__setitem__("len", 0))
    expect_bad("p4300-len-high", "above 255",
               lambda m: m["parameter_4300_items"][0].__setitem__("len", 256))
    expect_bad("p4300-index", "invalid identifier",
               lambda m: m["parameter_4300_items"][0].__setitem__(
                   "index", "9bad"))

    fixture = ROOT / "tests/fixtures/sg698_order_overlay_synthetic.yaml"
    if fixture.is_file():
        merged = merge_overlay(base, fixture)
        overlay_texts = generate(merged, catalog_srcs, units, tags)
        scaler = next(row for row in merged["variable_scalers"]
                      if row["oi"] == 0x2000)
        if scaler["convert"] != -2 or _resolve_unit(
                scaler["unit"], units, "overlay") != units["unit_Hz"]:
            raise AssertionError("self-check: overlay scaler change missing")
        if len(merged["prepaid_ois"]) != 27 \
                or 0x2099 not in merged["prepaid_ois"] \
                or 0x201A in merged["prepaid_ois"]:
            raise AssertionError("self-check: overlay prepaid add/delete missing")
        if len(merged["event_oad_list"]) != 22 \
                or 0x30400200 in merged["event_oad_list"]:
            raise AssertionError("self-check: overlay event list change missing")
        if merged["record_heads"]["head_freez"] != [
                0x20230200, 0x20210200, 0x33000200]:
            raise AssertionError("self-check: overlay record head change missing")
        item = next(row for row in merged["parameter_4300_items"]
                    if row["id"] == 0x0301)
        if item["len"] != 5:
            raise AssertionError("self-check: overlay parameter change missing")
        if "head_freez[] = { 3u," not in overlay_texts[3] \
                or "0x2099u" not in overlay_texts[1] \
                or "0x30400200u" in overlay_texts[2]:
            raise AssertionError("self-check: overlay rendering missing")
        _expect_error(
            "overlay-delete-prepaid", "cannot delete unknown prepaid oi",
            lambda: merge_overlay_with_temp(
                base, {"prepaid_ois_delete": [0x9999]}))

    print("sg698 object tables self-check ok (15 scalers, 27 prepaid OIs, "
          "23 event OADs, 8 record heads, 16+10 parameter rows, "
          "negative fixtures rejected)")
    return 0


def _temp_overlay(mapping: dict) -> Path:
    import tempfile
    handle = tempfile.NamedTemporaryFile("w", suffix=".yaml", delete=False,
                                         encoding="utf-8")
    with handle:
        handle.write("version: 1\nprofile: stategrid_single\n")
        for key, value in mapping.items():
            handle.write(f"{key}: {value!r}\n")
    return Path(handle.name)


def merge_overlay_with_temp(base: dict, mapping: dict) -> dict:
    path = _temp_overlay(mapping)
    try:
        return merge_overlay(base, path)
    finally:
        path.unlink(missing_ok=True)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--self-check", action="store_true")
    parser.add_argument("--overlay", type=Path)
    parser.add_argument("--out-dir", type=Path)
    args = parser.parse_args(argv[1:])
    if args.self_check:
        return self_check()
    base_model = load_schema()
    catalog_srcs = load_catalog_sources()
    units, tags = load_dl698_symbols()
    if args.overlay is not None:
        overlay_path = args.overlay
        if not overlay_path.is_absolute():
            overlay_path = ROOT / overlay_path
        model = merge_overlay(base_model, overlay_path)
        texts = generate(model, catalog_srcs, units, tags)
        out_dir = args.out_dir or OVERLAY_DEFAULT
        if not out_dir.is_absolute():
            out_dir = ROOT / out_dir
        out_dir.mkdir(parents=True, exist_ok=True)
        for path, text in zip(OUTPUTS, texts):
            (out_dir / path.name).write_text(text, encoding="utf-8")
        print(f"wrote overlay tables to "
              f"{out_dir.relative_to(ROOT) if out_dir.is_relative_to(ROOT) else out_dir}")
        return 0
    texts = generate(base_model, catalog_srcs, units, tags)
    if args.check:
        for path, expected in zip(OUTPUTS, texts):
            current = path.read_text(encoding="utf-8") if path.is_file() else ""
            if current != expected:
                print(f"{path.relative_to(ROOT)} is stale; run "
                      "tools/generators/gen_sg698_object_tables.py",
                      file=sys.stderr)
                return 1
        print("sg698 object tables ok (15 scalers, 27 prepaid OIs, "
              "23 event OADs, 8 record heads, 16+10 parameter rows)")
        return 0
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    for path, text in zip(OUTPUTS, texts):
        path.write_text(text, encoding="utf-8")
    print("wrote " + ", ".join(str(path.relative_to(ROOT))
                               for path in OUTPUTS))
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main(sys.argv))
    except ValueError as exc:
        print(f"sg698 object tables: {exc}", file=sys.stderr)
        raise SystemExit(1)
