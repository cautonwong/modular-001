#!/usr/bin/env bash
# Compile-check the core legacy target with arm-none-eabi-gcc.
#
set -uo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
includes=(
    -I "$root"
    -I "$root/components/core/types"
    -I "$root/targets/metering/stategrid_single"
    -I "$root/targets/metering/stategrid_single/app"
    -I "$root/targets/metering/stategrid_single/protocol645"
    -I "$root/components/protocol/dl645"
    -I "$root/components/protocol/dl698"
    -I "$root/targets/metering/stategrid_single/board"
    -I "$root/infra/soc/v85xxp/v8500"
    -I "$root/infra/third_party/arm/cmsis"
    -I "$root/infra/soc/v85xxp/v8500/vendor"
    -I "$root/infra/soc/v85xxp/v8500/vendor/Lib_Driver/inc"
    -I "$root/domains/common/display/legacy"
    -I "$root/targets/metering/stategrid_single/tools/app_resource_tool"
    -I "$root/targets/metering/stategrid_single/app/apps"
)
# -w keeps vendor noise down. The explicit -Werror flag still promotes
# implicit declarations, which are defects even in legacy code.
flags=(-std=gnu11 -mcpu=cortex-m0 -mthumb -ffreestanding -w
       -Werror=implicit-function-declaration -fpermissive "${includes[@]}")

files=(
    components/core/utils/utils.c
    targets/metering/stategrid_single/app/uart_timeout_adapter.c
    components/core/utils/rtc.c
    targets/metering/stategrid_single/app/events/event_engine.c
    targets/metering/stategrid_single/app/freeze/freeze_engine.c
    targets/metering/stategrid_single/app/metering/energy_engine.c
    targets/metering/stategrid_single/app/tariff/tariff_engine.c
    targets/metering/stategrid_single/app/metering/runstatus.c
    targets/metering/stategrid_single/app/metering/static_checksum.c
    targets/metering/stategrid_single/tools/app_resource_tool/resource_tool.c
    targets/metering/stategrid_single/app/apps/app_meter_base_entry.c
    targets/metering/stategrid_single/app/metering_energy_adapter.c
    components/profiles/stategrid_single/persistence/legacy_energy_codec.c
    components/profiles/stategrid_single/persistence/legacy_energy_store.c
    targets/metering/stategrid_single/app/relay_control_adapter.c
    targets/metering/stategrid_single/app/record_storage_adapter.c
    targets/metering/stategrid_single/app/display_control_adapter.c
    targets/metering/stategrid_single/app/stategrid_meter_entry.c
    targets/metering/stategrid_single/app/stategrid_context.c
    targets/metering/stategrid_single/app/tariff_lookup.c
    targets/metering/stategrid_single/app/tariff_lookup_eeprom.c
)

errors="$(mktemp)"
status=0
for rel in "${files[@]}"; do
    if arm-none-eabi-gcc "${flags[@]}" -c "$root/$rel" -o /dev/null 2>"$errors"; then
        echo "OK   $rel"
    else
        echo "FAIL $rel"
        head -3 "$errors"
        status=1
    fi
done
rm -f "$errors"
if ! python3 "$root/tools/checks/check_components.py"; then
    status=1
fi
if ! python3 "$root/tools/checks/check_platform_boundary.py"; then
    status=1
fi
if ! python3 "$root/tools/checks/check_externs.py"; then
    status=1
fi
exit "$status"
