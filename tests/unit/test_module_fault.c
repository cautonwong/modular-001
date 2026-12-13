#include "unity.h"

#include <stddef.h>
#include <stdint.h>

#include "components/mod_abi/nd_mod_slot.h"
#include "module_slots.h"

/* The expected values below come from product.toml [modules] and the
 * ARMv8-M MPU register layout, not from the implementation output. */
#define ND_TEST_SLOT_COUNT 4u
#define ND_TEST_FLASH_BASE 0x00040000u
#define ND_TEST_FLASH_BYTES 65536u
#define ND_TEST_RAM_BASE 0x20018000u
#define ND_TEST_RAM_BYTES 8192u
#define ND_TEST_ALIGN 32u

static uint32_t region_base(const nd_mpu_region_t *region)
{
    return region->rbar & 0xFFFFFFE0u;
}

static uint32_t region_last(const nd_mpu_region_t *region)
{
    return (region->rlar & 0xFFFFFFE0u) + (ND_TEST_ALIGN - 1u);
}

static int region_covers(const nd_mpu_region_t *region, uintptr_t address)
{
    uint32_t value = (uint32_t)address;

    return value >= region_base(region) && value <= region_last(region);
}

/* ARMv8-M AP[2:1]: 00 RW privileged-only, 01 RW any privilege, 10 RO
 * privileged-only, 11 RO any privilege. Module code runs unprivileged, so a
 * slot is writable by it only at AP=0b01. XN bit 0 denies execution; RLAR EN
 * bit 0 enables the region. */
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

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_slot_reservation_matches_product(void)
{
    const nd_mod_slot_t *slots = nd_edge_ai_module_slots();
    uint32_t index;

    TEST_ASSERT_NOT_NULL(slots);
    TEST_ASSERT_EQUAL_UINT32(ND_TEST_SLOT_COUNT,
                             nd_edge_ai_module_slot_count());
    for (index = 0u; index < ND_TEST_SLOT_COUNT; index++) {
        TEST_ASSERT_EQUAL_UINT32(ND_TEST_FLASH_BASE
                                 + index * ND_TEST_FLASH_BYTES,
                                 (uint32_t)slots[index].flash_base);
        TEST_ASSERT_EQUAL_UINT32(ND_TEST_FLASH_BYTES,
                                 slots[index].flash_bytes);
        TEST_ASSERT_EQUAL_UINT32(ND_TEST_RAM_BASE
                                 + index * ND_TEST_RAM_BYTES,
                                 (uint32_t)slots[index].ram_base);
        TEST_ASSERT_EQUAL_UINT32(ND_TEST_RAM_BYTES, slots[index].ram_bytes);
    }
}

static void test_mpu_regions_are_aligned_and_typed(void)
{
    const nd_mpu_region_t *regions = nd_edge_ai_module_mpu_regions();
    uint32_t index;

    TEST_ASSERT_NOT_NULL(regions);
    TEST_ASSERT_EQUAL_UINT32(ND_TEST_SLOT_COUNT * 2u,
                             nd_edge_ai_module_mpu_region_count());
    for (index = 0u; index < ND_TEST_SLOT_COUNT; index++) {
        const nd_mpu_region_t *code = &regions[index * 2u];
        const nd_mpu_region_t *data = &regions[index * 2u + 1u];
        uint32_t flash_base = ND_TEST_FLASH_BASE
                              + index * ND_TEST_FLASH_BYTES;
        uint32_t ram_base = ND_TEST_RAM_BASE + index * ND_TEST_RAM_BYTES;

        TEST_ASSERT_EQUAL_UINT32(0u, region_base(code) % ND_TEST_ALIGN);
        TEST_ASSERT_EQUAL_UINT32(0u, region_base(data) % ND_TEST_ALIGN);
        TEST_ASSERT_EQUAL_UINT32(flash_base, region_base(code));
        TEST_ASSERT_EQUAL_UINT32(ram_base, region_base(data));
        TEST_ASSERT_EQUAL_UINT32(
            ((flash_base + ND_TEST_FLASH_BYTES - 1u) & 0xFFFFFFE0u) | 1u,
            code->rlar);
        TEST_ASSERT_EQUAL_UINT32(
            ((ram_base + ND_TEST_RAM_BYTES - 1u) & 0xFFFFFFE0u) | 1u,
            data->rlar);
        TEST_ASSERT_TRUE(region_enabled(code));
        TEST_ASSERT_TRUE(region_enabled(data));
        TEST_ASSERT_EQUAL_UINT32(3u, region_ap(code));
        TEST_ASSERT_EQUAL_UINT32(1u, region_ap(data));
        TEST_ASSERT_TRUE(region_executable(code));
        TEST_ASSERT_FALSE(region_writable(code));
        TEST_ASSERT_FALSE(region_executable(data));
        TEST_ASSERT_TRUE(region_writable(data));
        TEST_ASSERT_TRUE(region_covers(code, flash_base));
        TEST_ASSERT_TRUE(region_covers(code,
                                       flash_base + ND_TEST_FLASH_BYTES - 1u));
        TEST_ASSERT_FALSE(region_covers(code,
                                        flash_base + ND_TEST_FLASH_BYTES));
    }
}

static void test_out_of_slot_and_execute_never_fail_closed(void)
{
    const nd_mpu_region_t *regions = nd_edge_ai_module_mpu_regions();
    const nd_mpu_region_t *code = &regions[0];
    const nd_mpu_region_t *data = &regions[1];
    uint32_t flash_base = ND_TEST_FLASH_BASE;
    uint32_t ram_base = ND_TEST_RAM_BASE;

    /* A module may only write its data slot; the code slot is read-only. */
    TEST_ASSERT_TRUE(region_covers(data, ram_base));
    TEST_ASSERT_TRUE(region_writable(data));
    TEST_ASSERT_TRUE(region_covers(code, flash_base));
    TEST_ASSERT_FALSE(region_writable(code));
    TEST_ASSERT_TRUE(region_writable(data));
    /* Executing from the data slot is blocked by XN. */
    TEST_ASSERT_FALSE(region_executable(data));
    TEST_ASSERT_TRUE(region_executable(code));
    /* One byte outside either slot is not covered. */
    TEST_ASSERT_FALSE(region_covers(data, ram_base + ND_TEST_RAM_BYTES));
    TEST_ASSERT_FALSE(region_covers(code, flash_base - 1u));
}

static void test_fault_isolates_only_the_faulting_slot(void)
{
    nd_mod_slot_table_t table;
    uint32_t before;

    TEST_ASSERT_EQUAL_INT(0, nd_mod_slot_table_init(
        &table, nd_edge_ai_module_slots(), nd_edge_ai_module_slot_count()));
    TEST_ASSERT_EQUAL_INT(0, nd_mod_slot_activate(&table, 0u));
    TEST_ASSERT_EQUAL_INT(0, nd_mod_slot_activate(&table, 1u));
    TEST_ASSERT_EQUAL_UINT32(3u, nd_mod_slot_active_mask(&table));
    before = nd_mod_slot_active_mask(&table) & ~(uint32_t)1u;

    /* MemManage path: slot 0 faults. Only its active bit clears. */
    TEST_ASSERT_EQUAL_INT(0, nd_mod_slot_isolate(&table, 0u));
    TEST_ASSERT_EQUAL_UINT32(0u, table.active_mask & 1u);
    TEST_ASSERT_EQUAL_UINT32(1u, table.fault_mask & 1u);
    TEST_ASSERT_EQUAL_UINT32(0u, table.restart_mask & 1u);
    TEST_ASSERT_EQUAL_UINT32(before, table.active_mask & ~(uint32_t)1u);
    TEST_ASSERT_EQUAL_INT(ND_MOD_LIFECYCLE_FAULTED,
                          nd_mod_slot_lifecycle(&table, 0u));
    TEST_ASSERT_EQUAL_INT(ND_MOD_LIFECYCLE_ACTIVE,
                          nd_mod_slot_lifecycle(&table, 1u));

    /* A faulted slot accepts no syscall; a missing capability also fails. */
    TEST_ASSERT_EQUAL_INT(0, nd_mod_call_allowed(
        &table, 0u, 0u, ND_CAP_METER_READ));
    TEST_ASSERT_EQUAL_INT(1, nd_mod_call_allowed(
        &table, 1u, 0u, ND_CAP_METER_READ));
    TEST_ASSERT_EQUAL_INT(0, nd_mod_call_allowed(&table, 1u, 0u, 0u));
    TEST_ASSERT_EQUAL_INT(0, nd_mod_call_allowed(
        &table, 1u, ND_MOD_ABI_ENTRY_COUNT, ND_CAP_METER_READ));

    /* Restart moves FAULTED -> RESTARTING, then START re-activates. */
    TEST_ASSERT_EQUAL_INT(0, nd_mod_slot_event(
        &table, 0u, ND_MOD_EVENT_RESTART));
    TEST_ASSERT_EQUAL_INT(ND_MOD_LIFECYCLE_RESTARTING,
                          nd_mod_slot_lifecycle(&table, 0u));
    TEST_ASSERT_EQUAL_UINT32(0u, table.fault_mask & 1u);
    TEST_ASSERT_EQUAL_UINT32(1u, table.restart_mask & 1u);
    TEST_ASSERT_EQUAL_INT(0, nd_mod_slot_event(&table, 0u, ND_MOD_EVENT_START));
    TEST_ASSERT_EQUAL_INT(ND_MOD_LIFECYCLE_ACTIVE,
                          nd_mod_slot_lifecycle(&table, 0u));
    TEST_ASSERT_EQUAL_UINT32(1u, table.active_mask & 1u);

    /* Unloading slot 1 clears only its own masks. */
    TEST_ASSERT_EQUAL_INT(0, nd_mod_slot_deactivate(&table, 1u));
    TEST_ASSERT_EQUAL_UINT32(0u, table.active_mask & 2u);
    TEST_ASSERT_EQUAL_UINT32(1u, table.active_mask & 1u);
}

static void test_invalid_indexes_and_pointers_fail_closed(void)
{
    nd_mod_slot_table_t table;
    uint32_t before;
    const nd_mod_slot_t *slot = &nd_edge_ai_module_slots()[1];

    TEST_ASSERT_EQUAL_INT(0, nd_mod_slot_table_init(
        &table, nd_edge_ai_module_slots(), nd_edge_ai_module_slot_count()));
    TEST_ASSERT_EQUAL_INT(0, nd_mod_slot_activate(&table, 1u));
    before = table.active_mask;

    TEST_ASSERT_EQUAL_INT(-1, nd_mod_slot_event(
        &table, ND_TEST_SLOT_COUNT, ND_MOD_EVENT_FAULT));
    TEST_ASSERT_EQUAL_INT(-1, nd_mod_slot_isolate(&table, 9u));
    TEST_ASSERT_EQUAL_UINT32(before, table.active_mask);
    TEST_ASSERT_EQUAL_UINT32(0u, table.fault_mask);
    TEST_ASSERT_EQUAL_INT(ND_MOD_LIFECYCLE_INACTIVE,
                          nd_mod_slot_lifecycle(&table, 9u));

    /* The whole RAM slot is valid; one byte past it is not. */
    TEST_ASSERT_EQUAL_INT(1, nd_mod_slot_ptr_valid(
        &table, 1u, slot->ram_base, (size_t)slot->ram_bytes));
    TEST_ASSERT_EQUAL_INT(0, nd_mod_slot_ptr_valid(
        &table, 1u, slot->ram_base, (size_t)slot->ram_bytes + 1u));
    TEST_ASSERT_EQUAL_INT(0, nd_mod_slot_ptr_valid(
        &table, 1u, slot->ram_base - 1u, 1u));
    TEST_ASSERT_EQUAL_INT(0, nd_mod_slot_ptr_valid(
        &table, 9u, slot->ram_base, 1u));

    TEST_ASSERT_EQUAL_INT(-1, nd_mod_slot_table_init(NULL, NULL, 0u));
    TEST_ASSERT_EQUAL_INT(0, nd_mod_call_allowed(NULL, 0u, 0u, 0xFFFFFFFFu));
    TEST_ASSERT_EQUAL_INT(0, nd_mod_slot_ptr_valid(NULL, 0u, 0u, 0u));
    TEST_ASSERT_EQUAL_UINT32(0u, nd_mod_slot_active_mask(NULL));
    TEST_ASSERT_EQUAL_INT(ND_MOD_LIFECYCLE_INACTIVE,
                          nd_mod_slot_lifecycle(NULL, 0u));
}

static void test_fault_without_active_slot_is_a_noop(void)
{
    nd_mod_slot_table_t table;

    TEST_ASSERT_EQUAL_INT(0, nd_mod_slot_table_init(
        &table, nd_edge_ai_module_slots(), nd_edge_ai_module_slot_count()));
    TEST_ASSERT_EQUAL_INT(0, nd_mod_slot_event(
        &table, 0u, ND_MOD_EVENT_FAULT));
    TEST_ASSERT_EQUAL_UINT32(0u, table.active_mask);
    TEST_ASSERT_EQUAL_UINT32(0u, table.fault_mask);
    TEST_ASSERT_EQUAL_UINT32(0u, table.restart_mask);
    TEST_ASSERT_EQUAL_INT(ND_MOD_LIFECYCLE_INACTIVE,
                          nd_mod_slot_lifecycle(&table, 0u));
}

/* The exception return must land on the recovery PC in Thumb state, not the
 * faulting instruction, and a corrupt frame must be refused. */
static void test_fault_frame_rewrite_targets_the_recovery_pc(void)
{
    uint32_t frame[8] = { 0x11u, 0x22u, 0x33u, 0x44u, 0x55u, 0x66u,
                          0xDEADBEEFu, 0x00000001u };
    uint32_t misaligned[8] = { 0 };

    TEST_ASSERT_EQUAL_INT(0, nd_mod_fault_rewrite_pc(frame, 0x00001235u));
    /* Stacked PC carries no Thumb bit; xPSR.T is forced on and the other
     * xPSR flags are preserved. */
    TEST_ASSERT_EQUAL_HEX32(0x00001234u, frame[6]);
    TEST_ASSERT_EQUAL_HEX32(0x01000001u, frame[7]);
    TEST_ASSERT_EQUAL_INT(-1, nd_mod_fault_rewrite_pc(NULL, 0u));
    TEST_ASSERT_EQUAL_INT(-1, nd_mod_fault_rewrite_pc(
                                 (uint32_t *)((uint8_t *)misaligned + 1u),
                                 0u));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_slot_reservation_matches_product);
    RUN_TEST(test_mpu_regions_are_aligned_and_typed);
    RUN_TEST(test_out_of_slot_and_execute_never_fail_closed);
    RUN_TEST(test_fault_isolates_only_the_faulting_slot);
    RUN_TEST(test_invalid_indexes_and_pointers_fail_closed);
    RUN_TEST(test_fault_without_active_slot_is_a_noop);
    RUN_TEST(test_fault_frame_rewrite_targets_the_recovery_pc);
    return UNITY_END();
}
