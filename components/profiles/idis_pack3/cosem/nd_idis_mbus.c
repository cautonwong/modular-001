#include "components/profiles/idis_pack3/cosem/nd_idis_mbus.h"

#include <stddef.h>
#include <string.h>

#include "components/storage/memory/blobstore.h"

#define ND_IDIS_MBUS_MAGIC 0x4D425532u
#define ND_IDIS_MBUS_CLIENTS_OFF 4u
#define ND_IDIS_MBUS_TAIL_OFF \
    (ND_IDIS_MBUS_CLIENTS_OFF \
     + (uint32_t)(ND_MBUS_CHANNELS * sizeof(nd_mbus_client_t)))
#define ND_IDIS_MBUS_TAIL_BYTES \
    ((uint32_t)(sizeof(nd_idis_mbus_t) \
                - offsetof(nd_idis_mbus_t, values)))
#define ND_IDIS_MBUS_WIRE_BYTES \
    (ND_IDIS_MBUS_TAIL_OFF + ND_IDIS_MBUS_TAIL_BYTES)

void nd_idis_mbus_init(nd_idis_mbus_t *mbus)
{
    if (mbus == NULL) {
        return;
    }
    memset(mbus, 0, sizeof(*mbus));
    mbus->state = nd_mbus_init(&mbus->state_storage);
    for (uint8_t channel = 0; channel < ND_MBUS_CHANNELS; channel++) {
        nd_mbus_client_at(mbus->state, channel)->port_index =
            channel < 2 ? 1 : 2; /* two ports, two channels each by default */
    }
    for (uint8_t port = 0; port < ND_IDIS_MBUS_PORTS; port++) {
        mbus->port_speed[port] = ND_IDIS_MBUS_PORT_SPEED_DEFAULT;
    }
}

int nd_idis_mbus_save(const nd_idis_mbus_t *mbus, nd_store_t *store,
                      uint32_t offset)
{
    uint32_t magic = ND_IDIS_MBUS_MAGIC;
    nd_blobstore_writer_t writer = {
        .store = store, .offset = offset, .written = 0u,
        .crc = ND_BLOBSTORE_CRC16_INIT,
    };

    const nd_mbus_client_t *clients = mbus != NULL
        ? nd_mbus_client_at_const(mbus->state, 0) : NULL;

    if (clients == NULL || store == NULL
        || nd_blobstore_writer_write(&writer, &magic, sizeof(magic)) != 0
        || nd_blobstore_writer_write(&writer, clients,
                                     ND_MBUS_CHANNELS * sizeof(*clients)) != 0
        || nd_blobstore_writer_write(&writer, &mbus->values,
                                     ND_IDIS_MBUS_TAIL_BYTES) != 0) {
        return -1;
    }
    return nd_blobstore_writer_finish(&writer);
}

int nd_idis_mbus_load(nd_idis_mbus_t *mbus, nd_store_t *store, uint32_t offset)
{
    uint32_t magic = 0u;
    nd_mbus_client_t *clients = mbus != NULL
        ? nd_mbus_client_at(mbus->state, 0) : NULL;

    if (mbus == NULL || store == NULL || clients == NULL
        || nd_blobstore_verify_prefix(store, offset,
                                      ND_IDIS_MBUS_WIRE_BYTES) != 0
        || nd_store_read(store, offset, (uint8_t *)&magic,
                         sizeof(magic)) != 0
        || magic != ND_IDIS_MBUS_MAGIC
        || nd_store_read(store, offset + ND_IDIS_MBUS_CLIENTS_OFF,
                         (uint8_t *)clients,
                         ND_MBUS_CHANNELS * sizeof(*clients)) != 0
        || nd_store_read(store, offset + ND_IDIS_MBUS_TAIL_OFF,
                         (uint8_t *)&mbus->values,
                         ND_IDIS_MBUS_TAIL_BYTES) != 0) {
        return -1;
    }
    for (uint8_t channel = 0; channel < ND_MBUS_CHANNELS; channel++) {
        if (mbus->capture_count[channel] > ND_IDIS_MBUS_CAPTURE_MAX
            || mbus->device_id_len[channel][0]
                   > sizeof(mbus->device_id[channel][0])
            || mbus->device_id_len[channel][1]
                   > sizeof(mbus->device_id[channel][1])) {
            goto invalid;
        }
    }
    return 0;
invalid:
    nd_idis_mbus_init(mbus);
    return -1;
}
