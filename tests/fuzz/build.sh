#!/usr/bin/env bash
# Build the libFuzzer targets with ASan+UBSan into a directory outside the
# worktree (default /tmp/hfp-fuzz-build, override with FUZZ_BUILD_DIR).
#
# The dev host has no clang on PATH; a working extracted clang-14 lives at
# /opt/clang-14/usr/bin/clang-14 and needs an explicit resource dir because its
# own lib directory is empty. Set CLANG to pick another compiler; when that
# path is the extracted one, CLANG_RESOURCE_DIR defaults to the system
# resource dir as well. GitHub's ubuntu-latest runner has a plain `clang` with
# its fuzzer runtime and needs neither override.
#
# Missing compiler or missing libFuzzer runtime prints
# "SKIP (tool missing: clang with libFuzzer)" and exits 2; check_fuzz.sh turns
# that into a strict failure or a local skip.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
BUILD_DIR="${FUZZ_BUILD_DIR:-/tmp/hfp-fuzz-build}"
FALLBACK_CLANG="/opt/clang-14/usr/bin/clang-14"
FALLBACK_RESOURCE="/usr/lib/llvm-14/lib/clang/14.0.0"

CLANG_BIN="${CLANG:-}"
RESOURCE_DIR="${CLANG_RESOURCE_DIR:-}"
if [ -z "$CLANG_BIN" ]; then
    if command -v clang >/dev/null 2>&1; then
        CLANG_BIN="$(command -v clang)"
    elif [ -x "$FALLBACK_CLANG" ]; then
        CLANG_BIN="$FALLBACK_CLANG"
    fi
fi
if [ -n "$CLANG_BIN" ] && [ "$CLANG_BIN" = "$FALLBACK_CLANG" ] \
        && [ -z "$RESOURCE_DIR" ]; then
    RESOURCE_DIR="$FALLBACK_RESOURCE"
fi

SKIP="SKIP (tool missing: clang with libFuzzer)"
if [ -z "$CLANG_BIN" ] || [ ! -x "$CLANG_BIN" ]; then
    echo "$SKIP"
    exit 2
fi

RESOURCE_FLAGS=()
if [ -n "$RESOURCE_DIR" ]; then
    RESOURCE_FLAGS=(-resource-dir "$RESOURCE_DIR")
fi
COMMON_FLAGS=(-std=c11 -fsanitize=fuzzer,address,undefined
              -fno-sanitize-recover=all -fno-omit-frame-pointer -g -O1
              -I "$ROOT")

mkdir -p "$BUILD_DIR"

# Prove the compiler and its libFuzzer/ASan/UBSan runtimes work before the
# real targets, so a missing runtime is a skip, not a compile error.
PROBE_C="$BUILD_DIR/fuzz_probe.c"
PROBE_BIN="$BUILD_DIR/fuzz_probe"
printf '%s\n' \
    'int LLVMFuzzerTestOneInput(const unsigned char *d, unsigned long n) {' \
    '    (void)d; (void)n; return 0;' \
    '}' >"$PROBE_C"
if ! "$CLANG_BIN" "${RESOURCE_FLAGS[@]}" "${COMMON_FLAGS[@]}" \
        "$PROBE_C" -o "$PROBE_BIN" >"$BUILD_DIR/fuzz_probe.log" 2>&1; then
    echo "$SKIP"
    echo "  probe log: $BUILD_DIR/fuzz_probe.log" >&2
    exit 2
fi
rm -f "$PROBE_C" "$PROBE_BIN"

build_target() {
    local name="$1"
    shift

    echo "fuzz: building $name"
    if ! "$CLANG_BIN" "${RESOURCE_FLAGS[@]}" "${COMMON_FLAGS[@]}" \
            "$ROOT/tests/fuzz/fuzz_$name.c" "$@" \
            -o "$BUILD_DIR/fuzz_$name"; then
        echo "fuzz: build failed: $name" >&2
        return 1
    fi
}

build_target dl698 \
    "$ROOT/components/protocol/dl698/nd698_request.c" \
    "$ROOT/components/protocol/dl698/nd698_frame.c" \
    "$ROOT/components/protocol/dl698/nd698_wire.c" \
    "$ROOT/components/protocol/dl698/nd698_axdr.c" \
    "$ROOT/components/protocol/dl698/nd698_axdr_codec.c" \
    "$ROOT/components/protocol/dl698/nd698_segment.c" \
    "$ROOT/components/protocol/dl698/nd698_time.c" \
    "$ROOT/components/core/buf/nd_buf.c" \
    "$ROOT/components/core/utils/rtc.c" \
    "$ROOT/components/core/utils/utils.c" \
    "$ROOT/components/services/time_format/time_format.c" \
    "$ROOT/domains/common/calendar.c"

build_target dl645 \
    "$ROOT/components/protocol/dl645/nd645_frame.c" \
    "$ROOT/components/protocol/dl645/nd645_report.c" \
    "$ROOT/components/protocol/dl645/nd645_request.c"

build_target dlms \
    "$ROOT/components/protocol/dlms/src/nd_axdr.c" \
    "$ROOT/components/protocol/dlms/src/nd_dlms_apdu.c"

build_target esam \
    "$ROOT/components/protocol/dl698/nd698_esam.c" \
    "$ROOT/components/protocol/dl698/nd698_wire.c" \
    "$ROOT/components/protocol/dl698/nd698_axdr_codec.c" \
    "$ROOT/components/protocol/dl698/nd698_security.c" \
    "$ROOT/domains/common/security/security_mode.c" \
    "$ROOT/domains/common/security/security_request.c" \
    "$ROOT/domains/common/secure_wipe.c"

build_target ota_header \
    "$ROOT/components/services/ota_verify/ota_verify.c"

build_target mod_header \
    "$ROOT/components/mod_abi/nd_mod_header.c" \
    "$ROOT/components/services/ota_verify/ota_verify.c"

build_target recovery \
    "$ROOT/components/storage/engine/pulse_store.c" \
    "$ROOT/components/storage/engine/pulse_snapshot.c"

build_target model_header \
    "$ROOT/components/ai/runner/model.c"

build_target modbus \
    "$ROOT/components/protocol/modbus/src/modbus.c"

echo "fuzz: built 9 targets in $BUILD_DIR"
