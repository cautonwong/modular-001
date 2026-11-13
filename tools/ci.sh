#!/usr/bin/env bash
# Compatibility wrapper. The canonical entry point is ../ci.sh.
set -euo pipefail
exec "$(cd "$(dirname "$0")/.." && pwd)/ci.sh" "$@"
