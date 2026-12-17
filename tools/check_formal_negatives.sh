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
jobs="${FORMAL_JOBS:-$(nproc 2>/dev/null || echo 1)}"
case "$jobs" in
    ''|*[!0-9]*|0) jobs=1 ;;
esac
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

run_case() {
    local name="$1" harness="$2" source="$3" mode="$4"
    local extras="$5" opts="$6" mutation="$7"
    local dir="$tmp/$name"
    local out="$dir/out.log"
    mkdir -p "$dir"
    local harness_copy="$dir/$(basename "$harness")"
    local source_copy="$dir/$source"
    mkdir -p "$(dirname "$source_copy")"
    if ! cp "$root/formal/cbmc/$harness" "$harness_copy" \
        || ! cp "$root/$source" "$source_copy"; then
        echo "negative: $name: missing harness or source" >"$out"
        echo "fail" >"$dir/status"
        return 0
    fi
    local extra_paths=()
    local extra_copies=()
    if [ -n "$extras" ]; then
        IFS=',' read -r -a extra_paths <<< "$extras"
        local extra copy
        for extra in "${extra_paths[@]}"; do
            copy="$dir/$extra"
            mkdir -p "$(dirname "$copy")"
            if ! cp "$root/$extra" "$copy"; then
                echo "negative: $name: missing extra source $extra" >"$out"
                echo "fail" >"$dir/status"
                return 0
            fi
            extra_copies+=("$copy")
        done
    fi
    sed -i "$mutation" "$source_copy"
    if cmp -s "$root/$source" "$source_copy"; then
        echo "negative: $name: mutation did not change the source" >"$out"
        echo "fail" >"$dir/status"
        return 0
    fi
    local extra_opts=()
    IFS=' ' read -r -a extra_opts <<< "$opts"

    local control_log="$dir/control.log"
    local control=() mutant=()
    if [ "$mode" = "include" ]; then
        control=("$cbmc_bin" "$root/formal/cbmc/$harness"
                 "${extra_paths[@]/#/$root/}" -I "$root"
                 -I "$dlms_include" "${extra_opts[@]}" "${common[@]}")
        mutant=("$cbmc_bin" "$harness_copy" "${extra_copies[@]}"
                -I "$tmp" -I "$root" -I "$dlms_include"
                "${extra_opts[@]}" "${common[@]}")
    else
        control=("$cbmc_bin" "$root/formal/cbmc/$harness" "$root/$source"
                 "${extra_paths[@]/#/$root/}" -I "$root"
                 -I "$dlms_include" "${extra_opts[@]}" "${common[@]}")
        mutant=("$cbmc_bin" "$harness_copy" "$source_copy" "${extra_copies[@]}"
                -I "$tmp" -I "$root" -I "$dlms_include"
                "${extra_opts[@]}" "${common[@]}")
    fi

    if ! "${control[@]}" >"$control_log" 2>&1; then
        {
            cat "$control_log"
            echo "negative: $name: the unmutated control does not verify"
        } >"$out"
        echo "fail" >"$dir/status"
        return 0
    fi
    if "${mutant[@]}" >"$dir/mutant.log" 2>&1; then
        echo "negative: $name: the mutant still verifies" >"$out"
        echo "fail" >"$dir/status"
        return 0
    fi
    if ! grep -F "VERIFICATION FAILED" "$dir/mutant.log" >/dev/null; then
        {
            tail -n 5 "$dir/mutant.log"
            echo "negative: $name: the mutant failed without a property violation"
        } >"$out"
        echo "fail" >"$dir/status"
        return 0
    fi
    echo "negative ok: $name" >"$out"
    echo "ok" >"$dir/status"
}

case_names=()
active=0
while IFS='@' read -r name harness source mode extras opts mutation; do
    case "$name" in ''|'#'*) continue ;; esac
    case_names+=("$name")
    run_case "$name" "$harness" "$source" "$mode" "$extras" "$opts" "$mutation" &
    active=$((active + 1))
    if [ "$active" -ge "$jobs" ]; then
        wait -n || true
        active=$((active - 1))
    fi
done < "$cases"
wait

for name in "${case_names[@]}"; do
    dir="$tmp/$name"
    [ -f "$dir/out.log" ] && cat "$dir/out.log"
    if [ -f "$dir/status" ] && [ "$(cat "$dir/status")" = "ok" ]; then
        ran=$((ran + 1))
    else
        failed=1
    fi
done

if [ "$failed" -ne 0 ]; then
    echo "cbmc negatives: FAILED"
    exit 1
fi
echo "cbmc negatives ok ($ran mutations rejected)"
