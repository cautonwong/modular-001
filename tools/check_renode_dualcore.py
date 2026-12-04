#!/usr/bin/env python3
"""Renode smoke for the W3-02 dual-core AMP images.

The script loads both core ELFs into a two-core machine and expects the
shared mailbox round-trip plus independent watchdog/power-down status. Renode
needs `dotnet`; this container has neither, and the MCXN947 two-core platform
model is not in the tree (the W3-01 SoC README records that Renode has no
MCXN947 model here). Missing tooling or model is an explicit SKIP, never a
pass: exit 2 for a normal run and exit 1 under --strict.

The loader path is kept so the smoke can be enabled by adding
`tests/platform/renode/mcxn947_dualcore.repl` and the matching `.resc.in`
without changing the command line.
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
REPL = ROOT / "tests/platform/renode/mcxn947_dualcore.repl"
RESC = ROOT / "tests/platform/renode/mcxn947_dualcore.resc.in"
STATUS = re.compile(r"HFP_DUALCORE_STATUS=(\d+)")


def missing_output(args: argparse.Namespace) -> list[str]:
    missing = []
    for name in ("elf0", "elf1"):
        path = Path(getattr(args, name))
        if not path.is_file():
            missing.append(f"{name} {path}")
    return missing


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--elf0", required=True)
    parser.add_argument("--elf1", required=True)
    parser.add_argument("--strict", action="store_true")
    parser.add_argument("--timeout", type=int, default=180)
    args = parser.parse_args()

    absent = missing_output(args)
    if absent:
        print("FAIL missing image: " + ", ".join(absent))
        return 1

    renode = os.environ.get("RENODE") or shutil.which("renode")
    missing = []
    if renode is None or not os.path.exists(renode):
        missing.append("renode")
    if shutil.which("dotnet") is None:
        missing.append("dotnet")
    if not REPL.is_file() or not RESC.is_file():
        missing.append("MCXN947 dual-core Renode model")
    if missing:
        print("SKIP (tool or model missing: " + ", ".join(missing) + ")")
        return 1 if args.strict else 2

    with tempfile.TemporaryDirectory(prefix="hfp-dualcore-renode-") as temporary:
        script = Path(temporary) / "dualcore.resc"
        script.write_text(
            RESC.read_text(encoding="utf-8")
            .replace("{{REPL}}", str(REPL))
            .replace("{{ELF0}}", str(Path(args.elf0).resolve()))
            .replace("{{ELF1}}", str(Path(args.elf1).resolve())),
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
    status = STATUS.search(output)
    if result.returncode != 0 or status is None:
        print(f"FAIL renode exit {result.returncode}, status {status}")
        print(output[-2000:])
        return 1
    if int(status.group(1)) & 3 != 3:
        print(f"FAIL dual-core status {status.group(1)}: "
              "mailbox and watchdog bits not both set")
        return 1
    print(f"ok renode dual-core smoke status={status.group(1)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
