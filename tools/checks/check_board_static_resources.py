#!/usr/bin/env python3
"""Static board pin/bus/DMA resource conflict checker for board_resources.h."""
from __future__ import annotations

import argparse
import re
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
COMMENTS = re.compile(r"/\*.*?\*/|//[^\n]*", re.DOTALL)
DEFINE = re.compile(r"^\s*#\s*define\s+([A-Za-z_]\w*)\s+(.+?)\s*$")
NUMS = re.compile(r"0[xX][0-9A-Fa-f]+|\d+")
ASSIGN = re.compile(r"([A-Za-z_]\w*)\s*=\s*(0[xX][0-9A-Fa-f]+|\d+)")


def _ints(value: str) -> list[int]:
    return [int(item, 0) for item in NUMS.findall(value)]


def _label(name: str) -> str:
    return re.sub(r"_(DMA|TX|RX|CH|CHANNEL|REQ|PORT|PIN)\b.*$", "", name,
                  flags=re.IGNORECASE) or name


def parse_text(relative: str, text: str) -> list[str]:
    errors: list[str] = []
    cleaned = COMMENTS.sub(lambda m: "\n" * m.group(0).count("\n"), text)
    macros: list[tuple[str, str]] = []
    for line in cleaned.splitlines():
        match = DEFINE.match(line)
        if match:
            macros.append((match.group(1), match.group(2)))
    dma_channels: dict[int, set[str]] = {}

    def claim_channel(channel: int, owner: str) -> None:
        dma_channels.setdefault(channel, set()).add(owner)
        if len(dma_channels[channel]) > 1:
            errors.append(
                f"{relative}: DMA channel {channel} conflict between "
                + ", ".join(sorted(dma_channels[channel])))

    ports: dict[str, int] = {}
    pins: dict[tuple[int, int], set[str]] = {}
    for name, value in macros:
        upper = name.upper()
        if upper.endswith("_PORT"):
            values = _ints(value)
            if len(values) == 1:
                ports[name[:-5]] = values[0]
    for name, value in macros:
        upper = name.upper()
        if "DMA" in upper and "PIN" not in upper:
            values = _ints(value)
            if len(values) == 1:
                claim_channel(values[0], _label(name))
        if upper.endswith("_PIN"):
            values = _ints(value)
            base = name[:-4]
            if len(values) >= 2:
                port, pin = values[0], values[1]
            elif len(values) == 1 and base in ports:
                port, pin = ports[base], values[0]
            else:
                continue
            owner = _label(base)
            key = (port, pin)
            pins.setdefault(key, set()).add(owner)
            if len(pins[key]) > 1:
                errors.append(
                    f"{relative}: pin (port={port}, pin={pin}) conflict between "
                    + ", ".join(sorted(pins[key])))

    # Structured resource tables: { ..., dma_tx, dma_rx, ... } rows.
    for index, match in enumerate(re.finditer(r"\{([^{}]*)\}", cleaned), 1):
        block = match.group(1)
        assignments = {key: int(value, 0)
                       for key, value in ASSIGN.findall(block)}
        if assignments:
            dma_tx = assignments.get("dma_tx", 0)
            dma_rx = assignments.get("dma_rx", 0)
        else:
            values = _ints(block)
            if len(values) < 3:
                continue
            dma_tx, dma_rx = values[1], values[2]
        if dma_tx == 0 and dma_rx == 0:
            continue
        row_owner = f"resource_row_{index}"
        if dma_tx:
            claim_channel(dma_tx, row_owner + "_tx")
        if dma_rx:
            claim_channel(dma_rx, row_owner + "_rx")
    return errors


def scan(root: Path) -> tuple[list[str], int]:
    root = Path(root).resolve()
    paths = sorted(set(
        list(root.glob("targets/*/*/board/board_resources.h"))
        + list(root.glob("examples/*/board/board_resources.h"))))
    errors: list[str] = []
    for path in paths:
        relative = path.relative_to(root).as_posix()
        errors.extend(parse_text(
            relative, path.read_text(encoding="utf-8", errors="replace")))
    return errors, len(paths)


def _write(path: Path, text: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def self_check() -> list[str]:
    failures: list[str] = []
    clean = (
        "#define BOARD_UART_TX_DMA 1\n"
        "#define BOARD_SPI_RX_DMA 2\n"
        "#define BOARD_UART_TX_PIN (0, 1)\n"
        "#define BOARD_IIC_SCL_PIN (0, 2)\n"
        "static const board_resource_t table[] = { { 0u, 0u, 0u, 0u } };\n"
    )
    if parse_text("clean.h", clean):
        failures.append("clean board_resources fixture rejected")
    dma_bad = (
        "#define BOARD_UART_TX_DMA 3\n"
        "#define BOARD_SPI_RX_DMA 3\n"
    )
    if not any("DMA" in error for error in parse_text("dma.h", dma_bad)):
        failures.append("duplicate DMA channel fixture was accepted")
    pin_bad = (
        "#define BOARD_UART_TX_PIN (2, 5)\n"
        "#define BOARD_SPI_SCK_PIN (2, 5)\n"
    )
    if not any("pin" in error for error in parse_text("pin.h", pin_bad)):
        failures.append("duplicate pin fixture was accepted")
    row_bad = (
        "static const board_resource_t r[] = {\n"
        "  { 0u, 2u, 3u, 0x100u },\n"
        "  { 1u, 2u, 4u, 0x200u }\n"
        "};\n"
    )
    if not any("DMA" in error for error in parse_text("rows.h", row_bad)):
        failures.append("duplicate table DMA row fixture was accepted")
    return failures


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    args = parser.parse_args()
    failures = self_check()
    if failures:
        for failure in failures:
            print(f"board-resources self-check: {failure}", file=sys.stderr)
        return 1
    print("board-resources self-check ok: clean pass; duplicate DMA channel, "
          "duplicate pin and duplicate table row fixtures reject")
    errors, count = scan(args.root.resolve())
    for error in errors:
        print(error, file=sys.stderr)
    if errors:
        return 1
    print(f"board static resources ok ({count} board_resources.h files scanned, "
          "0 pin/bus/DMA conflicts)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
