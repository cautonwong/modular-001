#!/usr/bin/env bash
# Run the formal checks that the host has tools for.
#
# --strict makes a missing tool a failure; the GitHub workflow uses it after
# installing CBMC and Java/TLA+. Local runs skip what is not installed.
# CBMC is the single C source-level bounded verifier. Frama-C/Eva and the Lean
# arithmetic models were retired with ADR-0007: their proofs overlapped CBMC or
# were not tied to production code, and the CBMC mutation negatives
# (tools/check_formal_negatives.sh) now keep the proofs from shrinking.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
STRICT=0
[ "${1:-}" = "--strict" ] && STRICT=1
FAILED=0
MISSING=0

# One lock per worktree, shared with ci_matrix.py and kept outside build/ so
# wiping the build directory does not release a running job.
exec 9>>"$ROOT/.ci.lock"
if command -v flock >/dev/null 2>&1; then
    if ! flock -n 9; then
        echo "formal: another ci.sh or check_formal.sh is running for $ROOT" >&2
        exit 1
    fi
fi
printf '%s\n' "$$" >&9

need() {
    if ! command -v "$1" >/dev/null 2>&1; then
        echo "formal: missing $1"
        MISSING=1
        return 1
    fi
}

# cbmc_check <name> <expected property count> <cbmc args...>
#
# CBMC exits 0 only when no property fails, so the count is the size of the
# proof. Pinning it makes a dropped check call or harness branch fail instead
# of silently shrinking what was verified. The mutation negatives prove the
# remaining properties still witness the faults they are meant to catch.
FORMAL_JOBS="${FORMAL_JOBS:-$(nproc 2>/dev/null || echo 1)}"
case "$FORMAL_JOBS" in
    ''|*[!0-9]*|0) FORMAL_JOBS=1 ;;
esac
CBMC_TMP="$(mktemp -d)"
trap 'rm -rf "$CBMC_TMP"' EXIT
CBMC_IDX=0
CBMC_ACTIVE=0
CBMC_NAMES=()

_cbmc_worker() {
    local dir="$1" name="$2" want="$3"
    shift 3
    local log="$dir/cbmc.log" out="$dir/out.log" count
    if ! cbmc "$@" >"$log" 2>&1; then
        {
            echo "== cbmc: $name =="
            cat "$log"
            echo "formal: $name: cbmc failed"
        } >"$out"
        echo "fail" >"$dir/status"
        return 0
    fi
    count="$(sed -n 's/^\*\* [0-9][0-9]* of \([0-9][0-9]*\) failed.*/\1/p' "$log" | tail -n 1)"
    if [ "$count" != "$want" ]; then
        {
            echo "== cbmc: $name =="
            tail -n 5 "$log"
            echo "formal: $name: property count is ${count:-missing}, expected $want; update the expected count in tools/check_formal.sh with the harness change"
        } >"$out"
        echo "fail" >"$dir/status"
        return 0
    fi
    {
        echo "== cbmc: $name =="
        tail -n 1 "$log"
    } >"$out"
    echo "ok" >"$dir/status"
}

cbmc_check() {
    local name="$1" want="$2"
    shift 2
    local idx="$CBMC_IDX"
    CBMC_IDX=$((CBMC_IDX + 1))
    CBMC_NAMES+=("$name")
    local dir="$CBMC_TMP/$idx"
    mkdir -p "$dir"
    _cbmc_worker "$dir" "$name" "$want" "$@" &
    CBMC_ACTIVE=$((CBMC_ACTIVE + 1))
    if [ "$CBMC_ACTIVE" -ge "$FORMAL_JOBS" ]; then
        wait -n || true
        CBMC_ACTIVE=$((CBMC_ACTIVE - 1))
    fi
}

flush_cbmc_checks() {
    wait
    local i dir
    for ((i = 0; i < CBMC_IDX; i++)); do
        dir="$CBMC_TMP/$i"
        [ -f "$dir/out.log" ] && cat "$dir/out.log"
        if [ ! -f "$dir/status" ] || [ "$(cat "$dir/status")" != "ok" ]; then
            FAILED=1
        fi
    done
}

echo "== cbmc: brownout delta =="
if need cbmc; then
    # 128-byte record plus the 8-bit CRC loop; --unwind 130 covers init,
    # seal, decode and the 124-position corruption loop.
    # STEP1 rework: base-generation accessors add 55 properties (172 -> 227).
    # D3: pure pulse count/slot/merge rules add 24 properties (227 -> 251).
    cbmc_check "brownout delta" 251 \
        "$ROOT/formal/cbmc/brownout_delta.c" \
        "$ROOT/domains/common/brownout_delta.c" \
        -I "$ROOT" \
        --unwind 130 --unwinding-assertions \
        --bounds-check --pointer-check \
        --div-by-zero-check --signed-overflow-check --conversion-check \
        || FAILED=1
fi

echo "== cbmc: sector store window and read-modify-write =="
if need cbmc; then
    # Two 4-byte sectors in an 8-byte device; --unwind 9 covers the 8-byte
    # memcpy, the read-modify-write chunk loops and the erase loop.
    # D2b-1: shared sector-window helper refactor changes the branch count;
    # the proof still reports 0 failed.
    # Step 1 BUG-B2-3 helper consolidation shrinks the branch count
    # (1078 -> 1005); the proof still reports 0 failed.
    cbmc_check "sector store window and read-modify-write" 1005 \
        "$ROOT/formal/cbmc/sector_store.c" "$ROOT/domains/common/store.c" \
        -I "$ROOT" \
        --nondet-static --unwind 9 --unwinding-assertions \
        --bounds-check --pointer-check \
        --div-by-zero-check --signed-overflow-check --conversion-check \
        || FAILED=1
fi

echo "== cbmc: profile record slot reader =="
if need cbmc; then
    # The seed loop fills 128 bytes per slot; --unwind 129 is the first bound
    # whose unwinding assertion holds. --unwinding-assertions makes that
    # bound a checked fact; at 128 the seed_memory loop fails it.
    # 894 after the W1-02 store growth; POLISH-1 adds the torn-slot guard and
    # its blank check branches (894 -> 936); the proof still reports 0 failed.
    # INTERROGATE 2026-12-09 P1-F4: the reset guard reuses the blank check on
    # a second buffer (936 -> 946); the proof still reports 0 failed.
    # Shared CRC16 blob store link adds the checked CRC loop (946 -> 1088);
    # the shared watchdog feed helper folds one branch (1088 -> 1080).
    cbmc_check "profile record slot reader" 1080 \
        "$ROOT/formal/cbmc/profile_slot.c" "$ROOT/domains/common/store.c" \
        "$ROOT/components/storage/memory/blobstore.c" \
        -I "$ROOT" \
        --nondet-static --unwind 129 --unwinding-assertions \
        --bounds-check --pointer-check \
        --div-by-zero-check --signed-overflow-check --conversion-check \
        || FAILED=1
fi

echo "== cbmc: A-XDR length decoder =="
if need cbmc; then
    cbmc_check "A-XDR length decoder" 505 \
        "$ROOT/formal/cbmc/axdr_length.c" "$ROOT/components/protocol/dlms/src/nd_axdr.c" \
        -I "$ROOT" -I "$ROOT/components/protocol/dlms/include" \
        --unwind 1 --bounds-check --pointer-check --div-by-zero-check \
        --signed-overflow-check --conversion-check || FAILED=1
fi

echo "== cbmc: A-XDR fixed-size skipper =="
if need cbmc; then
    cbmc_check "A-XDR fixed-size skipper" 497 \
        "$ROOT/formal/cbmc/axdr_skip.c" "$ROOT/components/protocol/dlms/src/nd_axdr.c" \
        -I "$ROOT" -I "$ROOT/components/protocol/dlms/include" \
        --unwind 3 --unwinding-assertions --bounds-check --pointer-check \
        --div-by-zero-check --signed-overflow-check --conversion-check || FAILED=1
fi

echo "== cbmc: 698 A-XDR bounded length decoder =="
if need cbmc; then
    # The remaining count is symbolic; recursive structured values are covered
    # by tests/unit/test_nd698_axdr_codec.c because CBMC 5.12 cannot encode that
    # recursion at a useful size. POLISH-3 (A-04) rewrote the RCSD length walk,
    # so one generated assertion site disappears (259 -> 258). P10-M0-3c-W1
    # extracted the shared varlen_len() helper, adding six assertion sites
    # (258 -> 264); the three harness assertions are unchanged.
    cbmc_check "698 A-XDR bounded length decoder" 264 \
        "$ROOT/formal/cbmc/axdr_698_len.c" \
        "$ROOT/components/protocol/dl698/nd698_axdr_codec.c" \
        -I "$ROOT" \
        --unwind 3 --unwinding-assertions --bounds-check --pointer-check \
        --div-by-zero-check --signed-overflow-check --conversion-check || FAILED=1
fi

echo "== cbmc: OTA signed header =="
if need cbmc; then
    cbmc_check "OTA signed header" 301 \
        "$ROOT/formal/cbmc/ota_header.c" \
        "$ROOT/components/services/ota_verify/ota_verify.c" \
        -I "$ROOT" \
        --unwind 65 --unwinding-assertions \
        --bounds-check --pointer-check \
        --div-by-zero-check --signed-overflow-check --conversion-check \
        || FAILED=1
fi

echo "== cbmc: module ABI pointer bounds and metadata =="
if need cbmc; then
    # Pure metadata gate plus the generated pointer validator; the verify
    # guards return before the OTA hash, which formal/cbmc/ota_header.c owns.
    # POLISH-2: the image-vs-slot length gate and aligned header copy add 21
    # properties (78 -> 99).
    cbmc_check "module ABI bounds and metadata" 99 \
        "$ROOT/formal/cbmc/mod_abi_bounds.c" \
        "$ROOT/components/mod_abi/nd_mod_header.c" \
        -I "$ROOT" \
        --unwind 1 --bounds-check --pointer-check \
        --div-by-zero-check --signed-overflow-check --conversion-check \
        || FAILED=1
fi

echo "== cbmc: Profile M MPU slot table and fault isolation =="
if need cbmc; then
    # The real arc_diag_node reservation is included by the harness; the
    # four-slot loops need --unwind 5 for the unwinding assertions. The
    # mutation negative breaks the active-bit clear on a module fault.
    # AUDIT-B6-VERIFY-BASE: the harness now links the real MCXN947 and
    # STM32U5 mpu.c drivers against mock MMIO word arrays and pins CTRL/RNR/
    # RBAR/RLAR/MAIR0 offsets and values (495 -> 718).
    cbmc_check "Profile M MPU slot isolation" 718 \
        "$ROOT/formal/cbmc/mpu_slot_isolation.c" \
        "$ROOT/components/mod_abi/nd_mod_slot.c" \
        -I "$ROOT" \
        --unwind 5 --unwinding-assertions \
        --bounds-check --pointer-check \
        --div-by-zero-check --signed-overflow-check --conversion-check \
        || FAILED=1
fi

echo "== cbmc: pulse base record and journal header parsers =="
if need cbmc; then
    # POLISH-1: the atomic lane commit and the CursorBound check add 16
    # properties (1770 -> 1786); the proof still reports 0 failed.
    # INTERROGATE 2026-12-09 P1-F3: the NOR ahead-media reconciliation adds
    # 42 properties (1786 -> 1828); the proof still reports 0 failed.
    # STEP1 rework: journal-generation query adds 35 properties (1828 -> 1863).
    # D2b-1: the shared lane-reset/attach helpers change the branch count;
    # the proof still reports 0 failed.
    cbmc_check "pulse header parsers" 1734 \
        "$ROOT/formal/cbmc/pulse_headers.c" -I "$ROOT" \
        --nondet-static --unwind 16 --bounds-check --pointer-check \
        --div-by-zero-check --signed-overflow-check --conversion-check \
        || FAILED=1
fi

echo "== cbmc: memory-backed byte store =="
if need cbmc; then
    # An 8-byte store; --unwind 9 is the first bound whose memcpy and
    # memcmp unwinding assertions hold. POLISH-1: the erase-port
    # initialisation adds 7 pointer/write checks (242 -> 249).
    cbmc_check "memory-backed byte store" 249 \
        "$ROOT/formal/cbmc/byte_store.c" "$ROOT/domains/common/store.c" \
        -I "$ROOT" \
        --nondet-static --unwind 9 --unwinding-assertions \
        --bounds-check --pointer-check \
        --div-by-zero-check --signed-overflow-check --conversion-check \
        || FAILED=1
fi

echo "== cbmc: static store commit queue =="
if need cbmc; then
    # A depth-4 ring, coalescing key and generation latch; --unwind 9 covers
    # the 8 bounded step calls plus the ring and cache loops. The mutation
    # removes the S0 busy guard and must break the no-silent-loss assertion.
    cbmc_check "static store commit queue" 1903 \
        "$ROOT/formal/cbmc/store_queue.c" \
        -I "$ROOT" \
        --unwind 9 --unwinding-assertions \
        --bounds-check --pointer-check \
        --div-by-zero-check --signed-overflow-check --conversion-check \
        || FAILED=1
fi

echo "== cbmc: RT scheduler admission and event guards =="
if need cbmc; then
    cbmc_check "RT scheduler admission and event guards" 1985 \
        "$ROOT/formal/cbmc/rt_sched.c" \
        -I "$ROOT" \
        --unwind 20 --unwinding-assertions \
        --bounds-check --pointer-check \
        --div-by-zero-check --signed-overflow-check --conversion-check \
        || FAILED=1
fi

echo "== cbmc: OTA A/B slot anti-rollback and auto-revert =="
if need cbmc; then
    cbmc_check "OTA A/B slot anti-rollback and auto-revert" 962 \
        "$ROOT/formal/cbmc/ota_slots.c" \
        -I "$ROOT" \
        --unwind 20 --unwinding-assertions \
        --bounds-check --pointer-check \
        --div-by-zero-check --signed-overflow-check --conversion-check \
        || FAILED=1
fi

echo "== cbmc: BLDC FOC hard protection latch =="
if need cbmc; then
    cbmc_check "BLDC FOC hard protection latch" 602 \
        "$ROOT/formal/cbmc/drive_foc.c" \
        -I "$ROOT" \
        --unwind 20 --unwinding-assertions \
        --bounds-check --pointer-check \
        --div-by-zero-check --signed-overflow-check --conversion-check \
        || FAILED=1
fi

echo "== cbmc: sample block ring and cycle timing =="
if need cbmc; then
    cbmc_check "sample block ring and cycle timing" 999 \
        "$ROOT/formal/cbmc/sample_block.c" \
        -I "$ROOT" \
        --unwind 20 --unwinding-assertions \
        --bounds-check --pointer-check \
        --div-by-zero-check --signed-overflow-check --conversion-check \
        || FAILED=1
fi

echo "== cbmc: SPSC ring =="
if need cbmc; then
    cbmc_check "SPSC ring" 132 \
        "$ROOT/formal/cbmc/spsc_ring.c" "$ROOT/domains/common/spsc_ring.c" \
        -I "$ROOT" -DND_SPSC_NO_ATOMICS \
        --unwind 32 --unwinding-assertions \
        --bounds-check --pointer-check \
        --div-by-zero-check --signed-overflow-check --conversion-check \
        || FAILED=1
fi

# The AMP slot is one cache line, so CBMC bit-blasts large struct copies.
# Each entry point is a separate proof to keep the SAT instance small; together
# they cover full/empty rejection, index wrap and the gate handshake.
# POLISH-2: the stable-head ring snapshot adds 21 properties (186 -> 207).
# INTERROGATE 2026-12-09 P2-F5: the warm-reset ring geometry validation adds
# 27 properties (207 -> 234).
# AUDIT-B1-SOC-IRQ: cache maintenance adds 45 properties (234 -> 279).
# B1-fix: slot value clean adds 4 properties (279 -> 283).
echo "== cbmc: AMP dual-core SPSC ring =="
if need cbmc; then
    cbmc_check "AMP SPSC full/empty" 283 \
        "$ROOT/formal/cbmc/amp_ipc_spsc.c" \
        "$ROOT/components/ipc/amp/dualcore.c" \
        -I "$ROOT" -DND_AMP_NO_ATOMICS --function check_full_empty \
        --unwind 9 \
        --bounds-check --pointer-check \
        --div-by-zero-check --signed-overflow-check --conversion-check \
        || FAILED=1
    cbmc_check "AMP SPSC wrap" 283 \
        "$ROOT/formal/cbmc/amp_ipc_spsc.c" \
        "$ROOT/components/ipc/amp/dualcore.c" \
        -I "$ROOT" -DND_AMP_NO_ATOMICS --function check_wrap \
        --unwind 9 \
        --bounds-check --pointer-check \
        --div-by-zero-check --signed-overflow-check --conversion-check \
        || FAILED=1
fi

echo "== cbmc: AMP mailbox boot and power gate =="
if need cbmc; then
    # POLISH-2: the gate request/ack handshake and the stable ring snapshot
    # add 31 properties (189 -> 220).
    # INTERROGATE 2026-12-09 P2-F1/F5: the idempotent request-gate branch and
    # the warm-reset validation add 27 properties (220 -> 247).
    # AUDIT-B1-SOC-IRQ: cache maintenance adds 45 properties (247 -> 292).
    # B1-fix: slot value clean adds 4 properties (292 -> 296).
    cbmc_check "AMP mailbox gate" 296 \
        "$ROOT/formal/cbmc/amp_ipc_mailbox.c" \
        "$ROOT/components/ipc/amp/dualcore.c" \
        -I "$ROOT" -DND_AMP_NO_ATOMICS --unwind 9 \
        --bounds-check --pointer-check \
        --div-by-zero-check --signed-overflow-check --conversion-check \
        || FAILED=1
fi

echo "== cbmc: AI model header and arena slicing =="
if need cbmc; then
    # A 128-byte signed model payload and the caller arena size are symbolic;
    # --unwind 5 covers the four-dimension tensor loops plus the paging step.
    cbmc_check "AI model header and arena slicing" 178 \
        "$ROOT/formal/cbmc/ai_model_header.c" \
        "$ROOT/components/ai/runner/model.c" \
        -I "$ROOT" \
        --nondet-static --unwind 5 --unwinding-assertions \
        --bounds-check --pointer-check \
        --div-by-zero-check --signed-overflow-check --conversion-check \
        || FAILED=1
fi

echo "== cbmc: GET block transfer state machine =="
if need cbmc; then
    # A symbolic total (1..4) and six symbolic next requests; --unwind 7 is
    # the first bound whose loop unwinding assertion holds. B-12 widened
    # next_block to 32 bits, which adds one pointer-dereference property in
    # same_view (250 -> 251).
    cbmc_check "GET block transfer state machine" 251 \
        "$ROOT/formal/cbmc/block_transfer.c" \
        "$ROOT/components/services/block_transfer/block_transfer.c" \
        -I "$ROOT" \
        --unwind 7 --unwinding-assertions \
        --bounds-check --pointer-check \
        --div-by-zero-check --signed-overflow-check --conversion-check \
        || FAILED=1
fi

flush_cbmc_checks

# Mutation negatives live in tools/check_formal_negatives.sh; the CI gate runs
# it next to this script so the proofs keep rejecting injected faults.

# TLA2TOOLS names the jar; CI downloads it to the runner temp. A local run
# may also leave it in formal/tla/ or /tmp (the jar is never committed).
TLA_JAR=""
for candidate in "${TLA2TOOLS:-}" "$ROOT/formal/tla/tla2tools.jar" \
    /tmp/tla2tools.jar /opt/formal/tla2tools.jar; do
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
    echo "== tla+: power sleep and brownout preemption =="
    java -XX:+UseParallelGC -cp "$TLA_JAR" tlc2.TLC -cleanup \
        -config "$ROOT/formal/tla/PowerSleep.cfg" \
        "$ROOT/formal/tla/PowerSleep.tla" || FAILED=1
    echo "== tla+: dual-core AMP mailbox and power gate =="
    java -XX:+UseParallelGC -cp "$TLA_JAR" tlc2.TLC -cleanup \
        -config "$ROOT/formal/tla/DualCoreIpc.cfg" \
        "$ROOT/formal/tla/DualCoreIpc.tla" || FAILED=1

    echo "== tla+: trace conformance replay against production C =="
    "$ROOT/tools/checks/check_tla_replay.sh" "--tla-jar=$TLA_JAR" || FAILED=1
else
    [ -n "$TLA_JAR" ] || echo "formal: missing TLA+ tools (TLA2TOOLS, formal/tla/tla2tools.jar or /tmp/tla2tools.jar)"
    MISSING=1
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
