#!/usr/bin/env bash
# Compile domain and components for Cortex-M0 to keep them free of host libc.
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
flags=(-std=c11 -mcpu=cortex-m0 -mthumb -ffreestanding -Wall -Wextra -Werror -Wmissing-prototypes -Wshadow -Wundef -Wstrict-prototypes -I"$root" -I"$root/components/profiles/idis_pack3/cosem/generated" -I"$root/components/profiles/stategrid_single/object/generated/meta" -I-I"$root/components/protocol/dl645" -I"$root/components/protocol/dl698")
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
    arm-none-eabi-gcc "${flags[@]}" -c "$src" -o /dev/null || status=1
done < <(find "$root/domains" "$root/components" -name '*.c' -print0 2>/dev/null)

while IFS= read -r -d '' header; do
    is_skipped "$header" && continue
    printf '#include "%s"\n' "$header" | arm-none-eabi-gcc "${flags[@]}" -x c -fsyntax-only - || status=1
done < <(find "$root/domains" "$root/components" -name '*.h' -print0 2>/dev/null)

# The firmware images link with -flto; compile the same sources into LTO
# bitcode so the Cortex-M0/Thumb-1 constraints hold in that path too.
while IFS= read -r -d '' src; do
    is_skipped "$src" && continue
    arm-none-eabi-gcc "${flags[@]}" -flto -c "$src" -o /dev/null || status=1
done < <(find "$root/domains" "$root/components" -name '*.c' -print0 2>/dev/null)

echo "domain and components compile strictly for Cortex-M0 (plain and LTO)"
exit "$status"
