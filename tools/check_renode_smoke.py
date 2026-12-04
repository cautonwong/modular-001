#!/usr/bin/env python3
"""Run the Renode smoke for the STM32U5 matrix ELF.

Renode is not installed in every container (and needs `dotnet`). Missing
tooling is reported as SKIP, never as a pass: `--strict` turns the same case
into a failure. When Renode is present the .resc contract model drives the
LPTIM counter and accepts the IWDG feed; status bits 0 and 1 must both set.
"""
from __future__ import annotations

import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RESC = ROOT / "tests/platform/renode/stm32u5_smoke.resc.in"
REPL = ROOT / "tests/platform/renode/stm32u5_smoke.repl"
STATUS = re.compile(r"HFP_SMOKE_STATUS=(\d+)")


def parse_status(output: str) -> int | None:
    match = STATUS.search(output)
    return int(match.group(1)) if match else None


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--elf", required=True)
    parser.add_argument("--strict", action="store_true")
    parser.add_argument("--timeout", type=int, default=120)
    args = parser.parse_args()

    renode = os.environ.get("RENODE") or shutil.which("renode")
    missing = []
    if renode is None or not os.path.exists(renode):
        missing.append("renode")
    if shutil.which("dotnet") is None:
        missing.append("dotnet")
    if not RESC.is_file() or not REPL.is_file():
        missing.append("renode model files")
    if missing:
        print("SKIP (tool missing: " + ", ".join(missing) + ")")
        return 1 if args.strict else 2

    with tempfile.TemporaryDirectory(prefix="hfp-renode-") as temporary:
        script = Path(temporary) / "smoke.resc"
        script.write_text(
            RESC.read_text(encoding="utf-8")
            .replace("{{REPL}}", str(REPL))
            .replace("{{ELF}}", str(Path(args.elf).resolve())),
            encoding="utf-8")
        command = [renode, "--disable-gui", "--console", "--script",
                   str(script)]
        try:
            result = subprocess.run(command, capture_output=True, text=True,
                                    timeout=args.timeout, cwd=ROOT)
        except subprocess.TimeoutExpired:
            print(f"FAIL renode timeout after {args.timeout}s")
            return 1
    output = result.stdout + result.stderr
    status = parse_status(output)
    if result.returncode != 0 or status is None:
        print(f"FAIL renode exit {result.returncode}, status {status}")
        print(output[-2000:])
        return 1
    # Self-check: a status without both bits must be rejected.
    if parse_status("HFP_SMOKE_STATUS=3") != 3 or parse_status("no status"):
        print("FAIL status parser self-check")
        return 1
    if status & 3 != 3:
        print(f"FAIL smoke status {status}: LPTIM/WDT bits not both set")
        return 1
    print(f"ok renode smoke status={status} (LPTIM monotonic, WDT kick)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
