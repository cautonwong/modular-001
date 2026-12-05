#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
BUILD="${1:-/tmp/idis-prep-build}"
FW_BUILD="${2:-${BUILD}-firmware}"

cd "$ROOT"

echo "== host =="
cmake -S tests -B "$BUILD" -G Ninja
cmake --build "$BUILD"
ctest --test-dir "$BUILD" --output-on-failure
for acceptance in targets/metering/idis_single/tests/acceptance/*.sh; do
    bash "$acceptance" "$BUILD/idis_host_runner"
done
python3 tools/checks/check_idis_audit.py "$BUILD/idis_host_runner"
python3 tools/checks/check_idis_ids.py
python3 tools/checks/check_components.py
python3 tools/checks/check_domain_contracts.py
python3 tools/checks/check_rtos_targets.py
./tools/checks/check-layers.sh

echo "== firmware: one target, four images =="
FREERTOS_KERNEL_DIR="${FREERTOS_KERNEL_DIR:-$ROOT/infra/third_party/freertos/FreeRTOS-KernelV11.3.3}"
for variant in "baremetal poll" "baremetal irq" "freertos poll" "freertos irq"; do
    set -- $variant
    runtime=$1
    transport=$2
    image_build="${FW_BUILD}-${runtime}-${transport}"
    cmake -S targets/metering/idis_single/build -B "$image_build" -G Ninja \
        -DCMAKE_TOOLCHAIN_FILE="$ROOT/cmake/toolchains/arm-none-eabi.cmake" \
        -DFREERTOS_KERNEL_DIR="$FREERTOS_KERNEL_DIR" \
        -DAPP_RUNTIME="$runtime" -DND_BOARD_TRANSPORT="$transport"
    cmake --build "$image_build"
    python3 tools/checks/check_idis_firmware.py "$image_build/idis_${runtime}_${transport}.elf"
done
