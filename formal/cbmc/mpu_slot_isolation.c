/*
 * Bounded proof for the Profile M MPU slot table and fault containment.
 *
 * The harness includes the real arc_diag_node slot reservation (compiled with
 * the product.toml values) and links nd_mod_slot.c, so the proven objects are
 * the shipping ones. It proves:
 *   - every RBAR/RLAR pair is 32-byte aligned, enabled, covers exactly its
 *     reserved span and encodes code AP=0b11/XN=0 and data AP=0b01/XN=1, so
 *     unprivileged modules can fetch and write their own slots;
 *   - a write to the code slot or an execution from the data slot is denied
 *     by the decoded MPU permissions (out-of-slot addresses are not covered);
 *   - a fault event clears only the faulting slot's active bit, sets only its
 *     fault bit and leaves every other slot and the resident masks intact;
 *   - FAULTED only advances through RESTARTING back to ACTIVE;
 *   - an out-of-slot pointer, an inactive slot or a missing capability fails
 *     closed.
 */
#include <stddef.h>
#include <stdint.h>

#define ND_MOD_MAX_MODULES 4
#define ND_MOD_SLOT_FLASH_BASE 0x00040000u
#define ND_MOD_SLOT_FLASH_BYTES 65536u
#define ND_MOD_SLOT_RAM_BASE 0x20018000u
#define ND_MOD_SLOT_RAM_BYTES 8192u
#define ND_MOD_MPU_ALIGN_BYTES 32u

#include "components/mod_abi/nd_mod_slot.h"
#include "targets/edge_ai/arc_diag_node/core0/module_slots.c"

/* Real ARMv8-M MPU drivers with their MMIO windows redirected to mock word
 * arrays. Word indices are the published register offsets from MPU_BASE:
 * CTRL=1, RNR=2, RBAR=3, RLAR=4, MAIR0=12. */
#include "infra/soc/nxp/mcxn947/soc.h"

static volatile uint32_t mock_mcxn947_mpu[16];
static volatile uint32_t mock_mcxn947_scb_shcsr;

#undef ND_MCXN947_MPU_BASE
#define ND_MCXN947_MPU_BASE ((uintptr_t)(void *)mock_mcxn947_mpu)
#define ND_SCB_SHCSR mock_mcxn947_scb_shcsr
#include "infra/soc/nxp/mcxn947/mpu.c"

static volatile uint32_t mock_stm32u5_mpu[16];
#define ND_INFRA_SOC_ST_STM32U5_SOC_H
#define ND_STM32U5_MPU_BASE ((uintptr_t)(void *)mock_stm32u5_mpu)
#define ND_STM32U5_MPU_CTRL_ENABLE (1u << 0)
#define ND_STM32U5_MPU_CTRL_PRIVDEFENA (1u << 2)
#include "infra/soc/st/stm32u5/mpu.c"

#define ND_MPU_BASE_MASK 0xFFFFFFE0u

static uint32_t region_base(const nd_mpu_region_t *region)
{
    return region->rbar & ND_MPU_BASE_MASK;
}

static uint32_t region_last(const nd_mpu_region_t *region)
{
    return (region->rlar & ND_MPU_BASE_MASK) + (ND_MOD_MPU_ALIGN_BYTES - 1u);
}

static int region_contains(const nd_mpu_region_t *region, uint32_t address)
{
    return address >= region_base(region) && address <= region_last(region);
}

/* ARMv8-M AP[2:1]: 00 RW privileged-only, 01 RW any privilege, 10 RO
 * privileged-only, 11 RO any privilege. Modules run unprivileged, so their
 * slots must use 0b11 (code) and 0b01 (data). */
static uint32_t region_ap(const nd_mpu_region_t *region)
{
    return (region->rbar >> 1) & (uint32_t)3u;
}

static int region_writable(const nd_mpu_region_t *region)
{
    return region_ap(region) == 1u;
}

static int region_executable(const nd_mpu_region_t *region)
{
    return (region->rbar & (uint32_t)1u) == 0u;
}

static int region_enabled(const nd_mpu_region_t *region)
{
    return (region->rlar & (uint32_t)1u) != 0u;
}

static void prove_region_table(void)
{
    const nd_mpu_region_t *regions = nd_edge_ai_module_mpu_regions();
    uint32_t index;

    __CPROVER_assert(regions != NULL, "the region table is linked");
    __CPROVER_assert(nd_edge_ai_module_mpu_region_count()
                         == ND_MOD_MAX_MODULES * 2u,
                     "one RBAR/RLAR pair per slot");
    for (index = 0u; index < ND_MOD_MAX_MODULES; index++) {
        const nd_mpu_region_t *code = &regions[index * 2u];
        const nd_mpu_region_t *data = &regions[index * 2u + 1u];
        uint32_t flash_base = ND_MOD_SLOT_FLASH_BASE
                              + index * ND_MOD_SLOT_FLASH_BYTES;
        uint32_t ram_base = ND_MOD_SLOT_RAM_BASE
                            + index * ND_MOD_SLOT_RAM_BYTES;

        __CPROVER_assert(region_enabled(code), "code region enabled");
        __CPROVER_assert(region_enabled(data), "data region enabled");
        __CPROVER_assert(region_base(code) == flash_base,
                         "code region starts at the flash slot");
        __CPROVER_assert(region_base(data) == ram_base,
                         "data region starts at the RAM slot");
        __CPROVER_assert(region_base(code) % ND_MOD_MPU_ALIGN_BYTES == 0u,
                         "code region is MPU aligned");
        __CPROVER_assert(region_base(data) % ND_MOD_MPU_ALIGN_BYTES == 0u,
                         "data region is MPU aligned");
        __CPROVER_assert(region_contains(code, flash_base),
                         "code region covers the first flash byte");
        __CPROVER_assert(
            region_contains(code, flash_base + ND_MOD_SLOT_FLASH_BYTES - 1u),
            "code region covers the last flash byte");
        __CPROVER_assert(region_contains(data, ram_base),
                         "data region covers the first RAM byte");
        __CPROVER_assert(
            region_contains(data, ram_base + ND_MOD_SLOT_RAM_BYTES - 1u),
            "data region covers the last RAM byte");
        __CPROVER_assert(!region_contains(code,
                                         flash_base
                                         + ND_MOD_SLOT_FLASH_BYTES),
                         "a byte past the code slot is not covered");
        __CPROVER_assert(!region_contains(data,
                                         ram_base + ND_MOD_SLOT_RAM_BYTES),
                         "a byte past the data slot is not covered");
        __CPROVER_assert(region_ap(code) == 3u,
                         "code AP is 0b11 (RO at any privilege level)");
        __CPROVER_assert(region_ap(data) == 1u,
                         "data AP is 0b01 (RW at any privilege level)");
        __CPROVER_assert(region_executable(code) && !region_writable(code),
                         "code slot is read-only and executable");
        __CPROVER_assert(region_writable(data) && !region_executable(data),
                         "data slot is read-write and execute-never");
        /* Decoded MPU access check: an unprivileged module can fetch its code
         * slot and write its data slot, but a write to the code slot and an
         * execution from the data slot both fail. */
        __CPROVER_assert(region_contains(code, flash_base)
                             && region_executable(code),
                         "module fetch inside its code slot is allowed");
        __CPROVER_assert(region_contains(data, ram_base)
                             && region_writable(data),
                         "module write inside its data slot is allowed");
        __CPROVER_assert(!(region_contains(code, flash_base)
                           && region_writable(code)),
                         "out-of-permission write to the code slot is denied");
        __CPROVER_assert(!(region_contains(data, ram_base)
                           && region_executable(data)),
                         "execute from the data slot is denied");
    }
}

static void prove_fault_isolation(void)
{
    nd_mod_slot_table_t table;
    const nd_mod_slot_t *slots = nd_edge_ai_module_slots();
    uint32_t index;

    __CPROVER_assert(slots != NULL, "the slot table is linked");
    for (index = 0u; index < ND_MOD_MAX_MODULES; index++) {
        uint32_t bit = (uint32_t)1u << index;
        uint32_t other_active;
        int result;

        __CPROVER_assert(nd_mod_slot_table_init(
                             &table, slots,
                             nd_edge_ai_module_slot_count()) == 0,
                         "slot table binds without heap");
        __CPROVER_assert(nd_mod_slot_activate(&table, index) == 0,
                         "slot activates");
        __CPROVER_assert(nd_mod_slot_activate(&table, (index + 1u)
                                              % ND_MOD_MAX_MODULES) == 0,
                         "a second resident slot activates");
        other_active = table.active_mask & ~bit;

        result = nd_mod_slot_isolate(&table, index);
        __CPROVER_assert(result == 0, "the fault is accepted");
        __CPROVER_assert((table.active_mask & bit) == 0u,
                         "the faulting slot loses its active bit");
        __CPROVER_assert((table.fault_mask & bit) != 0u,
                         "the faulting slot becomes FAULTED");
        __CPROVER_assert((table.restart_mask & bit) == 0u,
                         "the faulting slot is not restarting yet");
        __CPROVER_assert((table.active_mask & ~bit) == other_active,
                         "the other resident slots keep their active bits");
        __CPROVER_assert((table.fault_mask & ~bit) == 0u,
                         "no other slot becomes faulted");
        __CPROVER_assert(nd_mod_slot_lifecycle(&table, index)
                             == ND_MOD_LIFECYCLE_FAULTED,
                         "the faulting slot is FAULTED");
        __CPROVER_assert(nd_mod_call_allowed(&table, index, 0u,
                                             ~(uint32_t)0u) == 0,
                         "a faulted slot accepts no syscall");

        /* Only an explicit restart may advance the faulted slot. */
        __CPROVER_assert(nd_mod_slot_event(&table, index,
                                           ND_MOD_EVENT_START) == 0,
                         "start on a faulted slot is a no-op");
        __CPROVER_assert(nd_mod_slot_lifecycle(&table, index)
                             == ND_MOD_LIFECYCLE_FAULTED,
                         "FAULTED is sticky until restart");
        __CPROVER_assert(nd_mod_slot_event(&table, index,
                                           ND_MOD_EVENT_RESTART) == 0,
                         "restart is accepted");
        __CPROVER_assert(nd_mod_slot_lifecycle(&table, index)
                             == ND_MOD_LIFECYCLE_RESTARTING,
                         "restart moves to RESTARTING");
        __CPROVER_assert((table.fault_mask & bit) == 0u
                             && (table.restart_mask & bit) != 0u,
                         "restart swaps the fault bit for the restart bit");
        __CPROVER_assert(nd_mod_call_allowed(&table, index, 0u,
                                             ~(uint32_t)0u) == 0,
                         "a restarting slot accepts no syscall");
        __CPROVER_assert(nd_mod_slot_event(&table, index,
                                           ND_MOD_EVENT_START) == 0,
                         "the reloaded slot activates");
        __CPROVER_assert(nd_mod_slot_lifecycle(&table, index)
                             == ND_MOD_LIFECYCLE_ACTIVE,
                         "the reloaded slot is ACTIVE");
    }
}

static void prove_transition_table(void)
{
    nd_mod_lifecycle_t state;
    nd_mod_event_t event;

    for (state = ND_MOD_LIFECYCLE_INACTIVE;
         state <= ND_MOD_LIFECYCLE_RESTARTING; state++) {
        for (event = ND_MOD_EVENT_START; event <= ND_MOD_EVENT_STOP;
             event++) {
            nd_mod_transition_t next = nd_mod_lifecycle_step(state, event);

            if (event == ND_MOD_EVENT_FAULT) {
                __CPROVER_assert(
                    next.state == ((state == ND_MOD_LIFECYCLE_ACTIVE
                                    || state == ND_MOD_LIFECYCLE_RESTARTING)
                                   ? ND_MOD_LIFECYCLE_FAULTED : state),
                    "FAULT only reaches FAULTED from a live slot");
            }
            if (event == ND_MOD_EVENT_RESTART
                && state != ND_MOD_LIFECYCLE_FAULTED) {
                __CPROVER_assert(next.state == state,
                                 "restart without a fault is a no-op");
            }
            if (next.effects == ND_MOD_EFFECT_ISOLATE) {
                __CPROVER_assert(event == ND_MOD_EVENT_FAULT
                                     && next.state
                                        == ND_MOD_LIFECYCLE_FAULTED,
                                 "ISOLATE is only the FAULT transition");
            }
        }
    }
}

static void prove_syscall_gate(void)
{
    nd_mod_slot_table_t table;
    uint32_t call_id;
    uint32_t granted;
    uintptr_t pointer;
    size_t length;
    const nd_mod_slot_t *slot;
    int allowed;
    int valid;

    __CPROVER_assert(nd_mod_slot_table_init(
                         &table, nd_edge_ai_module_slots(),
                         nd_edge_ai_module_slot_count()) == 0,
                     "slot table binds");
    __CPROVER_assert(nd_mod_slot_activate(&table, 0u) == 0,
                     "slot activates");
    slot = &nd_edge_ai_module_slots()[0];

    allowed = nd_mod_call_allowed(&table, 0u, call_id, granted);
    if (allowed) {
        __CPROVER_assert(call_id < ND_MOD_ABI_ENTRY_COUNT,
                         "an accepted call names a table entry");
        __CPROVER_assert((nd_mod_method_caps(call_id) & ~granted) == 0u,
                         "an accepted call is inside the granted ACL");
    }
    __CPROVER_assert(nd_mod_call_allowed(&table, 9u, call_id, granted) == 0,
                     "an out-of-range slot accepts no call");
    __CPROVER_assert(nd_mod_call_allowed(&table, 0u,
                                         ND_MOD_ABI_ENTRY_COUNT,
                                         ~(uint32_t)0u) == 0,
                     "an out-of-range call id fails closed");
    __CPROVER_assert(nd_mod_call_allowed(&table, 0u, 0u, 0u) == 0,
                     "a missing capability fails closed");
    __CPROVER_assert(nd_mod_call_allowed(&table, 0u, 0u,
                                         ND_CAP_METER_READ) == 1,
                     "the granted capability is accepted");

    valid = nd_mod_slot_ptr_valid(&table, 0u, pointer, length);
    if (valid) {
        __CPROVER_assert(pointer >= slot->ram_base,
                         "an accepted pointer is inside the slot");
        __CPROVER_assert(length <= (size_t)slot->ram_bytes,
                         "an accepted length fits the slot");
        __CPROVER_assert(pointer - slot->ram_base
                             <= (size_t)slot->ram_bytes - length,
                         "an accepted range cannot overflow");
    }
    __CPROVER_assert(nd_mod_slot_ptr_valid(&table, 0u, slot->ram_base,
                                           (size_t)slot->ram_bytes + 1u) == 0,
                     "an overlong range is rejected");
    __CPROVER_assert(nd_mod_slot_ptr_valid(&table, 0u, slot->ram_base - 1u,
                                           1u) == 0,
                     "an out-of-slot pointer is rejected");
}

static void prove_real_mpu_programming(void)
{
    static const nd_mpu_region_t code = { 0x00040006u, 0x0004FFE1u };
    static const nd_mpu_region_t data = { 0x20018003u, 0x20019FE1u };

    nd_mcxn947_mpu_setup();
    __CPROVER_assert(mock_mcxn947_mpu[1] == 5u,
                     "MCXN947 CTRL is word 1 and enables PRIVDEFENA");
    __CPROVER_assert(mock_mcxn947_mpu[5] == 0u,
                     "MCXN947 MAIR0 is not aliased onto word 5");
    __CPROVER_assert(mock_mcxn947_mpu[12] == 0xFFu,
                     "MCXN947 MAIR0 is word 12 with normal WBWA");
    __CPROVER_assert((mock_mcxn947_scb_shcsr & (1u << 16)) != 0u,
                     "MCXN947 enables MEMFAULTENA in SHCSR");

    nd_mpu_disable_slots(4u);
    __CPROVER_assert(mock_mcxn947_mpu[2] == 3u,
                     "MCXN947 RNR ends at the last cleared region");
    __CPROVER_assert(mock_mcxn947_mpu[3] == 0u
                         && mock_mcxn947_mpu[4] == 0u,
                     "MCXN947 disabled regions clear RBAR and RLAR");

    nd_mpu_select_slot(&code, &data, 4u);
    __CPROVER_assert(mock_mcxn947_mpu[1] == 5u,
                     "MCXN947 select re-enables the MPU");
    __CPROVER_assert(mock_mcxn947_mpu[2] == 1u,
                     "MCXN947 select selects region 1 last");
    __CPROVER_assert(mock_mcxn947_mpu[3] == data.rbar
                         && mock_mcxn947_mpu[4] == data.rlar,
                     "MCXN947 select programs data RBAR/RLAR");
    __CPROVER_assert(mock_mcxn947_mpu[12] == 0xFFu,
                     "MCXN947 select preserves MAIR0");

    nd_mpu_configure_slot(2u, &code, &data);
    __CPROVER_assert(mock_mcxn947_mpu[2] == 5u,
                     "MCXN947 configure slot 2 selects region 5 last");
    __CPROVER_assert(mock_mcxn947_mpu[3] == data.rbar
                         && mock_mcxn947_mpu[4] == data.rlar,
                     "MCXN947 configure programs the requested pair");

    nd_stm32u5_mpu_setup();
    __CPROVER_assert(mock_stm32u5_mpu[1] == 5u,
                     "STM32U5 CTRL is word 1 with ENABLE and PRIVDEFENA");
    __CPROVER_assert(mock_stm32u5_mpu[5] == 0u,
                     "STM32U5 MAIR0 is not aliased onto word 5");
    __CPROVER_assert(mock_stm32u5_mpu[12] == 0xFFu,
                     "STM32U5 MAIR0 is word 12 with normal WBWA");
    __CPROVER_assert(mock_stm32u5_mpu[2] == 1u,
                     "STM32U5 RNR holds the last programmed region");
    __CPROVER_assert(mock_stm32u5_mpu[3] == 0x08000010u,
                     "STM32U5 RBAR is word 3 with the flash base");
    __CPROVER_assert(mock_stm32u5_mpu[4] == 0x0803FFFFu,
                     "STM32U5 RLAR is word 4 with the flash limit");
}

int main(void)
{
    prove_region_table();
    prove_fault_isolation();
    prove_transition_table();
    prove_syscall_gate();
    prove_real_mpu_programming();
    return 0;
}
