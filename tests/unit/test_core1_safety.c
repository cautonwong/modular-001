#include "unity.h"

#include <stdint.h>

#include "targets/energy_control/bms_pcs_dualcore/core1/protection.h"

void setUp(void) {}
void tearDown(void) {}

static void test_hw_trip_latches_lockout_without_auto_reclose(void)
{
    protection_t protection;
    int events;

    protection_init(&protection, 60000u);
    events = protection_step(&protection, 0u, 70000);
    TEST_ASSERT_TRUE((events & PROTECTION_TRIPPED) != 0);
    TEST_ASSERT_TRUE((events & PROTECTION_LOCKOUT) != 0);
    TEST_ASSERT_EQUAL_UINT8(1u, protection_locked_out(&protection));
    TEST_ASSERT_EQUAL_UINT8(ND_LOAD_REMOTE_OFF,
                            load_control_command(protection.load));

    events = protection_step(&protection, 1u, 1000);
    TEST_ASSERT_EQUAL_INT(0, events & PROTECTION_RECOVERED);
    TEST_ASSERT_EQUAL_UINT8(1u, protection_tripped(&protection));
    TEST_ASSERT_EQUAL_UINT8(1u, protection_locked_out(&protection));
    TEST_ASSERT_EQUAL_UINT8(ND_LOAD_REMOTE_OFF,
                            load_control_command(protection.load));
}

static void test_lease_gates_commands_and_clears_lockout(void)
{
    protection_t protection;
    nd_act_lease_t lease = {0};

    protection_init(&protection, 60000u);
    (void)protection_step(&protection, 0u, 70000);
    (void)protection_step(&protection, 1u, 1000);

    TEST_ASSERT_EQUAL_INT(ND_ACT_REFUSAL_LEASE,
                          protection_command(&protection, ND_ACT_CMD_TRIP_RESET,
                                             NULL, 10u));
    TEST_ASSERT_EQUAL_INT(0, nd_act_lease_arm(&lease, 7u, 5u, 10u));
    TEST_ASSERT_EQUAL_INT(1, nd_act_lease_valid(&lease, 10u));
    TEST_ASSERT_EQUAL_INT(ND_ACT_REFUSAL_LOCKOUT,
                          protection_command(&protection, ND_ACT_CMD_LOAD_ON,
                                             &lease, 10u));
    TEST_ASSERT_EQUAL_INT(ND_ACT_REFUSAL_NONE,
                          protection_command(&protection, ND_ACT_CMD_TRIP_RESET,
                                             &lease, 10u));
    TEST_ASSERT_EQUAL_UINT8(0u, protection_locked_out(&protection));
    TEST_ASSERT_EQUAL_UINT8(0u, protection_tripped(&protection));
    TEST_ASSERT_EQUAL_UINT8(ND_LOAD_REMOTE_OFF,
                            load_control_command(protection.load));
    TEST_ASSERT_EQUAL_INT(ND_ACT_REFUSAL_NONE,
                          protection_command(&protection, ND_ACT_CMD_LOAD_ON,
                                             &lease, 11u));
    TEST_ASSERT_EQUAL_UINT8(ND_ACT_CMD_LOAD_ON,
                            protection_active_command(&protection));
    TEST_ASSERT_EQUAL_UINT8(ND_LOAD_REMOTE_ON,
                            load_control_command(protection.load));
    TEST_ASSERT_EQUAL_INT(0, nd_act_lease_renew(&lease, 7u, 12u));
    TEST_ASSERT_EQUAL_INT(-1, nd_act_lease_renew(&lease, 8u, 12u));
}

static void test_priority_preemption_and_emergency_stop(void)
{
    protection_t protection;
    nd_act_lease_t lease = {0};

    protection_init(&protection, 60000u);
    TEST_ASSERT_EQUAL_INT(0, nd_act_lease_arm(&lease, 3u, 100u, 10u));
    TEST_ASSERT_EQUAL_INT(ND_ACT_REFUSAL_NONE,
                          protection_command(&protection, ND_ACT_CMD_DERATE,
                                             &lease, 10u));
    TEST_ASSERT_EQUAL_UINT8(ND_ACT_CMD_DERATE,
                            protection_active_command(&protection));
    TEST_ASSERT_EQUAL_INT(ND_ACT_REFUSAL_NONE,
                          protection_command(&protection, ND_ACT_CMD_LOAD_ON,
                                             &lease, 10u));
    TEST_ASSERT_EQUAL_UINT8(ND_ACT_CMD_LOAD_ON,
                            protection_active_command(&protection));
    TEST_ASSERT_EQUAL_INT(ND_ACT_REFUSAL_PRIORITY,
                          protection_command(&protection, ND_ACT_CMD_DERATE,
                                             &lease, 10u));
    TEST_ASSERT_EQUAL_INT(ND_ACT_REFUSAL_NONE,
                          protection_command(&protection,
                                             ND_ACT_CMD_EMERGENCY_STOP, NULL,
                                             11u));
    TEST_ASSERT_EQUAL_UINT8(0u, protection_active_command(&protection));
    TEST_ASSERT_EQUAL_UINT8(1u, protection_estop_active(&protection));
    TEST_ASSERT_EQUAL_UINT8(1u, protection_locked_out(&protection));
    TEST_ASSERT_EQUAL_UINT8(ND_LOAD_REMOTE_OFF,
                            load_control_command(protection.load));
    TEST_ASSERT_EQUAL_INT(ND_ACT_REFUSAL_LOCKOUT,
                          protection_command(&protection, ND_ACT_CMD_LOAD_ON,
                                             &lease, 11u));
}

static void test_lease_expiry_is_deadman_trip(void)
{
    protection_t protection;
    nd_act_lease_t lease = {0};
    int events;

    protection_init(&protection, 60000u);
    TEST_ASSERT_EQUAL_INT(0, nd_act_lease_arm(&lease, 4u, 5u, 10u));
    TEST_ASSERT_EQUAL_INT(ND_ACT_REFUSAL_NONE,
                          protection_command(&protection, ND_ACT_CMD_LOAD_ON,
                                             &lease, 10u));
    TEST_ASSERT_EQUAL_UINT8(ND_ACT_CMD_LOAD_ON,
                            protection_active_command(&protection));
    events = protection_step(&protection, 16u, 1000);
    TEST_ASSERT_TRUE((events & PROTECTION_TRIPPED) != 0);
    TEST_ASSERT_TRUE((events & PROTECTION_LOCKOUT) != 0);
    TEST_ASSERT_EQUAL_UINT8(0u, protection_active_command(&protection));
    TEST_ASSERT_EQUAL_UINT8(1u, protection_locked_out(&protection));
    TEST_ASSERT_EQUAL_UINT8(ND_LOAD_REMOTE_OFF,
                            load_control_command(protection.load));
    TEST_ASSERT_EQUAL_INT(ND_ACT_REFUSAL_LEASE_EXPIRED,
                          protection_command(&protection, ND_ACT_CMD_TRIP_RESET,
                                             &lease, 16u));
}

static void test_trip_reset_is_refused_while_overcurrent_active(void)
{
    protection_t protection;
    nd_act_lease_t lease = {0};
    int events;

    protection_init(&protection, 60000u);
    events = protection_step(&protection, 0u, 70000);
    TEST_ASSERT_TRUE((events & PROTECTION_LOCKOUT) != 0);
    TEST_ASSERT_EQUAL_INT(0, nd_act_lease_arm(&lease, 9u, 100u, 1u));
    TEST_ASSERT_EQUAL_INT(ND_ACT_REFUSAL_LOCKOUT,
                          protection_command(&protection, ND_ACT_CMD_TRIP_RESET,
                                             &lease, 1u));
    TEST_ASSERT_EQUAL_UINT8(1u, protection_locked_out(&protection));
    TEST_ASSERT_EQUAL_UINT8(1u, protection_tripped(&protection));
    TEST_ASSERT_EQUAL_UINT8(ND_LOAD_REMOTE_OFF,
                            load_control_command(protection.load));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_hw_trip_latches_lockout_without_auto_reclose);
    RUN_TEST(test_lease_gates_commands_and_clears_lockout);
    RUN_TEST(test_priority_preemption_and_emergency_stop);
    RUN_TEST(test_lease_expiry_is_deadman_trip);
    RUN_TEST(test_trip_reset_is_refused_while_overcurrent_active);
    return UNITY_END();
}
