#!/usr/bin/env bash
# Build and run all thirteen libFuzzer targets under ASan+UBSan.
#
# Each target runs its seed corpus at startup plus -runs mutations (default
# 10000). Text seeds live in tests/fuzz/seeds/<target>.txt (hex, one frame per
# line, '#' comments); they are converted into a raw corpus directory under
# the build dir before every run so no binary corpus is committed.
#
# --strict makes a missing clang/libFuzzer a failure. Without it, a host that
# cannot fuzz prints "SKIP (tool missing: clang with libFuzzer)" and exits 0;
# any real build failure or sanitizer finding always fails.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
export FUZZ_BUILD_DIR="${FUZZ_BUILD_DIR:-/tmp/hfp-fuzz-build}"
RUNS=10000
STRICT=0

while [ $# -gt 0 ]; do
    case "$1" in
        --strict)
            STRICT=1
            ;;
        --runs)
            RUNS="${2:-}"
            shift
            ;;
        --runs=*)
            RUNS="${1#*=}"
            ;;
        *)
            echo "usage: $0 [--strict] [--runs N]" >&2
            exit 2
            ;;
    esac
    shift
done
case "$RUNS" in
    ''|*[!0-9]*)
        echo "usage: $0 [--strict] [--runs N]" >&2
        exit 2
        ;;
esac

SKIP="SKIP (tool missing: clang with libFuzzer)"
set +e
bash "$ROOT/tests/fuzz/build.sh"
BUILD_STATUS=$?
set -e
if [ "$BUILD_STATUS" -eq 2 ]; then
    if [ "$STRICT" -eq 1 ]; then
        echo "check_fuzz: $SKIP" >&2
        exit 1
    fi
    echo "check_fuzz: $SKIP"
    exit 0
elif [ "$BUILD_STATUS" -ne 0 ]; then
    echo "check_fuzz: build failed" >&2
    exit 1
fi

TARGETS="dl698 dl645 dlms esam ota_header mod_header recovery model_header modbus nd_dlms_security bspatch ctl_03_SafeAuthen nd_sg698_set_action"
ARTIFACTS="$FUZZ_BUILD_DIR/artifacts"
mkdir -p "$ARTIFACTS"
FAILED=0

for target in $TARGETS; do
    seed_file="$ROOT/tests/fuzz/seeds/$target.txt"
    corpus="$FUZZ_BUILD_DIR/corpus/$target"
    binary="$FUZZ_BUILD_DIR/fuzz_$target"
    log="$FUZZ_BUILD_DIR/$target.log"

    if [ ! -f "$seed_file" ]; then
        echo "check_fuzz: missing seed file $seed_file" >&2
        FAILED=1
        continue
    fi
    if [ ! -x "$binary" ]; then
        echo "check_fuzz: missing binary $binary" >&2
        FAILED=1
        continue
    fi

    rm -rf "$corpus"
    mkdir -p "$corpus"
    if ! python3 -I - "$seed_file" "$corpus" <<'PY'
import pathlib
import sys

seed = pathlib.Path(sys.argv[1])
out = pathlib.Path(sys.argv[2])
count = 0
for number, line in enumerate(seed.read_text(encoding="utf-8").splitlines(), 1):
    body = line.split("#", 1)[0].strip()
    if not body:
        continue
    try:
        raw = bytes.fromhex(body.replace(" ", ""))
    except ValueError as error:
        sys.exit(f"{seed}:{number}: bad hex: {error}")
    if not raw:
        continue
    (out / f"seed-{count:03d}").write_bytes(raw)
    count += 1
if count == 0:
    sys.exit(f"{seed}: no seed lines")
PY
    then
        echo "check_fuzz: seed conversion failed for $target" >&2
        FAILED=1
        continue
    fi

    status=0
    attempt=1
    while :; do
        status=0
        ASAN_OPTIONS="detect_leaks=1:abort_on_error=1" \
        UBSAN_OPTIONS="print_stacktrace=1" \
            "$binary" "-runs=$RUNS" -print_final_stats=1 \
            "-artifact_prefix=$ARTIFACTS/$target-" "$corpus" \
            >"$log" 2>&1 || status=$?
        # clang-14's ASan occasionally SIGSEGVs during startup on kernels
        # with 32 bits of mmap entropy (kernel 6.6 here): it dies before any
        # output. A genuine finding always leaves a sanitizer report, so only
        # an empty log is retried. Newer clang in CI does not need this.
        if [ "$status" -eq 0 ] || [ -s "$log" ] || [ "$attempt" -ge 8 ]; then
            break
        fi
        attempt=$((attempt + 1))
    done
    if [ "$status" -ne 0 ]; then
        echo "$target: FAIL (exit $status after $attempt attempt(s))" >&2
        tail -n 40 "$log" >&2 || true
        FAILED=1
        continue
    fi
    if grep -Eq 'ERROR: (Address|Leak|UndefinedBehavior)Sanitizer|runtime error:|SUMMARY: .*Sanitizer|ERROR: libFuzzer' "$log"; then
        echo "$target: FAIL (sanitizer output)" >&2
        grep -E 'ERROR: (Address|Leak|UndefinedBehavior)Sanitizer|runtime error:|SUMMARY: .*Sanitizer|ERROR: libFuzzer' "$log" >&2 || true
        FAILED=1
        continue
    fi
    echo "$target: PASS"
    grep -E 'Done [0-9]+ runs|stat::number_of_executed_units|stat::average_exec_per_sec' "$log" || true
done

if [ "$FAILED" -ne 0 ]; then
    exit 1
fi
echo "check_fuzz: all 13 targets passed ($RUNS runs each)"
