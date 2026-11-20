#!/usr/bin/env bash
# Run the formal checks that the host has tools for.
#
# --strict makes a missing tool a failure; the GitHub workflow uses it after
# installing CBMC, Java/TLA+ and Lean. Local runs skip what is not installed.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
STRICT=0
[ "${1:-}" = "--strict" ] && STRICT=1
FAILED=0
MISSING=0

# elan installs Lean under ~/.elan/bin; CI already has it on PATH.
if [ -d "${HOME}/.elan/bin" ]; then
    PATH="${HOME}/.elan/bin:${PATH}"
    export PATH
fi

need() {
    if ! command -v "$1" >/dev/null 2>&1; then
        echo "formal: missing $1"
        MISSING=1
        return 1
    fi
}

echo "== cbmc: A-XDR length decoder =="
if need cbmc; then
    cbmc "$ROOT/formal/cbmc/axdr_length.c" "$ROOT/components/protocol/dlms/src/nd_axdr.c" \
        -I "$ROOT" -I "$ROOT/components/protocol/dlms/include" \
        --unwind 1 --bounds-check --pointer-check --div-by-zero-check \
        --signed-overflow-check --conversion-check || FAILED=1
fi

echo "== cbmc: A-XDR fixed-size skipper =="
if need cbmc; then
    cbmc "$ROOT/formal/cbmc/axdr_skip.c" "$ROOT/components/protocol/dlms/src/nd_axdr.c" \
        -I "$ROOT" -I "$ROOT/components/protocol/dlms/include" \
        --unwind 1 --bounds-check --pointer-check --div-by-zero-check \
        --signed-overflow-check --conversion-check || FAILED=1
fi

echo "== cbmc: pulse base record and journal header parsers =="
if need cbmc; then
    cbmc "$ROOT/formal/cbmc/pulse_headers.c" -I "$ROOT" \
        --nondet-static --unwind 16 --bounds-check --pointer-check \
        --div-by-zero-check --signed-overflow-check --conversion-check \
        || FAILED=1
fi

echo "== cbmc: profile record slot reader =="
if need cbmc; then
    # The seed loop fills 128 bytes per slot; --unwind 129 is the first bound
    # whose unwinding assertion holds. --unwinding-assertions makes that
    # bound a checked fact; at 128 the seed_memory loop fails it.
    cbmc "$ROOT/formal/cbmc/profile_slot.c" "$ROOT/domain/common/store.c" \
        -I "$ROOT" \
        --nondet-static --unwind 129 --unwinding-assertions \
        --bounds-check --pointer-check \
        --div-by-zero-check --signed-overflow-check --conversion-check \
        || FAILED=1
fi

echo "== cbmc: memory-backed byte store =="
if need cbmc; then
    # An 8-byte store; --unwind 9 is the first bound whose memcpy and
    # memcmp unwinding assertions hold.
    cbmc "$ROOT/formal/cbmc/byte_store.c" "$ROOT/domain/common/store.c" \
        -I "$ROOT" \
        --nondet-static --unwind 9 --unwinding-assertions \
        --bounds-check --pointer-check \
        --div-by-zero-check --signed-overflow-check --conversion-check \
        || FAILED=1
fi

echo "== cbmc: sector store window and read-modify-write =="
if need cbmc; then
    # Two 4-byte sectors in an 8-byte device; --unwind 9 covers the 8-byte
    # memcpy, the read-modify-write chunk loops and the erase loop.
    cbmc "$ROOT/formal/cbmc/sector_store.c" "$ROOT/domain/common/store.c" \
        -I "$ROOT" \
        --nondet-static --unwind 9 --unwinding-assertions \
        --bounds-check --pointer-check \
        --div-by-zero-check --signed-overflow-check --conversion-check \
        || FAILED=1
fi

# TLA2TOOLS names the jar; CI downloads it to the runner temp. A local run
# may also leave it in formal/tla/ or /tmp (the jar is never committed).
TLA_JAR=""
for candidate in "${TLA2TOOLS:-}" "$ROOT/formal/tla/tla2tools.jar" /tmp/tla2tools.jar; do
    if [ -n "$candidate" ] && [ -f "$candidate" ]; then
        TLA_JAR="$candidate"
        break
    fi
done

if need java && [ -n "$TLA_JAR" ]; then
    echo "== tla+: block transfer state machine =="
    java -XX:+UseParallelGC -cp "$TLA_JAR" tlc2.TLC -cleanup \
        -config "$ROOT/formal/tla/BlockTransfer.cfg" \
        "$ROOT/formal/tla/BlockTransfer.tla" || FAILED=1
    echo "== tla+: energy pulse journal =="
    java -XX:+UseParallelGC -cp "$TLA_JAR" tlc2.TLC -workers auto -cleanup \
        -config "$ROOT/formal/tla/EnergyPulse.cfg" \
        "$ROOT/formal/tla/EnergyPulse.tla" || FAILED=1
    echo "== tla+: profile GET two-pass =="
    java -XX:+UseParallelGC -cp "$TLA_JAR" tlc2.TLC -cleanup \
        -config "$ROOT/formal/tla/ProfileGet.cfg" \
        "$ROOT/formal/tla/ProfileGet.tla" || FAILED=1
    echo "== tla+: energy snapshot dual slot =="
    java -XX:+UseParallelGC -cp "$TLA_JAR" tlc2.TLC -cleanup \
        -config "$ROOT/formal/tla/Snapshot.cfg" \
        "$ROOT/formal/tla/Snapshot.tla" || FAILED=1
else
    [ -n "$TLA_JAR" ] || echo "formal: missing TLA+ tools (TLA2TOOLS, formal/tla/tla2tools.jar or /tmp/tla2tools.jar)"
    MISSING=1
fi

echo "== lean: FIFO, pulse, profile and energy snapshot arithmetic =="
if need lean && need lake; then
    (cd "$ROOT/formal/lean" && lake build) || FAILED=1
fi

if [ "$FAILED" -ne 0 ]; then
    echo "formal: FAILED"
    exit 1
fi
if [ "$MISSING" -ne 0 ] && [ "$STRICT" -eq 1 ]; then
    echo "formal: missing tools in strict mode"
    exit 1
fi
echo "formal: ok"
