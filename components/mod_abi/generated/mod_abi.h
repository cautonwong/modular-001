/* Native C11 versioned module ABI POD contract and capability ACL table. */
#ifndef ND_SCHEMA_MOD_ABI_H
#define ND_SCHEMA_MOD_ABI_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ND_MOD_ABI_MAGIC       (0x31444F4Du)
#define ND_MOD_ABI_MAJOR       (1u)
#define ND_MOD_ABI_MINOR       (0u)
#define ND_MOD_ABI_ENTRY_COUNT (5u)
#define ND_MOD_ABI_CRC32       (0xF2B15CD4u)
#define ND_MOD_FIXED_ADDR      ((uintptr_t)0x0800B000u) /* Profile S .resident_abi_table */

/* 32-bit Capability ACL masks (enforced at Profile M MPU syscall gate) */
#define ND_CAP_METER_READ ((uint32_t)(1u << 0u))
#define ND_CAP_LEDGER_WRITE ((uint32_t)(1u << 1u))
#define ND_CAP_DIAGNOSTICS ((uint32_t)(1u << 2u))
#define ND_CAP_MODULE_CONTROL ((uint32_t)(1u << 3u))

typedef struct {
    uint32_t magic;
    uint16_t abi_major;
    uint16_t abi_minor;
    uint32_t entry_count;
    uint32_t abi_crc32;
    uint32_t (*read_energy)(uint32_t obis); /* slot 0 */
    int32_t (*read_records)(uint32_t record_off, uint16_t count, uint32_t out_off, uint32_t out_len); /* slot 1 */
    int32_t (*write_ledger)(uint32_t src_off, uint32_t len); /* slot 2 */
    uint32_t (*module_state)(uint16_t module_id); /* slot 3 */
    int32_t (*module_restart)(uint16_t module_id); /* slot 4 */
} nd_mod_abi_t;

_Static_assert(offsetof(nd_mod_abi_t, magic) == 0u, "ABI magic must stay at offset 0");
_Static_assert(offsetof(nd_mod_abi_t, abi_major) == 4u, "abi_major must stay at offset 4");
_Static_assert(offsetof(nd_mod_abi_t, abi_minor) == 6u, "abi_minor must stay at offset 6");
_Static_assert(offsetof(nd_mod_abi_t, entry_count) == 8u, "entry_count must stay at offset 8");
_Static_assert(offsetof(nd_mod_abi_t, abi_crc32) == 12u, "abi_crc32 must stay at offset 12");

static const uint32_t k_mod_method_caps[5] = {
    (uint32_t)(ND_CAP_METER_READ), /* slot 0: read_energy */
    (uint32_t)(ND_CAP_METER_READ), /* slot 1: read_records */
    (uint32_t)(ND_CAP_LEDGER_WRITE), /* slot 2: write_ledger */
    (uint32_t)(ND_CAP_DIAGNOSTICS), /* slot 3: module_state */
    (uint32_t)(ND_CAP_MODULE_CONTROL), /* slot 4: module_restart */
};

static inline uint32_t nd_mod_method_caps(uint32_t slot) {
    return (slot < 5u) ? k_mod_method_caps[slot] : 0xFFFFFFFFu;
}

static inline bool nd_mod_ptr_in_slot(uintptr_t slot_base, size_t slot_size, uintptr_t ptr, size_t len) {
    if (len > slot_size || ptr < slot_base) {
        return false;
    }
    return (ptr - slot_base) <= (slot_size - len);
}

#ifdef __cplusplus
}
#endif

#endif /* ND_SCHEMA_MOD_ABI_H */
