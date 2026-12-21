#!/usr/bin/env python3
"""Lock the frozen legacy EEPROM corpus to the native C11 persistence golden.

The State Grid meter must keep reading EEPROM blocks written by the legacy
firmware. `nd_persist_layout.h` owns the `_Static_assert` field offsets and the
172 B `nd_persist_legacy_energy_golden` array; this checker compares the
checked-in `legacy_energy.bin` corpus against that C constant byte for byte so
neither the header nor the corpus can drift.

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
HEADER = (ROOT / "components/profiles/stategrid_single/object/generated/"
          "nd_persist_layout.h")
CORPUS = ROOT / "targets/metering/stategrid_single/legacy_compat"
NAME = "legacy_energy"
SIZE = 172


class CompatError(Exception):
    pass


def header_golden(header: Path) -> bytes:
    text = header.read_text(encoding="utf-8")
    match = re.search(
        rf"nd_persist_{re.escape(NAME)}_golden\[{SIZE}\]\s*=\s*\{{(.*?)\}};",
        text, re.S)
    if match is None:
        raise CompatError(f"{header}: no {NAME} golden array")
    values = re.findall(r"0x([0-9A-Fa-f]{2})", match.group(1))
    data = bytes(int(value, 16) for value in values)
    if len(data) != SIZE:
        raise CompatError(
            f"{header}: {NAME} golden is {len(data)} B, expected {SIZE} B")
    return data


def verify(header: Path, corpus: Path) -> int:
    expected = header_golden(header)
    path = corpus / f"{NAME}.bin"
    if not path.is_file():
        raise CompatError(f"{path}: missing legacy corpus")
    data = path.read_bytes()
    if len(data) != SIZE:
        raise CompatError(f"{path}: {len(data)} B, expected {SIZE} B")
    if data != expected:
        offset = next(i for i, (a, b) in enumerate(zip(data, expected))
                      if a != b)
        raise CompatError(f"{path}: differs from header at byte {offset}")
    print(f"legacy_compat: {NAME} {SIZE} B OK")
    return 0


def self_check() -> int:
    expected = header_golden(HEADER)
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        corpus = root / "corpus"
        corpus.mkdir()
        header = root / "layout.h"
        header.write_text(HEADER.read_text(encoding="utf-8"), encoding="utf-8")
        good = corpus / f"{NAME}.bin"
        good.write_bytes(expected)
        verify(header, corpus)
        bad = bytearray(expected)
        bad[0] ^= 0xFF
        for label, data in (("wrong byte", bytes(bad)),
                            ("short file", expected[:-1])):
            good.write_bytes(data)
            try:
                verify(header, corpus)
            except CompatError:
                print(f"legacy_compat self-check: {label} rejected")
            else:
                raise CompatError(f"self-check: {label} accepted")
        good.unlink()
        try:
            verify(header, corpus)
        except CompatError:
            print("legacy_compat self-check: missing corpus rejected")
        else:
            raise CompatError("self-check: missing corpus accepted")
        good.write_bytes(expected)
        text = HEADER.read_text(encoding="utf-8")
        marker = f"nd_persist_{NAME}_golden[{SIZE}]"
        start = text.index(marker)
        end = text.index("};", start)
        body = text[start:end]
        first = re.search(r"0x[0-9A-Fa-f]{2}", body).group(0)
        swapped = "0x%02x" % (int(first, 16) ^ 0xFF)
        header.write_text(text[:start] + body.replace(first, swapped, 1)
                          + text[end:], encoding="utf-8")
        try:
            verify(header, corpus)
        except CompatError:
            print("legacy_compat self-check: header drift rejected")
        else:
            raise CompatError("self-check: header drift accepted")
    print("legacy_compat self-check: OK")
    return 0


def main() -> int:
    try:
        self_check()
        return verify(HEADER, CORPUS)
    except CompatError as error:
        print(f"legacy_compat: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
