#include "targets/idis_ip_meter/cosem/classes/nd_ic_disconnect.h"

#include "targets/idis_ip_meter/cosem/nd_idis_objects.h"
#include "targets/idis_ip_meter/mapper_idis/nd_idis_ids.h"

#define ND_IDIS_DISCONNECT_MAGIC 0x44495331u

typedef struct {
    uint32_t magic;
    nd_disconnect_snapshot_t snapshot;
} nd_idis_disconnect_record_t;

static uint8_t wire_state(nd_disconnect_state_t state)
{
    switch (state) {
    case ND_DISCONNECT_DISCONNECTED:
        return 0;
    case ND_DISCONNECT_CONNECTED:
        return 1;
    case ND_DISCONNECT_READY_FOR_RECONNECTION:
        return 2;
    default:
        return 0;
    }
}

static void read_now(nd_idis_objects_t *objects, nd_datetime_t *now)
{
    *now = (nd_datetime_t){0};
    if (objects->clock.port != NULL && objects->clock.port->read != NULL) {
        nd_dlms_datetime_t value;
        if (objects->clock.port->read(objects->clock.port->ctx, &value) == 0) {
            now->year = value.year;
            now->month = value.month;
            now->day = value.day;
            now->hour = value.hour;
            now->minute = value.minute;
            now->second = value.second;
        }
    }
}

int nd_ic_disconnect_get(void *ctx, uint8_t client_sap, const nd_obis_t *ln,
                         uint8_t attribute_id,
                         const nd_axdr_reader_t *selector,
                         nd_axdr_writer_t *out)
{
    nd_idis_objects_t *objects = ctx;
    (void)client_sap;
    (void)selector;
    if (objects == NULL || ln == NULL || out == NULL
        || !nd_obis_eq(ln, &ND_OBIS_DISCONNECT_CONTROL)) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    switch (attribute_id) {
    case 1:
        nd_axdr_put_tag(out, ND_AXDR_OCTET_STRING);
        nd_axdr_put_length(out, 6);
        nd_axdr_put_octets(out, (const uint8_t *)ln, 6);
        break;
    case 2:
        nd_axdr_put_tag(out, ND_AXDR_BOOLEAN);
        nd_axdr_put_u8(out, objects->disconnect.output_state);
        break;
    case 3:
        nd_axdr_put_tag(out, ND_AXDR_ENUM);
        nd_axdr_put_u8(out, wire_state(objects->disconnect.control_state));
        break;
    case 4:
        nd_axdr_put_tag(out, ND_AXDR_ENUM);
        nd_axdr_put_u8(out, objects->disconnect.control_mode);
        break;
    default:
        return ND_ERR_ATTRIBUTE_UNDEFINED;
    }
    return nd_axdr_writer_ok(out) ? ND_OK
                                  : ND_ERR_OPERATION_NOT_POSSIBLE;
}

int nd_ic_disconnect_set(void *ctx, uint8_t client_sap, const nd_obis_t *ln,
                         uint8_t attribute_id, nd_axdr_reader_t *in)
{
    nd_idis_objects_t *objects = ctx;
    (void)client_sap;
    if (objects == NULL || ln == NULL || in == NULL
        || !nd_obis_eq(ln, &ND_OBIS_DISCONNECT_CONTROL)) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    if (nd_axdr_get_tag(in) != ND_AXDR_ENUM) {
        return ND_ERR_TYPE_MISMATCH;
    }
    uint8_t value = nd_axdr_get_u8(in);
    if (attribute_id == 4) {
        if (value > 6) {
            return ND_ERR_TYPE_MISMATCH;
        }
        objects->disconnect.control_mode = value;
        return ND_OK;
    }
    if (attribute_id == 3) {
        /* 2 = local disconnect (ready for reconnection), 1 = local reconnect,
         * 0 = direct remote disconnect. */
        nd_disconnect_trigger_t trigger;
        if (value == 0) {
            trigger = ND_DISCONNECT_REMOTE_DISCONNECT;
        } else if (value == 1) {
            trigger = ND_DISCONNECT_LOCAL_RECONNECT;
        } else if (value == 2) {
            trigger = ND_DISCONNECT_LOCAL_DISCONNECT;
        } else {
            return ND_ERR_TYPE_MISMATCH;
        }
        nd_datetime_t now;
        read_now(objects, &now);
        return nd_disconnect_request(&objects->disconnect, trigger, &now) == 0
                   ? ND_OK
                   : ND_ERR_OPERATION_NOT_POSSIBLE;
    }
    return ND_ERR_ATTRIBUTE_UNDEFINED;
}

int nd_ic_disconnect_action(void *ctx, uint8_t client_sap,
                            const nd_obis_t *ln, uint8_t method_id,
                            nd_axdr_reader_t *in, nd_axdr_writer_t *out)
{
    nd_idis_objects_t *objects = ctx;
    (void)client_sap;
    (void)in;
    (void)out;
    if (objects == NULL || ln == NULL
        || !nd_obis_eq(ln, &ND_OBIS_DISCONNECT_CONTROL)) {
        return ND_ERR_OBJECT_UNDEFINED;
    }
    nd_datetime_t now;
    read_now(objects, &now);
    if (method_id == 1) {
        return nd_disconnect_request(&objects->disconnect,
                                     ND_DISCONNECT_REMOTE_DISCONNECT, &now) == 0
                   ? ND_OK
                   : ND_ERR_OPERATION_NOT_POSSIBLE;
    }
    if (method_id == 2) {
        return nd_disconnect_request(&objects->disconnect,
                                     ND_DISCONNECT_REMOTE_RECONNECT, &now) == 0
                   ? ND_OK
                   : ND_ERR_OPERATION_NOT_POSSIBLE;
    }
    return ND_ERR_OPERATION_NOT_POSSIBLE;
}

int nd_ic_disconnect_save(const nd_disconnect_snapshot_t *snapshot,
                          nd_store_t *store, uint32_t offset)
{
    if (snapshot == NULL || store == NULL) {
        return -1;
    }
    nd_idis_disconnect_record_t record = {
        .magic = ND_IDIS_DISCONNECT_MAGIC,
        .snapshot = *snapshot,
    };
    return nd_store_write(store, offset, (const uint8_t *)&record,
                          sizeof(record));
}

int nd_ic_disconnect_load(nd_disconnect_snapshot_t *snapshot,
                          nd_store_t *store, uint32_t offset)
{
    if (snapshot == NULL || store == NULL) {
        return -1;
    }
    nd_idis_disconnect_record_t record;
    if (nd_store_read(store, offset, (uint8_t *)&record, sizeof(record)) != 0
        || record.magic != ND_IDIS_DISCONNECT_MAGIC) {
        return -1;
    }
    *snapshot = record.snapshot;
    return 0;
}
