#!/usr/bin/env python3
"""Lock the frozen legacy EEPROM corpus to the persistence schema.

The State Grid meter must keep reading EEPROM blocks written by the legacy
firmware. `modules/nd-profiles-stategrid/schemas/persistence.yaml` owns the layout and
its golden bytes; `hx schema` generates the offset `_Static_assert`s and the
same golden array into `nd_persist_layout.h`. This checker compares all three
copies byte for byte so a schema, generator or corpus edit cannot drift.

Tariff and control-block layouts are covered by the C unit tests
(`test_legacy_tariff_parser`, `test_file_persistence`) and the offset
assertions in `legacy_energy_layout.h`; the binary corpus here freezes the
energy slice that legacy meters read back.
"""
from __future__ import annotations

import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SCHEMA = ROOT / "modules/nd-profiles-stategrid/schemas/persistence.yaml"
HEADER = ROOT / "components/profiles/stategrid_single/object/generated/nd_persist_layout.h"
CORPUS = ROOT / "targets/metering/stategrid_single/legacy_compat"


class CompatError(Exception):
    pass


def schema_blocks(path: Path) -> dict[str, tuple[int, bytes]]:
    """Read the fixed persistence.yaml block shape without a YAML dependency."""
    blocks: list[dict] = []
    current: dict | None = None
    in_golden = False
    for raw in path.read_text(encoding="utf-8").splitlines():
        stripped = raw.strip()
        if raw.startswith("- name:"):
            current = {"name": stripped.split(":", 1)[1].strip(),
                       "size": None, "golden": []}
            blocks.append(current)
            in_golden = False
        elif current is not None:
            if raw.startswith("  size:") and not in_golden:
                current["size"] = int(stripped.split(":", 1)[1])
            elif raw.startswith("  golden:"):
                in_golden = True
            elif in_golden and stripped.startswith("- "):
                try:
                    current["golden"].append(int(stripped[2:]))
                except ValueError:
                    in_golden = False
            elif in_golden and stripped.endswith(":") and not stripped.startswith("- "):
                in_golden = False
    found = {}
    for block in blocks:
        if not block["golden"]:
            continue
        if block["size"] is None:
            raise CompatError(f"{block['name']}: golden without a size")
        data = bytes(block["golden"])
        if len(data) != block["size"]:
            raise CompatError(
                f"{block['name']}: schema golden is {len(data)} B, "
                f"size says {block['size']} B")
        found[block["name"]] = (block["size"], data)
    return found


def generated_golden(header: Path, name: str, size: int) -> bytes:
    text = header.read_text(encoding="utf-8")
    match = re.search(
        rf"nd_persist_{re.escape(name)}_golden\[{size}\]\s*=\s*\{{(.*?)\}};",
        text, re.S)
    if match is None:
        raise CompatError(f"{header}: no {name} golden array")
    values = re.findall(r"0x([0-9A-Fa-f]{2})", match.group(1))
    data = bytes(int(value, 16) for value in values)
    if len(data) != size:
        raise CompatError(
            f"{header}: {name} golden is {len(data)} B, expected {size} B")
    return data


def verify(schema: Path, header: Path, corpus: Path) -> int:
    blocks = schema_blocks(schema)
    if not blocks:
        raise CompatError(f"{schema}: no golden blocks")
    for name, (size, expected) in blocks.items():
        path = corpus / f"{name}.bin"
        if not path.is_file():
            raise CompatError(f"{path}: missing legacy corpus")
        data = path.read_bytes()
        if len(data) != size:
            raise CompatError(
                f"{path}: {len(data)} B, expected {size} B")
        if data != expected:
            offset = next(i for i, (a, b) in enumerate(zip(data, expected))
                          if a != b)
            raise CompatError(
                f"{path}: differs from schema at byte {offset}")
        if generated_golden(header, name, size) != expected:
            raise CompatError(f"{header}: {name} golden differs from schema")
        print(f"legacy_compat: {name} {size} B OK")
    return 0


def self_check() -> int:
    blocks = schema_blocks(SCHEMA)
    if not blocks or HEADER.is_file() is False:
        raise CompatError("self-check needs the real schema and header")
    name = sorted(blocks)[0]
    size, expected = blocks[name]
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        corpus = root / "corpus"
        corpus.mkdir()
        header = root / "layout.h"
        header.write_text(HEADER.read_text(encoding="utf-8"), encoding="utf-8")
        good = corpus / f"{name}.bin"
        good.write_bytes(expected)
        verify(SCHEMA, header, corpus)
        cases = []
        bad = bytearray(expected)
        bad[0] ^= 0xFF
        cases.append(("wrong byte", bytes(bad)))
        cases.append(("short file", expected[:-1]))
        for label, data in cases:
            good.write_bytes(data)
            try:
                verify(SCHEMA, header, corpus)
            except CompatError:
                print(f"legacy_compat self-check: {label} rejected")
            else:
                raise CompatError(f"self-check: {label} accepted")
        good.unlink()
        try:
            verify(SCHEMA, header, corpus)
        except CompatError:
            print("legacy_compat self-check: missing corpus rejected")
        else:
            raise CompatError("self-check: missing corpus accepted")
        good.write_bytes(expected)
        header.write_text(
            HEADER.read_text(encoding="utf-8").replace(
                f"nd_persist_{name}_golden[{size}]",
                f"nd_persist_{name}_golden[{size}] /* drift */", 1),
            encoding="utf-8")
        # A header-only edit still parses; change one golden byte instead.
        text = HEADER.read_text(encoding="utf-8")
        marker = f"nd_persist_{name}_golden[{size}]"
        start = text.index(marker)
        end = text.index("};", start)
        body = text[start:end]
        first = re.search(r"0x[0-9A-Fa-f]{2}", body).group(0)
        swapped = "0x%02x" % (int(first, 16) ^ 0xFF)
        header.write_text(text[:start] + body.replace(first, swapped, 1)
                          + text[end:], encoding="utf-8")
        try:
            verify(SCHEMA, header, corpus)
        except CompatError:
            print("legacy_compat self-check: generated header drift rejected")
        else:
            raise CompatError("self-check: header drift accepted")
    print("legacy_compat self-check: OK")
    return 0


def main() -> int:
    try:
        # The fixtures run on every invocation so CI cannot turn the scan
        # into a fixture-only pass.
        self_check()
        return verify(SCHEMA, HEADER, CORPUS)
    except CompatError as error:
        print(f"legacy_compat: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
