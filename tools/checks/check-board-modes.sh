#!/usr/bin/env bash
# Compile each product board for Cortex-M0 in every implemented transport
# mode. Combinations that have no implementation are skipped and named.
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
cc="${CC:-arm-none-eabi-gcc}"

if ! command -v "$cc" >/dev/null 2>&1; then
    echo "skip: $cc not found; board mode matrix not compiled"
    exit 0
fi

soc="$root/infra/soc/v85xxp/v8500"
freertos="${FREERTOS_KERNEL_DIR:-$root/infra/third_party/freertos/FreeRTOS-KernelV11.3.3}"

common_includes=(
    -I "$root"
    -I "$root/infra/kernel"
    -I "$root/components/protocol/dl698"
    -I "$soc"
    -I "$soc/vendor"
    -I "$soc/vendor/Lib_Driver/inc"
    -I "$root/infra/third_party/arm/cmsis"
)

flags=(-std=gnu11 -mcpu=cortex-m0 -mthumb -ffreestanding -Os -g
       -ffunction-sections -fdata-sections
       -Werror=incompatible-pointer-types
       -Wno-error=implicit-function-declaration)

workers="$(nproc 2>/dev/null || echo 1)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
status=0

board_sources() {
    local board="$1"
    if [ -f "$board/CMakeLists.txt" ]; then
        sed -n '/set(BOARD_SOURCES/,/)/p' "$board/CMakeLists.txt" \
            | tr ' ()' '\n\n\n' | grep '\.c$' | sed "s|^|$board/|"
    else
        find "$board" -maxdepth 1 -name '*.c' | sort
    fi
}

compile_mode() {
    local board="$1"
    local name="$2"
    local extra="$3"
    local defines="$4"
    local mode_status=0
    local source

    # shellcheck disable=SC2206
    local include_args=(${extra})
    echo "== $(basename "$(dirname "$board")")/$name: $defines"
    while IFS= read -r source; do
        if ! "$cc" "${flags[@]}" "${common_includes[@]}" \
             -I "$board" -I "$(dirname "$board")" -I "$(dirname "$board")/app" \
             "${include_args[@]}" ${defines} -c "$source" -o /dev/null; then
            echo "FAIL $name $source"
            mode_status=1
        fi
    done < <(board_sources "$board")
    if [ "$mode_status" -eq 0 ]; then
        echo "ok $name"
    fi
    return "$mode_status"
}

run_board() {
    local board="$1"
    local freertos_extra=""
    local base_defines=""
    local target_dir
    target_dir="$(dirname "$board")"

    if [ -f "$target_dir/app/entry_freertos.c" ]; then
        if [ ! -f "$freertos/tasks.c" ]; then
            echo "skip: $(basename "$target_dir") needs a FreeRTOS kernel checkout"
            return 0
        fi
        freertos_extra="-I $freertos/include -I $freertos/portable/GCC/ARM_CM0 -I $target_dir/app"
        base_defines="-DND_BOARD_USE_FREERTOS=1"
    fi
    if [ ! -d "$target_dir" ]; then
        echo "FAIL: missing $target_dir"
        return 1
    fi

    local names=(POLL UART-IRQ SPI-DMA IRQ-DMA IIC-STUB)
    local extras=("$freertos_extra" "$freertos_extra" "$freertos_extra" "$freertos_extra" "$freertos_extra")
    local defines=(
        "$base_defines -DND_BOARD_UART_MODE=0 -DND_BOARD_SPI_MODE=0 -DND_BOARD_IIC_MODE=0"
        "$base_defines -DND_BOARD_UART_MODE=1 -DND_BOARD_SPI_MODE=0 -DND_BOARD_IIC_MODE=0"
        "$base_defines -DND_BOARD_UART_MODE=0 -DND_BOARD_SPI_MODE=2 -DND_BOARD_IIC_MODE=0"
        "$base_defines -DND_BOARD_UART_MODE=1 -DND_BOARD_SPI_MODE=2 -DND_BOARD_IIC_MODE=0"
        "$base_defines -DND_BOARD_UART_MODE=0 -DND_BOARD_SPI_MODE=0 -DND_BOARD_IIC_MODE=2"
    )
    local prefix="$work/$(basename "$target_dir")"
    mkdir -p "$prefix"
    local i log rc
    for i in "${!names[@]}"; do
        while [ "$(jobs -rp | wc -l)" -ge "$workers" ]; do
            wait -n || true
        done
        log="$prefix/$i.log"
        rc="$prefix/$i.rc"
        (
            rcval=0
            compile_mode "$board" "${names[$i]}" "${extras[$i]}" "${defines[$i]}" || rcval=$?
            echo "$rcval" >"$rc"
        ) >"$log" 2>&1 &
    done
    wait

    local board_status=0
    for i in "${!names[@]}"; do
        cat "$prefix/$i.log"
        if [ "$(cat "$prefix/$i.rc" 2>/dev/null || echo 1)" -ne 0 ]; then
            board_status=1
        fi
    done
    return "$board_status"
}

if ! run_board "$root/targets/metering/stategrid_single/board"; then
    status=1
fi
if ! run_board "$root/targets/metering/idis_single/board"; then
    status=1
fi

echo "skip: UART-DMA (RN8209 byte protocol has no buffer API)"
echo "skip: SPI-IRQ (no byte-interrupt transport; ESAM uses DMA, flash stays bit-bang)"
echo "skip: IIC-IRQ (compiles the stub path, not a transport)"
echo "skip: IIC-DMA (same stub path, not a transport)"

exit "$status"
