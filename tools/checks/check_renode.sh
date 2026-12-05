#!/usr/bin/env bash
# Run the Renode assertion suites against the real stategrid_single and
# idis_single ARM ELFs.
#
# A missing Renode or .NET/mono runtime prints exactly
# `SKIP (tool missing: ...)` and exits 0 locally; --strict makes it nonzero.
# A suite that is skipped by Robot (for example because the stategrid ELF is
# still the GNU link-check image) is never reported as green: --strict fails.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
STRICT=0
ELF_DIR="${HFP_ELF_DIR:-$ROOT/build}"

while [ "$#" -gt 0 ]; do
    case "$1" in
        --strict) STRICT=1 ;;
        --elf-dir) shift; ELF_DIR="${1:-}" ;;
        --elf-dir=*) ELF_DIR="${1#*=}" ;;
        *) echo "renode: unknown argument: $1" >&2; exit 2 ;;
    esac
    shift
done

RENODE_BIN="${RENODE:-}"
if [ -z "$RENODE_BIN" ] && command -v renode >/dev/null 2>&1; then
    RENODE_BIN="$(command -v renode)"
fi
RENODE_TEST=""
RUNTIME=""
if [ -n "$RENODE_BIN" ] && [ -x "$RENODE_BIN" ]; then
    if command -v dotnet >/dev/null 2>&1 || command -v mono >/dev/null 2>&1 \
        || [ -x "$(dirname "$RENODE_BIN")/dotnet" ]; then
        RUNTIME=yes
    fi
    if [ -x "$(dirname "$RENODE_BIN")/renode-test" ]; then
        RENODE_TEST="$(dirname "$RENODE_BIN")/renode-test"
    elif command -v renode-test >/dev/null 2>&1; then
        RENODE_TEST="$(command -v renode-test)"
    fi
fi

MISSING=""
if [ -z "$RENODE_BIN" ]; then
    MISSING="renode executable"
elif [ ! -x "$RENODE_BIN" ]; then
    MISSING="executable renode at $RENODE_BIN"
elif [ -z "$RUNTIME" ]; then
    MISSING=".NET or mono runtime for Renode"
elif [ -z "$RENODE_TEST" ]; then
    MISSING="renode-test runner"
fi

if [ -n "$MISSING" ]; then
    echo "SKIP (tool missing: $MISSING)"
    if [ "$STRICT" -eq 1 ]; then
        exit 1
    fi
    exit 0
fi

IDIS_ELF="${HFP_IDIS_ELF:-}"
STAGEGRID_ELF="${HFP_STAGEGRID_ELF:-}"
if [ -z "$IDIS_ELF" ]; then
    IDIS_ELF="$(find "$ELF_DIR" -type f -name 'idis_baremetal_poll.elf' -print -quit 2>/dev/null || true)"
fi
if [ -z "$IDIS_ELF" ]; then
    IDIS_ELF="$(find "$ELF_DIR" -type f -name 'idis_*.elf' -print -quit 2>/dev/null || true)"
fi
if [ -z "$STAGEGRID_ELF" ]; then
    STAGEGRID_ELF="$(find "$ELF_DIR" -type f -name 'stategrid_single-port-bindings.elf' -print -quit 2>/dev/null || true)"
fi
if [ -z "$STAGEGRID_ELF" ]; then
    STAGEGRID_ELF="$(find "$ELF_DIR" -type f -name '*stategrid*.elf' -print -quit 2>/dev/null || true)"
fi

if [ -z "$IDIS_ELF" ] || [ -z "$STAGEGRID_ELF" ]; then
    echo "FAIL (ELF missing: idis=${IDIS_ELF:-none} stategrid=${STAGEGRID_ELF:-none} under $ELF_DIR)"
    exit 1
fi

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
FAILED=0
SKIPPED=0
for SUITE in wcet lptim watchdog power_cut; do
    LOG="$WORK/$SUITE.log"
    set +e
    "$RENODE_TEST" --variable "IDIS_ELF:$IDIS_ELF" \
        --variable "STAGEGRID_ELF:$STAGEGRID_ELF" \
        "$ROOT/tests/renode/$SUITE.robot" >"$LOG" 2>&1
    RESULT=$?
    set -e
    cat "$LOG"
    if [ "$RESULT" -ne 0 ]; then
        echo "FAIL (suite failed: $SUITE)"
        FAILED=1
    elif grep -E '\| *SKIP *\|' "$LOG" >/dev/null; then
        echo "SKIP (suite skipped: $SUITE)"
        SKIPPED=1
    fi
done

if [ "$FAILED" -ne 0 ]; then
    echo "renode: FAILED"
    exit 1
fi
if [ "$SKIPPED" -ne 0 ]; then
    if [ "$STRICT" -eq 1 ]; then
        echo "renode: skipped suites in strict mode"
        exit 1
    fi
    echo "renode: SKIPPED"
    exit 0
fi
echo "renode: ok"
