/* Profile S reference Partition A: resident service table plus a minimal
 * resident entry. Built from components/mod_abi/profile_s/partition_a.ld. */
#include <stdint.h>

#include "components/mod_abi/nd_mod_abi.h"

static uint32_t a_read_energy(uint32_t obis)
{
    return obis + 1u;
}

static int32_t a_read_records(uint32_t record_off, uint16_t count,
                              uint32_t out_off, uint32_t out_len)
{
    return (int32_t)(record_off + (uint32_t)count + out_off + out_len);
}

static int32_t a_write_ledger(uint32_t src_off, uint32_t len)
{
    return (int32_t)(src_off ^ len);
}

static uint32_t a_module_state(uint16_t module_id)
{
    return (uint32_t)module_id;
}

static int32_t a_module_restart(uint16_t module_id)
{
    return (int32_t)module_id;
}

const nd_mod_abi_v1_t nd_resident_abi_v1
    __attribute__((section(".resident_abi_table"), used)) = {
    ND_MOD_ABI_MAGIC,
    (uint16_t)ND_MOD_ABI_MAJOR,
    (uint16_t)ND_MOD_ABI_MINOR,
    ND_MOD_ABI_ENTRY_COUNT,
    ND_MOD_ABI_CRC32,
    a_read_energy,
    a_read_records,
    a_write_ledger,
    a_module_state,
    a_module_restart
};

void partition_a_reset(void)
{
    for (;;) {
    }
}
