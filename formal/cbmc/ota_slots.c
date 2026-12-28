/*
 * Symbolic proof for the A/B OTA slot state machine: any candidate with a
 * lower security_counter than the confirmed slot is rejected without state
 * mutation, and any legal max_boot_attempts rolls an unconfirmed test slot
 * back to REVERTED on the confirmed slot after the allowed attempts.
 */
#include <stddef.h>
#include <stdint.h>

#include "components/storage/ota_slots/nd_ota_slots.c"

unsigned int nondet_uint(void);

static uint32_t nondet_uint32(void)
{
    return (uint32_t)nondet_uint();
}

static void check_anti_rollback(void)
{
    nd_ota_slots_storage_t storage;
    nd_ota_slots_t *ctx = nd_ota_slots_init(&storage);
    __CPROVER_assert(ctx != NULL, "ota context initializes");
    uint32_t confirmed_sec = nondet_uint32();
    __CPROVER_assert(nd_ota_slots_stage(ctx, 1u, nondet_uint32(),
                                        confirmed_sec, nondet_uint32()) == 0,
                     "symbolic confirmed image stages");
    __CPROVER_assert(nd_ota_slots_request_test(ctx, 2u) == 0,
                     "request_test accepts candidate");
    __CPROVER_assert(nd_ota_slots_boot_select(ctx) == 1,
                     "first boot selects pending test slot");
    __CPROVER_assert(nd_ota_slots_confirm(ctx) == 0,
                     "confirm promotes symbolic security counter");
    __CPROVER_assert(nd_ota_slots_confirmed_security_counter(ctx)
                         == confirmed_sec,
                     "confirmed security counter equals promoted image");
    uint32_t cand_sec = nondet_uint32();
    __CPROVER_assume(cand_sec < confirmed_sec);
    uint32_t version_before = 0u;
    uint32_t sec_before = 0u;
    uint32_t crc_before = 0u;
    uint8_t state_before = 0u;
    uint8_t active_before = (uint8_t)nd_ota_slots_active_slot(ctx);
    uint8_t confirmed_before = (uint8_t)nd_ota_slots_confirmed_slot(ctx);
    __CPROVER_assert(nd_ota_slots_slot_info(ctx, confirmed_before,
                                            &version_before, &sec_before,
                                            &crc_before, &state_before) == 0,
                     "confirmed slot info readable");
    __CPROVER_assert(nd_ota_slots_stage(ctx, 0u, nondet_uint32(), cand_sec,
                                        nondet_uint32()) == -1,
                     "candidate lower than confirmed counter is rejected");
    uint32_t version_after = 0u;
    uint32_t sec_after = 0u;
    uint32_t crc_after = 0u;
    uint8_t state_after = 0u;
    __CPROVER_assert(nd_ota_slots_slot_info(ctx, confirmed_before,
                                            &version_after, &sec_after,
                                            &crc_after, &state_after) == 0,
                     "confirmed slot info still readable");
    __CPROVER_assert(version_after == version_before
                         && sec_after == sec_before
                         && crc_after == crc_before
                         && state_after == state_before,
                     "rejected rollback attempt does not modify confirmed slot");
    __CPROVER_assert(nd_ota_slots_confirmed_security_counter(ctx)
                         == confirmed_sec,
                     "rejected rollback attempt does not lower counter");
    __CPROVER_assert((uint8_t)nd_ota_slots_active_slot(ctx) == active_before,
                     "rejected rollback attempt does not switch active slot");
    __CPROVER_assert((uint8_t)nd_ota_slots_confirmed_slot(ctx)
                         == confirmed_before,
                     "rejected rollback attempt does not switch confirmed slot");
}

static void check_auto_rollback(void)
{
    nd_ota_slots_storage_t storage;
    nd_ota_slots_t *ctx = nd_ota_slots_init(&storage);
    __CPROVER_assert(ctx != NULL, "rollback context initializes");
    uint32_t max_attempts = nondet_uint32();
    __CPROVER_assume(max_attempts >= 1u && max_attempts <= 4u);
    uint32_t cand_sec = nondet_uint32();
    __CPROVER_assert(nd_ota_slots_stage(ctx, 1u, nondet_uint32(), cand_sec,
                                        nondet_uint32()) == 0,
                     "candidate stages in slot 1");
    __CPROVER_assert(nd_ota_slots_request_test(ctx, (uint8_t)max_attempts) == 0,
                     "request_test accepts symbolic limit 1..4");
    int selected = -1;
    for (uint32_t step = 0u; step < 4u; step++) {
        if (step < max_attempts) {
            selected = nd_ota_slots_boot_select(ctx);
            if (step + 1u < max_attempts) {
                __CPROVER_assert(selected == 1,
                                 "pre-limit boot keeps test slot active");
            } else {
                __CPROVER_assert(selected == 0,
                                 "limit boot reverts to confirmed slot");
            }
        }
    }
    uint8_t state = 0u;
    __CPROVER_assert(nd_ota_slots_slot_info(ctx, 1u, NULL, NULL, NULL,
                                            &state) == 0,
                     "test slot info readable after rollback");
    __CPROVER_assert(state == ND_OTA_SLOT_REVERTED,
                     "unconfirmed test slot becomes REVERTED at limit");
    __CPROVER_assert(nd_ota_slots_active_slot(ctx) == 0,
                     "rollback switches active slot to original confirmed");
    __CPROVER_assert(nd_ota_slots_confirmed_slot(ctx) == 0,
                     "rollback keeps confirmed slot unchanged");
    __CPROVER_assert(nd_ota_slots_confirmed_security_counter(ctx) == 0u,
                     "rollback does not promote candidate security counter");
    __CPROVER_assert(nd_ota_slots_test_slot(ctx) == (int)ND_OTA_NO_SLOT,
                     "rollback clears pending test slot");
}

int main(void)
{
    check_anti_rollback();
    check_auto_rollback();
    return 0;
}
