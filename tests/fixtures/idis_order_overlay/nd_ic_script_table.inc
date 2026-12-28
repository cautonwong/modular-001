/* Native C11 IDIS Pack3 table (nd_ic_script_table.inc); invariants locked by C tests. */
#include "components/profiles/idis_pack3/mapper_idis/nd_idis_ids.h"
#include "nd_idis_order_overlay_obis.h"
#define ND_IDIS_SCRIPT_GEN_TABLE_COUNT 10u
#define ND_IDIS_SCRIPT_GEN_SCRIPT_COUNT 50u
#define ND_IDIS_SCRIPT_GEN_ACTION_COUNT 54u

static const nd_script_action_t nd_script_actions_0_0[2] = {
    { 1u, ND_IC_REGISTER_ACTIVATION, ND_OBIS_INIT(ND_OBIS_TARIFF_ACTIVE_MASK_1), 4u, 3u, { 0x09, 0x01, 0x31 } },
    { 1u, ND_IC_REGISTER_ACTIVATION, ND_OBIS_INIT(ND_OBIS_TARIFF_ACTIVE_MASK_2), 4u, 3u, { 0x09, 0x01, 0x31 } },
};

static const nd_script_action_t nd_script_actions_0_1[2] = {
    { 1u, ND_IC_REGISTER_ACTIVATION, ND_OBIS_INIT(ND_OBIS_TARIFF_ACTIVE_MASK_1), 4u, 3u, { 0x09, 0x01, 0x32 } },
    { 1u, ND_IC_REGISTER_ACTIVATION, ND_OBIS_INIT(ND_OBIS_TARIFF_ACTIVE_MASK_2), 4u, 3u, { 0x09, 0x01, 0x32 } },
};

static const nd_script_action_t nd_script_actions_0_2[2] = {
    { 1u, ND_IC_REGISTER_ACTIVATION, ND_OBIS_INIT(ND_OBIS_TARIFF_ACTIVE_MASK_1), 4u, 3u, { 0x09, 0x01, 0x33 } },
    { 1u, ND_IC_REGISTER_ACTIVATION, ND_OBIS_INIT(ND_OBIS_TARIFF_ACTIVE_MASK_2), 4u, 3u, { 0x09, 0x01, 0x33 } },
};

static const nd_script_action_t nd_script_actions_0_3[2] = {
    { 1u, ND_IC_REGISTER_ACTIVATION, ND_OBIS_INIT(ND_OBIS_TARIFF_ACTIVE_MASK_1), 4u, 3u, { 0x09, 0x01, 0x34 } },
    { 1u, ND_IC_REGISTER_ACTIVATION, ND_OBIS_INIT(ND_OBIS_TARIFF_ACTIVE_MASK_2), 4u, 3u, { 0x09, 0x01, 0x34 } },
};

static const nd_script_t nd_script_scripts_0[4] = {
    { 1u, 2u, nd_script_actions_0_0 },
    { 2u, 2u, nd_script_actions_0_1 },
    { 3u, 2u, nd_script_actions_0_2 },
    { 4u, 2u, nd_script_actions_0_3 },
};

static const nd_script_action_t nd_script_actions_1_0[1] = {
    { 2u, ND_IC_PROFILE_GENERIC, ND_OBIS_INIT(ND_OBIS_ORDER_BILLING_PROFILE), 2u, 0u, { 0x00 } },
};

static const nd_script_t nd_script_scripts_1[1] = {
    { 1u, 1u, nd_script_actions_1_0 },
};

static const nd_script_action_t nd_script_actions_2_0[1] = {
    { 1u, ND_IC_DISCONNECT_CONTROL, ND_OBIS_INIT(ND_OBIS_DISCONNECT_CONTROL), 3u, 2u, { 0x16, 0x02 } },
};

static const nd_script_action_t nd_script_actions_2_1[1] = {
    { 1u, ND_IC_DISCONNECT_CONTROL, ND_OBIS_INIT(ND_OBIS_DISCONNECT_CONTROL), 3u, 2u, { 0x16, 0x01 } },
};

static const nd_script_action_t nd_script_actions_2_2[1] = {
    { 2u, ND_IC_DISCONNECT_CONTROL, ND_OBIS_INIT(ND_OBIS_DISCONNECT_CONTROL), 1u, 0u, { 0x00 } },
};

static const nd_script_action_t nd_script_actions_2_3[1] = {
    { 2u, ND_IC_DISCONNECT_CONTROL, ND_OBIS_INIT(ND_OBIS_DISCONNECT_CONTROL), 2u, 0u, { 0x00 } },
};

static const nd_script_t nd_script_scripts_2[4] = {
    { 1u, 1u, nd_script_actions_2_0 },
    { 2u, 1u, nd_script_actions_2_1 },
    { 3u, 1u, nd_script_actions_2_2 },
    { 4u, 1u, nd_script_actions_2_3 },
};

static const nd_script_action_t nd_script_actions_3_0[1] = {
    { 1u, ND_IC_DISCONNECT_CONTROL, ND_OBIS_INIT(ND_OBIS_LOAD_CONTROL_1), 3u, 2u, { 0x16, 0x02 } },
};

static const nd_script_action_t nd_script_actions_3_1[1] = {
    { 1u, ND_IC_DISCONNECT_CONTROL, ND_OBIS_INIT(ND_OBIS_LOAD_CONTROL_1), 3u, 2u, { 0x16, 0x01 } },
};

static const nd_script_action_t nd_script_actions_3_2[1] = {
    { 2u, ND_IC_DISCONNECT_CONTROL, ND_OBIS_INIT(ND_OBIS_LOAD_CONTROL_1), 1u, 0u, { 0x00 } },
};

static const nd_script_action_t nd_script_actions_3_3[1] = {
    { 2u, ND_IC_DISCONNECT_CONTROL, ND_OBIS_INIT(ND_OBIS_LOAD_CONTROL_1), 2u, 0u, { 0x00 } },
};

static const nd_script_action_t nd_script_actions_3_4[1] = {
    { 1u, ND_IC_DISCONNECT_CONTROL, ND_OBIS_INIT(ND_OBIS_LOAD_CONTROL_2), 3u, 2u, { 0x16, 0x02 } },
};

static const nd_script_action_t nd_script_actions_3_5[1] = {
    { 1u, ND_IC_DISCONNECT_CONTROL, ND_OBIS_INIT(ND_OBIS_LOAD_CONTROL_2), 3u, 2u, { 0x16, 0x01 } },
};

static const nd_script_action_t nd_script_actions_3_6[1] = {
    { 2u, ND_IC_DISCONNECT_CONTROL, ND_OBIS_INIT(ND_OBIS_LOAD_CONTROL_2), 1u, 0u, { 0x00 } },
};

static const nd_script_action_t nd_script_actions_3_7[1] = {
    { 2u, ND_IC_DISCONNECT_CONTROL, ND_OBIS_INIT(ND_OBIS_LOAD_CONTROL_2), 2u, 0u, { 0x00 } },
};

static const nd_script_t nd_script_scripts_3[8] = {
    { 1u, 1u, nd_script_actions_3_0 },
    { 2u, 1u, nd_script_actions_3_1 },
    { 3u, 1u, nd_script_actions_3_2 },
    { 4u, 1u, nd_script_actions_3_3 },
    { 5u, 1u, nd_script_actions_3_4 },
    { 6u, 1u, nd_script_actions_3_5 },
    { 7u, 1u, nd_script_actions_3_6 },
    { 8u, 1u, nd_script_actions_3_7 },
};

static const nd_script_action_t nd_script_actions_4_0[1] = {
    { 2u, ND_IC_IMAGE_TRANSFER, ND_OBIS_INIT(ND_OBIS_IMAGE_TRANSFER), 4u, 2u, { 0x0F, 0x01 } },
};

static const nd_script_t nd_script_scripts_4[1] = {
    { 1u, 1u, nd_script_actions_4_0 },
};

static const nd_script_action_t nd_script_actions_5_0[1] = {
    { 2u, ND_IC_PUSH_SETUP, ND_OBIS_INIT(ND_OBIS_PUSH_1), 1u, 2u, { 0x11, 0x00 } },
};

static const nd_script_action_t nd_script_actions_5_1[1] = {
    { 2u, ND_IC_PUSH_SETUP, ND_OBIS_INIT(ND_OBIS_PUSH_2), 1u, 2u, { 0x11, 0x00 } },
};

static const nd_script_action_t nd_script_actions_5_2[1] = {
    { 2u, ND_IC_PUSH_SETUP, ND_OBIS_INIT(ND_OBIS_PUSH_3), 1u, 2u, { 0x11, 0x00 } },
};

static const nd_script_action_t nd_script_actions_5_3[1] = {
    { 2u, ND_IC_PUSH_SETUP, ND_OBIS_INIT(ND_OBIS_PUSH_4), 1u, 2u, { 0x11, 0x00 } },
};

static const nd_script_action_t nd_script_actions_5_4[1] = {
    { 2u, ND_IC_PUSH_SETUP, ND_OBIS_INIT(ND_OBIS_PUSH_0), 1u, 2u, { 0x11, 0x00 } },
};

static const nd_script_action_t nd_script_actions_5_5[1] = {
    { 2u, ND_IC_PUSH_SETUP, ND_OBIS_INIT(ND_OBIS_PUSH_7), 1u, 2u, { 0x11, 0x00 } },
};

static const nd_script_action_t nd_script_actions_5_6[1] = {
    { 2u, ND_IC_PUSH_SETUP, ND_OBIS_INIT(ND_OBIS_PUSH_5), 1u, 2u, { 0x11, 0x00 } },
};

static const nd_script_action_t nd_script_actions_5_7[1] = {
    { 2u, ND_IC_PUSH_SETUP, ND_OBIS_INIT(ND_OBIS_PUSH_6), 1u, 2u, { 0x11, 0x00 } },
};

static const nd_script_t nd_script_scripts_5[8] = {
    { 1u, 1u, nd_script_actions_5_0 },
    { 2u, 1u, nd_script_actions_5_1 },
    { 3u, 1u, nd_script_actions_5_2 },
    { 4u, 1u, nd_script_actions_5_3 },
    { 5u, 1u, nd_script_actions_5_4 },
    { 6u, 1u, nd_script_actions_5_5 },
    { 7u, 1u, nd_script_actions_5_6 },
    { 8u, 1u, nd_script_actions_5_7 },
};

static const nd_script_action_t nd_script_actions_6_0[1] = {
    { 2u, ND_IC_FUNCTION_CONTROL, ND_OBIS_INIT(ND_OBIS_FUNCTION_CONTROL), 1u, 28u, { 0x01, 0x02, 0x02, 0x02, 0x0A, 0x07, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x31, 0x03, 0x01, 0x02, 0x02, 0x0A, 0x07, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x32, 0x03, 0x01 } },
};

static const nd_script_action_t nd_script_actions_6_1[1] = {
    { 2u, ND_IC_FUNCTION_CONTROL, ND_OBIS_INIT(ND_OBIS_FUNCTION_CONTROL), 1u, 28u, { 0x01, 0x02, 0x02, 0x02, 0x0A, 0x07, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x31, 0x03, 0x00, 0x02, 0x02, 0x0A, 0x07, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x32, 0x03, 0x00 } },
};

static const nd_script_action_t nd_script_actions_6_2[1] = {
    { 2u, ND_IC_FUNCTION_CONTROL, ND_OBIS_INIT(ND_OBIS_FUNCTION_CONTROL), 1u, 15u, { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x07, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x31, 0x03, 0x01 } },
};

static const nd_script_action_t nd_script_actions_6_3[1] = {
    { 2u, ND_IC_FUNCTION_CONTROL, ND_OBIS_INIT(ND_OBIS_FUNCTION_CONTROL), 1u, 15u, { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x07, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x31, 0x03, 0x00 } },
};

static const nd_script_action_t nd_script_actions_6_4[1] = {
    { 2u, ND_IC_FUNCTION_CONTROL, ND_OBIS_INIT(ND_OBIS_FUNCTION_CONTROL), 1u, 15u, { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x07, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x32, 0x03, 0x01 } },
};

static const nd_script_action_t nd_script_actions_6_5[1] = {
    { 2u, ND_IC_FUNCTION_CONTROL, ND_OBIS_INIT(ND_OBIS_FUNCTION_CONTROL), 1u, 15u, { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x07, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x32, 0x03, 0x00 } },
};

static const nd_script_action_t nd_script_actions_6_6[1] = {
    { 2u, ND_IC_FUNCTION_CONTROL, ND_OBIS_INIT(ND_OBIS_FUNCTION_CONTROL), 1u, 16u, { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x08, 0x49, 0x46, 0x5F, 0x4C, 0x4F, 0x5F, 0x32, 0x57, 0x03, 0x01 } },
};

static const nd_script_action_t nd_script_actions_6_7[1] = {
    { 2u, ND_IC_FUNCTION_CONTROL, ND_OBIS_INIT(ND_OBIS_FUNCTION_CONTROL), 1u, 16u, { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x08, 0x49, 0x46, 0x5F, 0x4C, 0x4F, 0x5F, 0x32, 0x57, 0x03, 0x00 } },
};

static const nd_script_t nd_script_scripts_6[8] = {
    { 1u, 1u, nd_script_actions_6_0 },
    { 2u, 1u, nd_script_actions_6_1 },
    { 3u, 1u, nd_script_actions_6_2 },
    { 4u, 1u, nd_script_actions_6_3 },
    { 5u, 1u, nd_script_actions_6_4 },
    { 6u, 1u, nd_script_actions_6_5 },
    { 7u, 1u, nd_script_actions_6_6 },
    { 8u, 1u, nd_script_actions_6_7 },
};

static const nd_script_action_t nd_script_actions_7_0[1] = {
    { 1u, ND_IC_DISCONNECT_CONTROL, ND_OBIS_INIT(ND_OBIS_MBUS_DISCONNECT_1), 3u, 2u, { 0x16, 0x02 } },
};

static const nd_script_action_t nd_script_actions_7_1[1] = {
    { 1u, ND_IC_DISCONNECT_CONTROL, ND_OBIS_INIT(ND_OBIS_MBUS_DISCONNECT_1), 3u, 2u, { 0x16, 0x01 } },
};

static const nd_script_action_t nd_script_actions_7_2[1] = {
    { 2u, ND_IC_DISCONNECT_CONTROL, ND_OBIS_INIT(ND_OBIS_MBUS_DISCONNECT_1), 1u, 0u, { 0x00 } },
};

static const nd_script_action_t nd_script_actions_7_3[1] = {
    { 2u, ND_IC_DISCONNECT_CONTROL, ND_OBIS_INIT(ND_OBIS_MBUS_DISCONNECT_1), 2u, 0u, { 0x00 } },
};

static const nd_script_action_t nd_script_actions_7_4[1] = {
    { 1u, ND_IC_DISCONNECT_CONTROL, ND_OBIS_INIT(ND_OBIS_MBUS_DISCONNECT_2), 3u, 2u, { 0x16, 0x02 } },
};

static const nd_script_action_t nd_script_actions_7_5[1] = {
    { 1u, ND_IC_DISCONNECT_CONTROL, ND_OBIS_INIT(ND_OBIS_MBUS_DISCONNECT_2), 3u, 2u, { 0x16, 0x01 } },
};

static const nd_script_action_t nd_script_actions_7_6[1] = {
    { 2u, ND_IC_DISCONNECT_CONTROL, ND_OBIS_INIT(ND_OBIS_MBUS_DISCONNECT_2), 1u, 0u, { 0x00 } },
};

static const nd_script_action_t nd_script_actions_7_7[1] = {
    { 2u, ND_IC_DISCONNECT_CONTROL, ND_OBIS_INIT(ND_OBIS_MBUS_DISCONNECT_2), 2u, 0u, { 0x00 } },
};

static const nd_script_t nd_script_scripts_7[8] = {
    { 1u, 1u, nd_script_actions_7_0 },
    { 2u, 1u, nd_script_actions_7_1 },
    { 3u, 1u, nd_script_actions_7_2 },
    { 4u, 1u, nd_script_actions_7_3 },
    { 5u, 1u, nd_script_actions_7_4 },
    { 6u, 1u, nd_script_actions_7_5 },
    { 7u, 1u, nd_script_actions_7_6 },
    { 8u, 1u, nd_script_actions_7_7 },
};

static const nd_script_action_t nd_script_actions_8_0[1] = {
    { 2u, ND_IC_FUNCTION_CONTROL, ND_OBIS_INIT(ND_OBIS_MBUS_FUNCTION_CONTROL), 1u, 16u, { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x08, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x4D, 0x31, 0x03, 0x01 } },
};

static const nd_script_action_t nd_script_actions_8_1[1] = {
    { 2u, ND_IC_FUNCTION_CONTROL, ND_OBIS_INIT(ND_OBIS_MBUS_FUNCTION_CONTROL), 1u, 16u, { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x08, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x4D, 0x31, 0x03, 0x00 } },
};

static const nd_script_action_t nd_script_actions_8_2[1] = {
    { 2u, ND_IC_FUNCTION_CONTROL, ND_OBIS_INIT(ND_OBIS_MBUS_FUNCTION_CONTROL), 1u, 16u, { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x08, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x4D, 0x32, 0x03, 0x01 } },
};

static const nd_script_action_t nd_script_actions_8_3[1] = {
    { 2u, ND_IC_FUNCTION_CONTROL, ND_OBIS_INIT(ND_OBIS_MBUS_FUNCTION_CONTROL), 1u, 16u, { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x08, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x4D, 0x32, 0x03, 0x00 } },
};

static const nd_script_action_t nd_script_actions_8_4[1] = {
    { 2u, ND_IC_FUNCTION_CONTROL, ND_OBIS_INIT(ND_OBIS_MBUS_FUNCTION_CONTROL), 1u, 16u, { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x08, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x4D, 0x33, 0x03, 0x01 } },
};

static const nd_script_action_t nd_script_actions_8_5[1] = {
    { 2u, ND_IC_FUNCTION_CONTROL, ND_OBIS_INIT(ND_OBIS_MBUS_FUNCTION_CONTROL), 1u, 16u, { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x08, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x4D, 0x33, 0x03, 0x00 } },
};

static const nd_script_action_t nd_script_actions_8_6[1] = {
    { 2u, ND_IC_FUNCTION_CONTROL, ND_OBIS_INIT(ND_OBIS_MBUS_FUNCTION_CONTROL), 1u, 16u, { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x08, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x4D, 0x34, 0x03, 0x01 } },
};

static const nd_script_action_t nd_script_actions_8_7[1] = {
    { 2u, ND_IC_FUNCTION_CONTROL, ND_OBIS_INIT(ND_OBIS_MBUS_FUNCTION_CONTROL), 1u, 16u, { 0x01, 0x01, 0x02, 0x02, 0x0A, 0x08, 0x4C, 0x50, 0x43, 0x41, 0x50, 0x5F, 0x4D, 0x34, 0x03, 0x00 } },
};

static const nd_script_t nd_script_scripts_8[8] = {
    { 1u, 1u, nd_script_actions_8_0 },
    { 2u, 1u, nd_script_actions_8_1 },
    { 3u, 1u, nd_script_actions_8_2 },
    { 4u, 1u, nd_script_actions_8_3 },
    { 5u, 1u, nd_script_actions_8_4 },
    { 6u, 1u, nd_script_actions_8_5 },
    { 7u, 1u, nd_script_actions_8_6 },
    { 8u, 1u, nd_script_actions_8_7 },
};

static const nd_script_table_t predefined_tables[ND_IDIS_SCRIPT_GEN_TABLE_COUNT] = {
    { ND_OBIS_INIT(ND_OBIS_SCRIPT_TARIFF), 4u, nd_script_scripts_0 },
    { ND_OBIS_INIT(ND_OBIS_SCRIPT_MDI), 1u, nd_script_scripts_1 },
    { ND_OBIS_INIT(ND_OBIS_SCRIPT_DISCONNECT), 4u, nd_script_scripts_2 },
    { ND_OBIS_INIT(ND_OBIS_SCRIPT_LOAD_MGMT), 8u, nd_script_scripts_3 },
    { ND_OBIS_INIT(ND_OBIS_SCRIPT_IMAGE), 1u, nd_script_scripts_4 },
    { ND_OBIS_INIT(ND_OBIS_SCRIPT_PUSH), 8u, nd_script_scripts_5 },
    { ND_OBIS_INIT(ND_OBIS_SCRIPT_FUNCTION_CONTROL), 8u, nd_script_scripts_6 },
    { ND_OBIS_INIT(ND_OBIS_SCRIPT_MBUS_DISCONNECT), 8u, nd_script_scripts_7 },
    { ND_OBIS_INIT(ND_OBIS_SCRIPT_MBUS_FUNCTION_CONTROL), 8u, nd_script_scripts_8 },
    { ND_OBIS_INIT(ND_OBIS_SCRIPT_MBUS_PROFILE_CONTROL), 0u, NULL },
};
