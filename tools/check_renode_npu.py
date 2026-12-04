#!/usr/bin/env python3
"""Renode smoke for the W3-03 edge-AI image.

The smoke needs three things: the Core 0 ELF, the signed model asset and a
Renode platform model with an NPU peripheral. This container has no Renode,
no dotnet and no MCXN947 NPU model, so a missing tool or model is an explicit
SKIP: exit 2 normally and exit 1 under --strict. A missing ELF is a failure,
not a skip. The command line stays usable once the model lands in
tests/platform/renode/.
"""
from __future__ import annotations

import argparse
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REPL = ROOT / "tests/platform/renode/mcxn947_npu.repl"
RESC = ROOT / "tests/platform/renode/mcxn947_npu.resc.in"
STATUS = re.compile(r"HFP_NPU_STATUS=(\d+)")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--elf0", required=True)
    parser.add_argument("--model", required=True)
    parser.add_argument("--strict", action="store_true")
    parser.add_argument("--timeout", type=int, default=180)
    args = parser.parse_args()

    elf = Path(args.elf0)
    model = Path(args.model)
    if not elf.is_file():
        print(f"FAIL missing image: {elf}")
        return 1

    missing = []
    if not model.is_file():
        missing.append(f"model {model}")
    renode = os.environ.get("RENODE") or shutil.which("renode")
    if renode is None or not os.path.exists(renode):
        missing.append("renode")
    if shutil.which("dotnet") is None:
        missing.append("dotnet")
    if not REPL.is_file() or not RESC.is_file():
        missing.append("MCXN947 NPU Renode model")
    if missing:
        print("SKIP (tool or model missing: " + ", ".join(missing) + ")")
        return 1 if args.strict else 2

    with open(RESC, encoding="utf-8") as handle:
        script_text = handle.read()
    script_text = (script_text
                   .replace("{{REPL}}", str(REPL))
                   .replace("{{ELF0}}", str(elf.resolve()))
                   .replace("{{MODEL}}", str(model.resolve())))
    script = ROOT / "build" / "renode-npu.resc"
    script.parent.mkdir(parents=True, exist_ok=True)
    script.write_text(script_text, encoding="utf-8")
    try:
        result = subprocess.run(
            [renode, "--disable-gui", "--console", "--script", str(script)],
            capture_output=True, text=True, timeout=args.timeout, cwd=ROOT)
    except subprocess.TimeoutExpired:
        print(f"FAIL renode timeout after {args.timeout}s")
        return 1
    output = result.stdout + result.stderr
    status = STATUS.search(output)
    if result.returncode != 0 or status is None:
        print(f"FAIL renode exit {result.returncode}, status {status}")
        print(output[-2000:])
        return 1
    print(f"ok renode NPU smoke status={status.group(1)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
