#!/usr/bin/env bash
# Repository-level verification: stategrid checks plus IDIS host and firmware.
set -euo pipefail

root="$(cd "$(dirname "$0")" && pwd)"
kernel="${FREERTOS_KERNEL_DIR:-${root}/infra/third_party/freertos/FreeRTOS-KernelV11.3.3}"

"${root}/tools/ci.sh"

if [ ! -f "${kernel}/tasks.c" ]; then
    echo "FreeRTOS kernel not found at ${kernel}" >&2
    echo "set FREERTOS_KERNEL_DIR to a FreeRTOS 11.3.3 checkout" >&2
    exit 1
fi

FREERTOS_KERNEL_DIR="${kernel}" \
    "${root}/tools/check-idis-prep.sh" \
    "${root}/build/idis-host" "${root}/build/idis-firmware"
