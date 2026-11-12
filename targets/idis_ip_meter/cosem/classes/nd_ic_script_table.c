#include "targets/idis_ip_meter/cosem/classes/nd_ic_script_table.h"

#include <stddef.h>

#include "targets/idis_ip_meter/cosem/nd_cosem_classes.h"
#include "targets/idis_ip_meter/mapper_idis/nd_idis_ids.h"

#define A_SET(cls, ln, member, len, ...) \
    {1, cls, ln, member, len, {__VA_ARGS__}}
#define A_ACT(cls, ln, member, len, ...) \
    {2, cls, ln, member, len, {__VA_ARGS__}}
#define A_EMPTY(service, cls, ln, member) {service, cls, ln, member, 0, {0}}

/* Tariffication script table: all four scripts share the same action list. */
static const nd_script_action_t tariff_actions[] = {
    A_EMPTY(1, ND_IC_REGISTER_ACTIVATION, ND_OBIS_TARIFF_ACTIVE_MASK_1, 4),
    A_EMPTY(1, ND_IC_REGISTER_ACTIVATION, ND_OBIS_TARIFF_ACTIVE_MASK_2, 4),
    A_SET(ND_IC_DISCONNECT_CONTROL, ND_OBIS_LOAD_CONTROL_1, 3, 2, 0x16, 0x02),
};
static const nd_script_t tariff_scripts[] = {
    {1, 3, tariff_actions},
    {2, 3, tariff_actions},
    {3, 3, tariff_actions},
    {4, 3, tariff_actions},
};

/* MDI reset / end of billing period. */
static const nd_script_action_t mdi_actions[] = {
    A_EMPTY(2, ND_IC_PROFILE_GENERIC, ND_OBIS_BILLING_PROFILE, 2),
};
static const nd_script_t mdi_scripts[] = {
    {1, 1, mdi_actions},
};

/* Disconnector script table. */
static const nd_script_action_t disconnect_actions_1[] = {
    A_SET(ND_IC_DISCONNECT_CONTROL, ND_OBIS_DISCONNECT_CONTROL, 3, 2, 0x16, 0x02),
};
static const nd_script_action_t disconnect_actions_2[] = {
    A_SET(ND_IC_DISCONNECT_CONTROL, ND_OBIS_DISCONNECT_CONTROL, 3, 2, 0x16, 0x01),
};
static const nd_script_action_t disconnect_actions_3[] = {
    A_EMPTY(2, ND_IC_DISCONNECT_CONTROL, ND_OBIS_DISCONNECT_CONTROL, 1),
};
static const nd_script_action_t disconnect_actions_4[] = {
    A_EMPTY(2, ND_IC_DISCONNECT_CONTROL, ND_OBIS_DISCONNECT_CONTROL, 2),
};
static const nd_script_t disconnect_scripts[] = {
    {1, 1, disconnect_actions_1},
    {2, 1, disconnect_actions_2},
    {3, 1, disconnect_actions_3},
    {4, 1, disconnect_actions_4},
};

/* Load management script table, relay 1 then relay 2. */
static const nd_script_action_t load_actions_1[] = {
    A_SET(ND_IC_DISCONNECT_CONTROL, ND_OBIS_LOAD_CONTROL_1, 3, 2, 0x16, 0x02),
};
static const nd_script_action_t load_actions_2[] = {
    A_SET(ND_IC_DISCONNECT_CONTROL, ND_OBIS_LOAD_CONTROL_1, 3, 2, 0x16, 0x01),
};
static const nd_script_action_t load_actions_3[] = {
    A_EMPTY(2, ND_IC_DISCONNECT_CONTROL, ND_OBIS_LOAD_CONTROL_1, 1),
};
static const nd_script_action_t load_actions_4[] = {
    A_EMPTY(2, ND_IC_DISCONNECT_CONTROL, ND_OBIS_LOAD_CONTROL_1, 2),
};
static const nd_script_action_t load_actions_5[] = {
    A_SET(ND_IC_DISCONNECT_CONTROL, ND_OBIS_LOAD_CONTROL_2, 3, 2, 0x16, 0x02),
};
static const nd_script_action_t load_actions_6[] = {
    A_SET(ND_IC_DISCONNECT_CONTROL, ND_OBIS_LOAD_CONTROL_2, 3, 2, 0x16, 0x01),
};
static const nd_script_action_t load_actions_7[] = {
    A_EMPTY(2, ND_IC_DISCONNECT_CONTROL, ND_OBIS_LOAD_CONTROL_2, 1),
};
static const nd_script_action_t load_actions_8[] = {
    A_EMPTY(2, ND_IC_DISCONNECT_CONTROL, ND_OBIS_LOAD_CONTROL_2, 2),
};
static const nd_script_t load_scripts[] = {
    {1, 1, load_actions_1}, {2, 1, load_actions_2},
    {3, 1, load_actions_3}, {4, 1, load_actions_4},
    {5, 1, load_actions_5}, {6, 1, load_actions_6},
    {7, 1, load_actions_7}, {8, 1, load_actions_8},
};

/* Image activation. */
static const nd_script_action_t image_actions[] = {
    A_EMPTY(2, ND_IC_IMAGE_TRANSFER, ND_OBIS_IMAGE_TRANSFER, 4),
};
static const nd_script_t image_scripts[] = {
    {1, 1, image_actions},
};

/* Push script table. */
static const nd_script_action_t push_actions_1[] = {
    A_ACT(ND_IC_PUSH_SETUP, ND_OBIS_PUSH_1, 1, 2, 0x11, 0x00),
};
static const nd_script_action_t push_actions_2[] = {
    A_ACT(ND_IC_PUSH_SETUP, ND_OBIS_PUSH_2, 1, 2, 0x11, 0x00),
};
static const nd_script_action_t push_actions_3[] = {
    A_ACT(ND_IC_PUSH_SETUP, ND_OBIS_PUSH_3, 1, 2, 0x11, 0x00),
};
static const nd_script_action_t push_actions_4[] = {
    A_ACT(ND_IC_PUSH_SETUP, ND_OBIS_PUSH_4, 1, 2, 0x11, 0x00),
};
static const nd_script_action_t push_actions_5[] = {
    A_ACT(ND_IC_PUSH_SETUP, ND_OBIS_PUSH_0, 1, 2, 0x11, 0x00),
};
static const nd_script_action_t push_actions_6[] = {
    A_ACT(ND_IC_PUSH_SETUP, ND_OBIS_PUSH_7, 1, 2, 0x11, 0x00),
};
static const nd_script_action_t push_actions_7[] = {
    A_ACT(ND_IC_PUSH_SETUP, ND_OBIS_PUSH_5, 1, 2, 0x11, 0x00),
};
static const nd_script_action_t push_actions_8[] = {
    A_ACT(ND_IC_PUSH_SETUP, ND_OBIS_PUSH_6, 1, 2, 0x11, 0x00),
};
static const nd_script_t push_scripts[] = {
    {1, 1, push_actions_1}, {2, 1, push_actions_2},
    {3, 1, push_actions_3}, {4, 1, push_actions_4},
    {5, 1, push_actions_5}, {6, 1, push_actions_6},
    {7, 1, push_actions_7}, {8, 1, push_actions_8},
};

/* IDIS function control script table: parameter is an array of
 * structure { visible-string name, boolean }. */
static const nd_script_action_t fc_actions_1[] = {
    A_ACT(ND_IC_FUNCTION_CONTROL, ND_OBIS_FUNCTION_CONTROL, 1, 28,
          0x01, 0x02,
          0x02, 0x02, 0x0A, 0x07, 'L', 'P', 'C', 'A', 'P', '_', '1', 0x03, 0x01,
          0x02, 0x02, 0x0A, 0x07, 'L', 'P', 'C', 'A', 'P', '_', '2', 0x03, 0x01),
};
static const nd_script_action_t fc_actions_2[] = {
    A_ACT(ND_IC_FUNCTION_CONTROL, ND_OBIS_FUNCTION_CONTROL, 1, 28,
          0x01, 0x02,
          0x02, 0x02, 0x0A, 0x07, 'L', 'P', 'C', 'A', 'P', '_', '1', 0x03, 0x00,
          0x02, 0x02, 0x0A, 0x07, 'L', 'P', 'C', 'A', 'P', '_', '2', 0x03, 0x00),
};
static const nd_script_action_t fc_actions_3[] = {
    A_ACT(ND_IC_FUNCTION_CONTROL, ND_OBIS_FUNCTION_CONTROL, 1, 13,
          0x02, 0x02, 0x0A, 0x07, 'L', 'P', 'C', 'A', 'P', '_', '1', 0x03, 0x01),
};
static const nd_script_action_t fc_actions_4[] = {
    A_ACT(ND_IC_FUNCTION_CONTROL, ND_OBIS_FUNCTION_CONTROL, 1, 13,
          0x02, 0x02, 0x0A, 0x07, 'L', 'P', 'C', 'A', 'P', '_', '1', 0x03, 0x00),
};
static const nd_script_action_t fc_actions_5[] = {
    A_ACT(ND_IC_FUNCTION_CONTROL, ND_OBIS_FUNCTION_CONTROL, 1, 13,
          0x02, 0x02, 0x0A, 0x07, 'L', 'P', 'C', 'A', 'P', '_', '2', 0x03, 0x01),
};
static const nd_script_action_t fc_actions_6[] = {
    A_ACT(ND_IC_FUNCTION_CONTROL, ND_OBIS_FUNCTION_CONTROL, 1, 13,
          0x02, 0x02, 0x0A, 0x07, 'L', 'P', 'C', 'A', 'P', '_', '2', 0x03, 0x00),
};
static const nd_script_action_t fc_actions_7[] = {
    A_ACT(ND_IC_FUNCTION_CONTROL, ND_OBIS_FUNCTION_CONTROL, 1, 14,
          0x02, 0x02, 0x0A, 0x08, 'I', 'F', '_', 'L', 'O', '_', '2', 'W',
          0x03, 0x01),
};
static const nd_script_action_t fc_actions_8[] = {
    A_ACT(ND_IC_FUNCTION_CONTROL, ND_OBIS_FUNCTION_CONTROL, 1, 14,
          0x02, 0x02, 0x0A, 0x08, 'I', 'F', '_', 'L', 'O', '_', '2', 'W',
          0x03, 0x00),
};
static const nd_script_t fc_scripts[] = {
    {1, 1, fc_actions_1}, {2, 1, fc_actions_2},
    {3, 1, fc_actions_3}, {4, 1, fc_actions_4},
    {5, 1, fc_actions_5}, {6, 1, fc_actions_6},
    {7, 1, fc_actions_7}, {8, 1, fc_actions_8},
};

/* M-Bus disconnector script table, channels 1 and 2. */
static const nd_script_action_t mbus_disc_actions_1[] = {
    A_SET(ND_IC_DISCONNECT_CONTROL, ND_OBIS_MBUS_DISCONNECT_1, 3, 2, 0x16, 0x02),
};
static const nd_script_action_t mbus_disc_actions_2[] = {
    A_SET(ND_IC_DISCONNECT_CONTROL, ND_OBIS_MBUS_DISCONNECT_1, 3, 2, 0x16, 0x01),
};
static const nd_script_action_t mbus_disc_actions_3[] = {
    A_EMPTY(2, ND_IC_DISCONNECT_CONTROL, ND_OBIS_MBUS_DISCONNECT_1, 1),
};
static const nd_script_action_t mbus_disc_actions_4[] = {
    A_EMPTY(2, ND_IC_DISCONNECT_CONTROL, ND_OBIS_MBUS_DISCONNECT_1, 2),
};
static const nd_script_action_t mbus_disc_actions_5[] = {
    A_SET(ND_IC_DISCONNECT_CONTROL, ND_OBIS_MBUS_DISCONNECT_2, 3, 2, 0x16, 0x02),
};
static const nd_script_action_t mbus_disc_actions_6[] = {
    A_SET(ND_IC_DISCONNECT_CONTROL, ND_OBIS_MBUS_DISCONNECT_2, 3, 2, 0x16, 0x01),
};
static const nd_script_action_t mbus_disc_actions_7[] = {
    A_EMPTY(2, ND_IC_DISCONNECT_CONTROL, ND_OBIS_MBUS_DISCONNECT_2, 1),
};
static const nd_script_action_t mbus_disc_actions_8[] = {
    A_EMPTY(2, ND_IC_DISCONNECT_CONTROL, ND_OBIS_MBUS_DISCONNECT_2, 2),
};
static const nd_script_t mbus_disc_scripts[] = {
    {1, 1, mbus_disc_actions_1}, {2, 1, mbus_disc_actions_2},
    {3, 1, mbus_disc_actions_3}, {4, 1, mbus_disc_actions_4},
    {5, 1, mbus_disc_actions_5}, {6, 1, mbus_disc_actions_6},
    {7, 1, mbus_disc_actions_7}, {8, 1, mbus_disc_actions_8},
};

/* M-Bus function control script table. */
static const nd_script_action_t mbus_fc_actions_1[] = {
    A_ACT(ND_IC_FUNCTION_CONTROL, ND_OBIS_MBUS_FUNCTION_CONTROL, 1, 14,
          0x02, 0x02, 0x0A, 0x08, 'L', 'P', 'C', 'A', 'P', '_', 'M', '1',
          0x03, 0x01),
};
static const nd_script_action_t mbus_fc_actions_2[] = {
    A_ACT(ND_IC_FUNCTION_CONTROL, ND_OBIS_MBUS_FUNCTION_CONTROL, 1, 14,
          0x02, 0x02, 0x0A, 0x08, 'L', 'P', 'C', 'A', 'P', '_', 'M', '1',
          0x03, 0x00),
};
static const nd_script_action_t mbus_fc_actions_3[] = {
    A_ACT(ND_IC_FUNCTION_CONTROL, ND_OBIS_MBUS_FUNCTION_CONTROL, 1, 14,
          0x02, 0x02, 0x0A, 0x08, 'L', 'P', 'C', 'A', 'P', '_', 'M', '2',
          0x03, 0x01),
};
static const nd_script_action_t mbus_fc_actions_4[] = {
    A_ACT(ND_IC_FUNCTION_CONTROL, ND_OBIS_MBUS_FUNCTION_CONTROL, 1, 14,
          0x02, 0x02, 0x0A, 0x08, 'L', 'P', 'C', 'A', 'P', '_', 'M', '2',
          0x03, 0x00),
};
static const nd_script_action_t mbus_fc_actions_5[] = {
    A_ACT(ND_IC_FUNCTION_CONTROL, ND_OBIS_MBUS_FUNCTION_CONTROL, 1, 14,
          0x02, 0x02, 0x0A, 0x08, 'L', 'P', 'C', 'A', 'P', '_', 'M', '3',
          0x03, 0x01),
};
static const nd_script_action_t mbus_fc_actions_6[] = {
    A_ACT(ND_IC_FUNCTION_CONTROL, ND_OBIS_MBUS_FUNCTION_CONTROL, 1, 14,
          0x02, 0x02, 0x0A, 0x08, 'L', 'P', 'C', 'A', 'P', '_', 'M', '3',
          0x03, 0x00),
};
static const nd_script_action_t mbus_fc_actions_7[] = {
    A_ACT(ND_IC_FUNCTION_CONTROL, ND_OBIS_MBUS_FUNCTION_CONTROL, 1, 14,
          0x02, 0x02, 0x0A, 0x08, 'L', 'P', 'C', 'A', 'P', '_', 'M', '4',
          0x03, 0x01),
};
static const nd_script_action_t mbus_fc_actions_8[] = {
    A_ACT(ND_IC_FUNCTION_CONTROL, ND_OBIS_MBUS_FUNCTION_CONTROL, 1, 14,
          0x02, 0x02, 0x0A, 0x08, 'L', 'P', 'C', 'A', 'P', '_', 'M', '4',
          0x03, 0x00),
};
static const nd_script_t mbus_fc_scripts[] = {
    {1, 1, mbus_fc_actions_1}, {2, 1, mbus_fc_actions_2},
    {3, 1, mbus_fc_actions_3}, {4, 1, mbus_fc_actions_4},
    {5, 1, mbus_fc_actions_5}, {6, 1, mbus_fc_actions_6},
    {7, 1, mbus_fc_actions_7}, {8, 1, mbus_fc_actions_8},
};

static const nd_script_table_t predefined_tables[] = {
    {ND_OBIS_SCRIPT_TARIFF, 4, tariff_scripts},
    {ND_OBIS_SCRIPT_MDI, 1, mdi_scripts},
    {ND_OBIS_SCRIPT_DISCONNECT, 4, disconnect_scripts},
    {ND_OBIS_SCRIPT_LOAD_MGMT, 8, load_scripts},
    {ND_OBIS_SCRIPT_IMAGE, 1, image_scripts},
    {ND_OBIS_SCRIPT_PUSH, 8, push_scripts},
    {ND_OBIS_SCRIPT_FUNCTION_CONTROL, 8, fc_scripts},
    {ND_OBIS_SCRIPT_MBUS_DISCONNECT, 8, mbus_disc_scripts},
    {ND_OBIS_SCRIPT_MBUS_FUNCTION_CONTROL, 8, mbus_fc_scripts},
    /* M-Bus profile control table content is not printed in the profile. */
    {ND_OBIS_SCRIPT_MBUS_PROFILE_CONTROL, 0, NULL},
};

void nd_idis_script_init(nd_script_state_t *state)
{
    if (state == NULL) {
        return;
    }
    state->tables = predefined_tables;
    state->count = (uint8_t)(sizeof(predefined_tables)
                             / sizeof(predefined_tables[0]));
    state->port = NULL;
}

void nd_idis_script_bind_port(nd_script_state_t *state,
                              const nd_cosem_port_t *port)
{
    if (state != NULL) {
        state->port = port;
    }
}

static const nd_script_table_t *find_table(const nd_script_state_t *state,
                                           const nd_obis_t *ln)
{
    for (uint8_t index = 0; state != NULL && index < state->count; index++) {
        if (nd_obis_eq(ln, &state->tables[index].ln)) {
            return &state->tables[index];
        }
    }
    return NULL;
}

static void put_logical_name(nd_axdr_writer_t *out, const nd_obis_t *ln)
{
    nd_axdr_put_tag(out, ND_AXDR_OCTET_STRING);
    nd_axdr_put_length(out, 6);
    nd_axdr_put_octets(out, (const uint8_t *)ln, 6);
}

int nd_ic_script_get(void *ctx, uint8_t client_sap, const nd_obis_t *ln,
                     uint8_t attribute_id, const nd_axdr_reader_t *selector,
                     nd_axdr_writer_t *out)
{
    nd_script_state_t *state = ctx;
    (void)client_sap;
    (void)selector;
    if (state == NULL || ln == NULL || out == NULL) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    const nd_script_table_t *table = find_table(state, ln);
    if (table == NULL) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    if (attribute_id == 1) {
        put_logical_name(out, ln);
        return nd_axdr_writer_ok(out) ? ND_OK
                                      : ND_ERR_OPERATION_NOT_POSSIBLE;
    }
    if (attribute_id != 2) {
        return ND_ERR_ATTRIBUTE_UNDEFINED;
    }
    nd_axdr_put_array_header(out, table->script_count);
    for (uint8_t index = 0; index < table->script_count; index++) {
        const nd_script_t *script = &table->scripts[index];
        nd_axdr_put_structure_header(out, 2);
        nd_axdr_put_tag(out, ND_AXDR_LONG_UNSIGNED);
        nd_axdr_put_u16(out, script->id);
        nd_axdr_put_array_header(out, script->action_count);
        for (uint8_t action = 0; action < script->action_count; action++) {
            const nd_script_action_t *item = &script->actions[action];
            nd_axdr_put_structure_header(out, 5);
            nd_axdr_put_tag(out, ND_AXDR_ENUM);
            nd_axdr_put_u8(out, item->service_id);
            nd_axdr_put_tag(out, ND_AXDR_UNSIGNED);
            nd_axdr_put_u16(out, item->class_id);
            put_logical_name(out, &item->ln);
            nd_axdr_put_tag(out, ND_AXDR_LONG_UNSIGNED);
            nd_axdr_put_u16(out, item->member);
            nd_axdr_put_tag(out, ND_AXDR_OCTET_STRING);
            nd_axdr_put_length(out, item->param_len);
            nd_axdr_put_octets(out, item->param, item->param_len);
        }
    }
    return nd_axdr_writer_ok(out) ? ND_OK : ND_ERR_OPERATION_NOT_POSSIBLE;
}

static int read_script_id(nd_axdr_reader_t *in, uint16_t *id)
{
    if (in == NULL) {
        return -1;
    }
    uint8_t tag = nd_axdr_get_tag(in);
    if (tag == ND_AXDR_UNSIGNED) {
        *id = nd_axdr_get_u8(in);
    } else if (tag == ND_AXDR_LONG_UNSIGNED) {
        *id = nd_axdr_get_u16(in);
    } else if (tag == ND_AXDR_DOUBLE_LONG_UNSIGNED) {
        uint32_t value = nd_axdr_get_u32(in);
        if (value > 0xFFFF) {
            return -1;
        }
        *id = (uint16_t)value;
    } else {
        return -1;
    }
    return nd_axdr_reader_ok(in) ? 0 : -1;
}

int nd_idis_script_execute(const nd_script_state_t *state,
                           const nd_cosem_port_t *port, uint8_t client_sap,
                           const nd_obis_t *table_ln, uint16_t script_id)
{
    if (state == NULL || port == NULL || table_ln == NULL
        || (port->set == NULL && port->action == NULL)) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    const nd_script_table_t *table = find_table(state, table_ln);
    if (table == NULL) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    for (uint8_t index = 0; index < table->script_count; index++) {
        const nd_script_t *script = &table->scripts[index];
        if (script->id != script_id) {
            continue;
        }
        for (uint8_t action = 0; action < script->action_count; action++) {
            const nd_script_action_t *item = &script->actions[action];
            nd_axdr_reader_t reader;
            nd_axdr_reader_init(&reader, item->param, item->param_len);
            uint8_t scratch[16];
            nd_axdr_writer_t out;
            nd_axdr_writer_init(&out, scratch, sizeof(scratch));
            int result;
            if (item->service_id == 1 && port->set != NULL) {
                result = port->set(port->ctx, client_sap, item->class_id,
                                   &item->ln, item->member, &reader);
            } else if (item->service_id == 2 && port->action != NULL) {
                result = port->action(port->ctx, client_sap, item->class_id,
                                      &item->ln, item->member, &reader, &out);
            } else {
                result = ND_ERR_OPERATION_NOT_POSSIBLE;
            }
            if (result != ND_OK) {
                return result;
            }
        }
        return ND_OK;
    }
    return ND_ERR_OPERATION_NOT_POSSIBLE;
}

int nd_ic_script_action(void *ctx, uint8_t client_sap, const nd_obis_t *ln,
                        uint8_t method_id, nd_axdr_reader_t *in,
                        nd_axdr_writer_t *out)
{
    nd_script_state_t *state = ctx;
    (void)out;
    if (state == NULL || ln == NULL || method_id != 1) {
        return ND_ERR_OPERATION_NOT_POSSIBLE;
    }
    uint16_t script_id;
    if (read_script_id(in, &script_id) != 0) {
        return ND_ERR_TYPE_MISMATCH;
    }
    return nd_idis_script_execute(state, state->port, client_sap, ln,
                                  script_id);
}
