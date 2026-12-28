#!/usr/bin/env python3
"""Process-external flash/RTT routing; no GPL code is linked into the repo."""
from __future__ import annotations

import os
import shutil
from pathlib import Path

try:
    import tomllib
except ModuleNotFoundError:  # Python 3.10
    import tomli as tomllib

ROOT = Path(__file__).resolve().parents[2]


class FlasherError(Exception):
    pass


def _target_manifest(root: Path, spec: str) -> tuple[Path, str]:
    parts = spec.split("/")
    if len(parts) != 2 or not all(parts):
        raise FlasherError(f"target must be <line>/<product>: {spec!r}")
    manifest = root / "targets" / parts[0] / parts[1] / "product.toml"
    if not manifest.is_file():
        raise FlasherError(f"target not found: targets/{parts[0]}/{parts[1]}/product.toml")
    return manifest, f"{parts[0]}/{parts[1]}"


def _soc(root: Path, spec: str) -> tuple[str, str]:
    manifest, target = _target_manifest(root, spec)
    try:
        with open(manifest, "rb") as handle:
            data = tomllib.load(handle)
    except Exception as error:  # noqa: BLE001
        raise FlasherError(f"{manifest}: cannot parse product.toml: {error}") from error
    soc = data.get("platform", {}).get("soc")
    if not isinstance(soc, str) or not soc:
        raise FlasherError(f"{manifest}: missing platform.soc")
    return target, soc


def _chip(soc: str) -> str:
    return soc.split("/", 1)[-1]


def _default_tool(soc: str) -> str:
    vendor = soc.split("/", 1)[0]
    if vendor in ("v85xxp", "st", "nxp"):
        return "probe-rs"
    if vendor == "renergy":
        return "openocd"
    if vendor == "esp":
        return "esptool"
    return "probe-rs"


def _default_elf(target: str) -> str:
    line, product = target.split("/", 1)
    return f"build/{line}/{product}/{product}.elf"


def _command(tool: str, soc: str, elf: str, rtt: bool) -> list[str]:
    chip = _chip(soc)
    if rtt:
        if tool == "openocd":
            return [
                "openocd", "-f", "interface/cmsis-dap.cfg",
                "-f", f"target/{chip}.cfg",
                "-c", "rtt setup 0x20000000 0x2000 \"SEGGER RTT\"; "
                      "rtt start; rtt server start 19021 0",
            ]
        return ["probe-rs", "rtt", "--chip", chip]
    if tool == "probe-rs":
        return ["probe-rs", "download", "--chip", chip, elf]
    if tool == "openocd":
        return [
            "openocd", "-f", "interface/cmsis-dap.cfg",
            "-f", f"target/{chip}.cfg",
            "-c", f"program {elf} verify reset exit",
        ]
    if tool == "esptool":
        return ["esptool.py", "--chip", chip, "write_flash", "0x0", elf]
    if tool == "uf2":
        mount = os.environ.get("UF2_MOUNT", "/media/UF2")
        return ["cp", elf, f"{mount}/firmware.uf2"]
    raise FlasherError(f"unknown tool: {tool}")


def _install_hint(tool: str) -> str:
    hints = {
        "probe-rs": "install probe-rs (cargo install probe-rs-tools or release binary) and put it on PATH",
        "openocd": "install OpenOCD from your distribution and put openocd on PATH",
        "esptool": "install esptool (pip install esptool) and put esptool.py on PATH",
        "uf2": "set UF2_MOUNT to the mounted UF2 bootloader volume and keep cp on PATH",
    }
    return hints.get(tool, f"install {tool} and put it on PATH")


def _tool_available(tool: str) -> bool:
    if tool == "uf2":
        mount = os.environ.get("UF2_MOUNT", "/media/UF2")
        return shutil.which("cp") is not None and Path(mount).is_dir()
    executable = {"probe-rs": "probe-rs", "openocd": "openocd",
                  "esptool": "esptool.py"}.get(tool, tool)
    return shutil.which(executable) is not None


def plan(root: Path, spec: str, elf: str | None = None, tool: str = "auto",
         rtt: bool = False) -> dict:
    root = Path(root).resolve()
    target, soc = _soc(root, spec)
    chosen = _default_tool(soc) if tool == "auto" else tool
    if chosen not in ("probe-rs", "openocd", "esptool", "uf2"):
        raise FlasherError(f"unknown tool {tool!r}; expected auto|probe-rs|openocd|esptool|uf2")
    elf_path = elf or _default_elf(target)
    command = _command(chosen, soc, elf_path, rtt)
    available = _tool_available(chosen)
    result = {
        "target": target,
        "soc": soc,
        "tool": chosen,
        "command": command,
        "elf": elf_path,
        "elf_exists": Path(elf_path).is_file() or (root / elf_path).is_file(),
        "available": available,
        "install_hint": None if available else _install_hint(chosen),
    }
    return result
