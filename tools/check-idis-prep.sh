#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="${1:-/tmp/idis-prep-build}"

cd "$ROOT"

cmake -S tests -B "$BUILD" -G Ninja
cmake --build "$BUILD"
ctest --test-dir "$BUILD" --output-on-failure
python3 tools/check_components.py
python3 tools/check_domain_contracts.py
./tools/check-layers.sh
