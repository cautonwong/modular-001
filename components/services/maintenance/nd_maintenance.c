#include "components/services/maintenance/nd_maintenance.h"

#include <stddef.h>

struct nd_maintenance {
    uint8_t state;
    uint8_t checksum;
    uint32_t confirmation;
};

_Static_assert(sizeof(struct nd_maintenance) <= ND_MAINTENANCE_STORAGE_BYTES,
               "nd_maintenance_storage_t is too small");
_Static_assert(_Alignof(struct nd_maintenance)
                   <= _Alignof(nd_maintenance_storage_t),
               "nd_maintenance_storage_t is under-aligned");

nd_maintenance_t *nd_maintenance_init(nd_maintenance_storage_t *storage)
{
    if (storage == NULL) {
        return NULL;
    }
    *storage = (nd_maintenance_storage_t){0};
    return nd_maintenance_of(storage);
}

void nd_maintenance_abort(nd_maintenance_t *maintenance)
{
    if (maintenance != NULL) {
        *maintenance = (nd_maintenance_t){0};
    }
}

static int reject(nd_maintenance_t *maintenance, uint8_t byte)
{
    maintenance->checksum = 0;
    maintenance->state = byte == ND_MAINTENANCE_START ? 1u : 0u;
    return -1;
}

int nd_maintenance_feed(nd_maintenance_t *maintenance, uint8_t byte,
                        nd_maintenance_release_t release, void *ctx)
{
    if (maintenance == NULL || release == NULL) {
        return -1;
    }
    switch (maintenance->state) {
    case 0:
        if (byte == ND_MAINTENANCE_START) {
            maintenance->state = 1;
            maintenance->checksum = 0;
        }
        return 0;
    case 1:
        maintenance->checksum ^= byte;
        if (byte != ND_MAINTENANCE_LENGTH) {
            return reject(maintenance, byte);
        }
        maintenance->state = 2;
        return 0;
    case 2:
        maintenance->checksum ^= byte;
        if (byte != ND_MAINTENANCE_RELEASE) {
            return reject(maintenance, byte);
        }
        maintenance->state = 3;
        maintenance->confirmation = 0;
        return 0;
    case 3:
    case 4:
    case 5:
    case 6:
        maintenance->checksum ^= byte;
        maintenance->confirmation = (maintenance->confirmation << 8) | byte;
        maintenance->state++;
        return 0;
    case 7:
        if (byte != maintenance->checksum) {
            return reject(maintenance, byte);
        }
        maintenance->state = 0;
        return release(ctx, maintenance->confirmation) == 0 ? 1 : -1;
    default:
        maintenance->state = 0;
        return -1;
    }
}
