#!/usr/bin/env bash
# Compile domain and application for Cortex-M0 to keep them free of host libc.
# Domain stays strict. Legacy adapters suppress only selected legacy warnings.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
flags=(-std=c11 -mcpu=cortex-m0 -mthumb -ffreestanding -Wall -Wextra -Werror -I"$root" -I"$root/nidavellir/include")
adapter_flags=("${flags[@]}" -Wno-unused-parameter -Wno-unused-variable -Wno-unused-but-set-variable -Wno-sign-compare -Wno-missing-braces -Wno-implicit-function-declaration -Wno-unused-function -Wno-type-limits -Wno-tautological-compare -I"$root/domain/events/legacy" -I"$root/application/adapters/dl645" -I"$root/application/adapters/dl698")
skipped=(
)

is_skipped() {
    local path="$1"
    for dir in "${skipped[@]}"; do
        [[ "$path" == "$dir"/* ]] && return 0
    done
    return 1
}

status=0
while IFS= read -r -d '' src; do
    is_skipped "$src" && continue
    if [[ "$src" == "$root/application/adapters"/* ]]; then
        arm-none-eabi-gcc "${adapter_flags[@]}" -c "$src" -o /dev/null || status=1
    else
        arm-none-eabi-gcc "${flags[@]}" -c "$src" -o /dev/null || status=1
    fi
done < <(find "$root/domain" "$root/application" -name '*.c' -print0 2>/dev/null)

while IFS= read -r -d '' header; do
    is_skipped "$header" && continue
    if [[ "$header" == "$root/application/adapters"/* ]]; then
        arm-none-eabi-gcc "${adapter_flags[@]}" -x c -fsyntax-only "$header" || status=1
    else
        arm-none-eabi-gcc "${flags[@]}" -x c -fsyntax-only "$header" || status=1
    fi
done < <(find "$root/domain" "$root/application" -name '*.h' -print0 2>/dev/null)

echo "strict domain; legacy adapters compiled with selected warning suppressions"
exit "$status"
