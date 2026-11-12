#!/usr/bin/env bash
# Full local verification. Run from any directory; never pushes anything.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
build="${root}/build"

cmake -S "${root}/tests" -B "${build}" -G Ninja
cmake --build "${build}"
ctest --test-dir "${build}" --output-on-failure

python3 "${root}/tools/legacy_baseline.py"
python3 "${root}/tools/check-firmware-link.py" --product meter_electricity_single_phase_cn
"${root}/tools/check-arm.sh"
python3 "${root}/tools/check_layers.py"
python3 "${root}/tools/check_components.py"
python3 "${root}/tools/check_instance_boundary.py"
"${root}/tools/check-persistence.sh"
python3 "${root}/tools/check_mbase_access.py"
python3 "${root}/tools/gen_meter_record.py" --check
python3 "${root}/tools/check_platform_boundary.py"
python3 "${root}/tools/product_manifest.py" --check-all
