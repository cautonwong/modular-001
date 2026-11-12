#ifndef ND_IC_SCRIPT_TABLE_H
#define ND_IC_SCRIPT_TABLE_H

#include <stdint.h>

#include "components/protocol/dlms/include/nd_cosem_port.h"

#define ND_SCRIPT_PARAM_MAX 32
#define ND_SCRIPT_TABLE_MAX 10

typedef struct {
    uint8_t service_id; /* 1 = SET, 2 = ACTION */
    uint16_t class_id;
    nd_obis_t ln;
    uint8_t member; /* attribute or method identifier */
    uint8_t param_len;
    uint8_t param[ND_SCRIPT_PARAM_MAX];
} nd_script_action_t;

typedef struct {
    uint16_t id;
    uint8_t action_count;
    const nd_script_action_t *actions;
} nd_script_t;

typedef struct {
    nd_obis_t ln;
    uint8_t script_count;
    const nd_script_t *scripts;
} nd_script_table_t;

typedef struct {
    const nd_script_table_t *tables;
    uint8_t count;
    const nd_cosem_port_t *port;
} nd_script_state_t;

/* Uses the predefined Pack3 script tables; no RAM copy is made. */
void nd_idis_script_init(nd_script_state_t *state);

void nd_idis_script_bind_port(nd_script_state_t *state,
                              const nd_cosem_port_t *port);

int nd_ic_script_get(void *ctx, uint8_t client_sap, const nd_obis_t *ln,
                     uint8_t attribute_id, const nd_axdr_reader_t *selector,
                     nd_axdr_writer_t *out);
int nd_ic_script_action(void *ctx, uint8_t client_sap, const nd_obis_t *ln,
                        uint8_t method_id, nd_axdr_reader_t *in,
                        nd_axdr_writer_t *out);

/* Runs every action of one script through the COSEM port. */
int nd_idis_script_execute(const nd_script_state_t *state,
                           const nd_cosem_port_t *port, uint8_t client_sap,
                           const nd_obis_t *table_ln, uint16_t script_id);

#endif
