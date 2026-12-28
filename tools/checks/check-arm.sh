#!/usr/bin/env bash
# Compile domain and components for Cortex-M0 to keep them free of host libc.
set -uo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
jobs="$(nproc 2>/dev/null || echo 1)"
status=0
if ! python3 - "$root" "$jobs" <<'PY'
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess
import sys

root = Path(sys.argv[1])
workers = max(1, int(sys.argv[2]))
flags = [
    "-std=c11", "-mcpu=cortex-m0", "-mthumb", "-ffreestanding",
    "-Wall", "-Wextra", "-Werror", "-Wmissing-prototypes", "-Wshadow",
    "-Wundef", "-Wstrict-prototypes",
    f"-I{root}",
    f"-I{root}/components/profiles/idis_pack3/cosem/generated",
    f"-I{root}/components/profiles/stategrid_single/object/generated/meta",
    f"-I-I{root}/components/protocol/dl645",
    f"-I{root}/components/protocol/dl698",
]

sources = sorted(
    path for base in (root / "domains", root / "components")
    for path in base.rglob("*.c") if path.is_file())
headers = sorted(
    path for base in (root / "domains", root / "components")
    for path in base.rglob("*.h") if path.is_file())
tasks = []
for source in sources:
    tasks.append(("c", source, ["arm-none-eabi-gcc", *flags, "-c",
                                str(source), "-o", "/dev/null"], None))
for header in headers:
    tasks.append(("h", header, ["arm-none-eabi-gcc", *flags, "-x", "c",
                                "-fsyntax-only", "-"],
                  f'#include "{header}"\n'.encode()))
for source in sources:
    tasks.append(("lto", source, ["arm-none-eabi-gcc", *flags, "-flto", "-c",
                                  str(source), "-o", "/dev/null"], None))


def run(task):
    kind, path, command, data = task
    result = subprocess.run(command, input=data, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT)
    return kind, path, result.returncode, result.stdout.decode(errors="replace")


failed = False
with ThreadPoolExecutor(max_workers=workers) as pool:
    for kind, path, code, output in pool.map(run, tasks):
        if code:
            failed = True
            print(f"FAIL {kind} {path}", file=sys.stderr)
            if output:
                print(output, end="", file=sys.stderr)
sys.exit(1 if failed else 0)
PY
then
    status=1
fi
echo "domain and components compile strictly for Cortex-M0 (plain and LTO)"
exit "$status"
