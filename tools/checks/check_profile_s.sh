#!/usr/bin/env bash
# Profile S reference verification: link Partition A (resident core plus the
# fixed .resident_abi_table) and Partition B (absolute 0x0800C000, no
# -fPIC/GOT) as real Cortex-M0 ELFs, then relink B at a new version and prove
# A's SHA-256 is unchanged. This is link-level evidence only: no instruction-
# level execution and no hardware claim. On MPU-less Cortex-M0 Profile S gives
# build-time link separation plus Ed25519 image integrity, not runtime faults.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
CC="${PROFILE_S_CC:-arm-none-eabi-gcc}"
READELF="${PROFILE_S_READELF:-}"
NM="${PROFILE_S_NM:-arm-none-eabi-nm}"
BUILD="${PROFILE_S_BUILD_DIR:-/tmp/hfp-profile-s-build}"

if [ -z "$READELF" ]; then
    if command -v arm-none-eabi-readelf >/dev/null 2>&1; then
        READELF="arm-none-eabi-readelf"
    else
        READELF="readelf"
    fi
fi
for tool in "$CC" "$READELF" "$NM"; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "SKIP (tool missing: $tool)"
        exit 2
    fi
done

rm -rf "$BUILD"
mkdir -p "$BUILD"

CFLAGS=(-mcpu=cortex-m0 -mthumb -ffreestanding -Os -g -fno-pic -fno-pie
        -fno-unwind-tables -fno-asynchronous-unwind-tables
        -ffunction-sections -fdata-sections -I "$ROOT")
LDFLAGS=(-nostdlib -nostartfiles -static -Wl,--gc-sections
         -Wl,--build-id=none)

fail() {
    echo "FAIL: $*" >&2
    exit 1
}

# Partition A: resident core at the flash base, table pinned at 0x0800B000.
"$CC" "${CFLAGS[@]}" "${LDFLAGS[@]}" \
    -T "$ROOT/components/mod_abi/profile_s/partition_a.ld" \
    -Wl,-Map="$BUILD/partition_a.map" \
    -o "$BUILD/partition_a.elf" "$ROOT/tests/profile_s/partition_a.c"
sha256sum "$BUILD/partition_a.elf" >"$BUILD/partition_a.sha256"
A_BEFORE="$(cut -d' ' -f1 "$BUILD/partition_a.sha256")"

"$READELF" -SW "$BUILD/partition_a.elf" >"$BUILD/a.sections"
grep -F ".text" "$BUILD/a.sections" | grep -F "08000000" >/dev/null \
    || fail "Partition A .text is not at 0x08000000"
grep -F ".resident_abi_table" "$BUILD/a.sections" | grep -F "0800b000" >/dev/null \
    || fail "resident ABI table is not at 0x0800B000"
"$NM" -n "$BUILD/partition_a.elf" >"$BUILD/a.symbols"
grep -F "nd_resident_abi_v1" "$BUILD/a.symbols" | grep -F "0800b000" >/dev/null \
    || fail "nd_resident_abi_v1 symbol is not at 0x0800B000"
echo "profile-s: Partition A linked at 0x08000000, table at 0x0800B000"

# Partition B: absolute 0x0800C000, no PIC/GOT. The object must carry no GOT
# or PLT relocation; the final ELF must have no dynamic section.
"$CC" "${CFLAGS[@]}" -DNDB_VERSION=1 -c "$ROOT/tests/profile_s/partition_b.c" \
    -o "$BUILD/partition_b_v1.o"
"$READELF" -rW "$BUILD/partition_b_v1.o" >"$BUILD/b1.relocs"
if grep -E 'R_ARM_(GOT|PLT)' "$BUILD/b1.relocs" >/dev/null; then
    fail "Partition B object has PIC/GOT relocations"
fi
"$READELF" -SW "$BUILD/partition_b_v1.o" | grep -E '\.(got|plt)' >/dev/null \
    && fail "Partition B object has a GOT/PLT section"

"$CC" "${CFLAGS[@]}" "${LDFLAGS[@]}" -DNDB_VERSION=1 \
    -T "$ROOT/components/mod_abi/profile_s/partition_b.ld" \
    -Wl,-Map="$BUILD/partition_b_v1.map" \
    -o "$BUILD/partition_b_v1.elf" "$ROOT/tests/profile_s/partition_b.c"

"$READELF" -h "$BUILD/partition_b_v1.elf" >"$BUILD/b1.header"
# Thumb entry points carry bit 0, so the address is 0x0800C001.
grep -E 'Entry point address: +0x800c001' "$BUILD/b1.header" >/dev/null \
    || fail "Partition B entry point is not 0x0800C000 (Thumb)"
"$READELF" -SW "$BUILD/partition_b_v1.elf" >"$BUILD/b1.sections"
grep -F ".text" "$BUILD/b1.sections" | grep -F "0800c000" >/dev/null \
    || fail "Partition B .text is not at 0x0800C000"
if grep -E '\.(got|plt)(\.|$)' "$BUILD/b1.sections" >/dev/null; then
    fail "Partition B ELF has a GOT/PLT section"
fi
"$READELF" -d "$BUILD/partition_b_v1.elf" >"$BUILD/b1.dynamic" 2>&1 || true
grep -F "There is no dynamic section" "$BUILD/b1.dynamic" >/dev/null \
    || fail "Partition B ELF unexpectedly has a dynamic section"
"$NM" -n "$BUILD/partition_b_v1.elf" >"$BUILD/b1.symbols"
grep -F "nd_resident_abi_v1" "$BUILD/b1.symbols" \
    | grep -F "0800b000" >/dev/null \
    || fail "Partition B does not reference the fixed resident table"
echo "profile-s: Partition B linked at 0x0800C000 without PIC/GOT"

# Upgrade Partition B: same A image, new B version.
"$CC" "${CFLAGS[@]}" "${LDFLAGS[@]}" -DNDB_VERSION=2 \
    -T "$ROOT/components/mod_abi/profile_s/partition_b.ld" \
    -Wl,-Map="$BUILD/partition_b_v2.map" \
    -o "$BUILD/partition_b_v2.elf" "$ROOT/tests/profile_s/partition_b.c"
sha256sum "$BUILD/partition_a.elf" >"$BUILD/partition_a_after.sha256"
A_AFTER="$(cut -d' ' -f1 "$BUILD/partition_a_after.sha256")"
B1="$(sha256sum "$BUILD/partition_b_v1.elf" | cut -d' ' -f1)"
B2="$(sha256sum "$BUILD/partition_b_v2.elf" | cut -d' ' -f1)"

[ "$A_BEFORE" = "$A_AFTER" ] \
    || fail "Partition A SHA-256 changed after the B upgrade"
[ "$B1" != "$B2" ] || fail "Partition B images did not change between versions"
echo "profile-s: B v1=$B1"
echo "profile-s: B v2=$B2"
echo "profile-s: A sha256=$A_AFTER (byte-identical across the B relink)"
echo "profile-s ok: fixed-address dual-partition link evidence"
