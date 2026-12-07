#!/usr/bin/env bash
# Gate wrapper for the TLA+ trace conformance replay.
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
exec python3 "$root/formal/tla/replay/replay.py" "$@"
