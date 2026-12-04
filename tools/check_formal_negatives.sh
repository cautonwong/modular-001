#!/usr/bin/env bash
# Executable CBMC mutation negatives.
#
# For every formal/cbmc harness, apply one concrete fault to a temporary copy
# of the production source, run the same CBMC command as the positive gate,
# and require a failed property. The unmutated control must verify. A mutation
# that does not change the file, a failing control, or a mutant that does not
# fail with a property violation is a gate failure. This replaces pinning the
# size of the proof: the proof must still reject the fault it claims to catch.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
strict=0
[ "${1:-}" = "--strict" ] && strict=1
cbmc_bin="${CBMC:-cbmc}"
cases="${FORMAL_NEGATIVE_CASES:-$root/formal/cbmc/negative/cases.txt}"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

if ! command -v "$cbmc_bin" >/dev/null 2>&1; then
    if [ "$strict" -eq 1 ]; then
        echo "negatives: missing $cbmc_bin in strict mode"
        exit 1
    fi
    echo "SKIP (tool missing: $cbmc_bin)"
    exit 0
fi

common=(--bounds-check --pointer-check --div-by-zero-check
        --signed-overflow-check --conversion-check)
dlms_include="$root/components/protocol/dlms/include"
failed=0
ran=0

# Invariant: every CBMC proof has a mutation that must break it.
for harness in "$root"/formal/cbmc/*.c; do
    base="$(basename "$harness")"
    if ! grep -F "@$base@" "$cases" >/dev/null; then
        echo "negative: $base has no mutation case"
        failed=1
    fi
done

while IFS='@' read -r name harness source mode extras opts mutation; do
    case "$name" in ''|'#'*) continue ;; esac
    dir="$tmp/$name"
    mkdir -p "$dir"
    harness_copy="$dir/$(basename "$harness")"
    source_copy="$dir/$source"
    mkdir -p "$(dirname "$source_copy")"
    if ! cp "$root/formal/cbmc/$harness" "$harness_copy" \
        || ! cp "$root/$source" "$source_copy"; then
        echo "negative: $name: missing harness or source"
        failed=1
        continue
    fi
    extra_paths=()
    extra_copies=()
    if [ -n "$extras" ]; then
        IFS=',' read -r -a extra_paths <<< "$extras"
        for extra in "${extra_paths[@]}"; do
            copy="$dir/$extra"
            mkdir -p "$(dirname "$copy")"
            if ! cp "$root/$extra" "$copy"; then
                echo "negative: $name: missing extra source $extra"
                failed=1
                continue 2
            fi
            extra_copies+=("$copy")
        done
    fi
    sed -i "$mutation" "$source_copy"
    if cmp -s "$root/$source" "$source_copy"; then
        echo "negative: $name: mutation did not change the source"
        failed=1
        continue
    fi
    IFS=' ' read -r -a extra <<< "$opts"

    control_log="$dir/control.log"
    if [ "$mode" = "include" ]; then
        control=("$cbmc_bin" "$root/formal/cbmc/$harness"
                 "${extra_paths[@]/#/$root/}" -I "$root"
                 -I "$dlms_include" "${extra[@]}" "${common[@]}")
        mutant=("$cbmc_bin" "$harness_copy" "${extra_copies[@]}"
                -I "$tmp" -I "$root" -I "$dlms_include"
                "${extra[@]}" "${common[@]}")
    else
        control=("$cbmc_bin" "$root/formal/cbmc/$harness" "$root/$source"
                 "${extra_paths[@]/#/$root/}" -I "$root"
                 -I "$dlms_include" "${extra[@]}" "${common[@]}")
        mutant=("$cbmc_bin" "$harness_copy" "$source_copy" "${extra_copies[@]}"
                -I "$tmp" -I "$root" -I "$dlms_include"
                "${extra[@]}" "${common[@]}")
    fi

    if ! "${control[@]}" >"$control_log" 2>&1; then
        cat "$control_log"
        echo "negative: $name: the unmutated control does not verify"
        failed=1
        continue
    fi
    if "${mutant[@]}" >"$dir/mutant.log" 2>&1; then
        echo "negative: $name: the mutant still verifies"
        failed=1
        continue
    fi
    if ! grep -F "VERIFICATION FAILED" "$dir/mutant.log" >/dev/null; then
        tail -n 5 "$dir/mutant.log"
        echo "negative: $name: the mutant failed without a property violation"
        failed=1
        continue
    fi
    ran=$((ran + 1))
    echo "negative ok: $name"
done < "$cases"

if [ "$failed" -ne 0 ]; then
    echo "cbmc negatives: FAILED"
    exit 1
fi
echo "cbmc negatives ok ($ran mutations rejected)"
