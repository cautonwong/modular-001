#!/usr/bin/env bash
# Contract-compile the Profile M RTOS module loader glue against native-API
# stubs, and prove the ThreadX Modules PIC/PID build flags are accepted.
#
# The real ThreadX/Zephyr/RT-Thread kernels are external checkouts that this
# container does not have. This is syntax/type contract evidence, not a live
# module run; hardware and Renode remain pending. A missing ARM toolchain or
# readelf is an explicit SKIP (exit 2), never a pass.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
CC="${CC:-arm-none-eabi-gcc}"
READELF="${READELF:-}"
if [ -z "$READELF" ]; then
    if command -v arm-none-eabi-readelf >/dev/null 2>&1; then
        READELF="arm-none-eabi-readelf"
    else
        READELF="readelf"
    fi
fi

if ! command -v "$CC" >/dev/null 2>&1; then
    echo "SKIP (tool missing: $CC)"
    exit 2
fi
if ! command -v "$READELF" >/dev/null 2>&1; then
    echo "SKIP (tool missing: $READELF)"
    exit 2
fi

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

FLAGS=(-std=c11 -mcpu=cortex-m33 -mthumb -ffreestanding -fsyntax-only
       -Wall -Wextra -Werror -Wmissing-prototypes -Wstrict-prototypes
       -Wconversion -Wsign-conversion)

compile_contract() {
    local rtos="$1"
    echo "contract: tests/unit/rtos/$rtos/module_loader.c"
    "$CC" "${FLAGS[@]}" \
        -I "$ROOT/tests/contract/$rtos" \
        -I "$ROOT/tests/unit/rtos/$rtos" \
        "$ROOT/tests/unit/rtos/$rtos/module_loader.c"
}

compile_contract threadx
compile_contract zephyr
compile_contract rtthread

# ThreadX Modules compile their module image PIC/PID with a single r9 base.
# The sample references an extern table so the relocatable object must carry a
# PIC relocation; a GOT-free absolute reference would mean the flag was lost.
"$CC" -std=c11 -mcpu=cortex-m33 -mthumb -ffreestanding -Os \
    -fPIC -msingle-pic-base -mpic-register=r9 \
    -c "$ROOT/tests/contract/threadx/sample_module.c" \
    -o "$WORK/sample_module.o"
"$READELF" -h "$WORK/sample_module.o" >"$WORK/header.log"
grep -F "Type:" "$WORK/header.log" | grep -F "REL" >/dev/null || {
    echo "contract: ThreadX module object is not relocatable" >&2
    exit 1
}
"$READELF" -r "$WORK/sample_module.o" >"$WORK/relocs.log"
grep -E 'R_ARM_(GOT|REL)' "$WORK/relocs.log" >/dev/null || {
    echo "contract: ThreadX module object has no PIC relocation" >&2
    exit 1
}
echo "contract: ThreadX PIC/PID object ok"

echo "module contracts ok (3 RTOS glue packages, PIC/PID object)"
