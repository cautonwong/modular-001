#!/usr/bin/env python3
"""The single top-level Renode entry point.

Each suite dispatches to its implementation under tools/checks/ and forwards
the remaining arguments. A missing renode/dotnet runtime prints an explicit
SKIP and exits 2, or 1 under --strict, so a skipped suite is never green.
"""
from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CHECKS = ROOT / "tools" / "checks"
SUITES = {
    "smoke": ("check_renode_smoke.py",
              "STM32U5/v85xxp general smoke (LPTIM monotonic, WDT kick)"),
    "dualcore": ("check_renode_dualcore.py",
                 "MCXN947 dual-core AMP mailbox and watchdog smoke"),
    "npu": ("check_renode_npu.py", "MCXN947 NPU smoke"),
    "modules": ("check_renode_modules.py",
                "Profile S fixed-address jump and Profile M MPU isolation"),
}


def missing_tools() -> list[str]:
    missing = []
    renode = os.environ.get("RENODE") or shutil.which("renode")
    if renode is None or not os.path.exists(renode):
        missing.append("renode")
    if shutil.which("dotnet") is None and shutil.which("mono") is None:
        missing.append("dotnet/mono")
    return missing


def main() -> int:
    # Static address parity is the one Renode-adjacent check that does not
    # need the emulator: dispatch it before the tool probe so a container
    # without renode can still prove the profiles match the real ELFs.
    if "--check-elf-map" in sys.argv:
        forwarded = [arg for arg in sys.argv[1:] if arg != "--check-elf-map"]
        script = CHECKS / "check_renode_parity.py"
        return subprocess.run([sys.executable, str(script), *forwarded],
                              cwd=ROOT).returncode

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--list", action="store_true",
                        help="list the suites and exit")
    parser.add_argument("--strict", action="store_true",
                        help="turn a SKIP or a skipped suite into exit 1")
    parser.add_argument("--check-elf-map", action="store_true",
                        help="run the static ELF-vs-.repl parity gate")
    parser.add_argument("suite", nargs="?", choices=sorted(SUITES))
    parser.add_argument("rest", nargs=argparse.REMAINDER,
                        help="arguments forwarded to the suite script")
    args = parser.parse_args()

    if args.list:
        for name in sorted(SUITES):
            script, description = SUITES[name]
            print(f"{name}: {description} (tools/checks/{script})")
        return 0
    if args.suite is None:
        parser.error("choose a suite or --list")

    forwarded = list(args.rest)
    if args.strict:
        forwarded.insert(0, "--strict")
    missing = missing_tools()
    if missing:
        print("SKIP (tool missing: " + ", ".join(missing) + ")")
        return 1 if args.strict or "--strict" in forwarded else 2

    script = CHECKS / SUITES[args.suite][0]
    result = subprocess.run([sys.executable, str(script), *forwarded],
                            cwd=ROOT)
    return result.returncode


if __name__ == "__main__":
    sys.exit(main())
