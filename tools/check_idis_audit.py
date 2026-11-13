#!/usr/bin/env python3
"""Run the IDIS host audit and enforce its known failure budget.

The audit table still contains the four invalid OBIS entries from the source
PDF.  Every other GET must succeed, the only method failures must be the four
invalid OBIS plus the three crypto methods that need a real crypto port, and
every script must execute.
"""
import os
import re
import shutil
import subprocess
import sys


def main():
    if len(sys.argv) != 2:
        print("usage: check_idis_audit.py <idis_host_runner>")
        return 2
    runner = sys.argv[1]
    work = os.path.join(os.path.dirname(runner), "audit")
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(work)
    output = subprocess.check_output(
        [runner, "--backup-files", work, "--audit"], text=True)
    values = {}
    for line in output.splitlines():
        match = re.match(r"([A-Z]+) SUMMARY (.*)", line)
        if match:
            for item in match.group(2).split():
                key, _, value = item.partition("=")
                values[f"{match.group(1)}.{key}"] = int(value)
    expected = {
        "AUDIT.fail": 20,
        "METHOD.other": 7,
        "SCRIPT.fail": 0,
    }
    missing = [key for key in expected if key not in values]
    if missing:
        print("missing audit summary: " + ", ".join(missing))
        return 1
    failed = [key for key, value in expected.items() if values[key] != value]
    if failed:
        for key in failed:
            print(f"{key}: expected {expected[key]}, got {values[key]}")
        return 1
    print("audit budget ok: "
          f"attributes {values['AUDIT.ok']}/{values['AUDIT.total']}, "
          f"methods {values['METHOD.ok']}/{values['METHOD.total']}, "
          f"scripts {values['SCRIPT.ok']}/{values['SCRIPT.total']}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
