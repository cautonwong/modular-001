#include "components/services/metering/demand_registry.h"

#include <stddef.h>
#include <string.h>

struct nd_demand_registry {
    uint8_t count;
    const nd_demand_entry_config_t *entries;
    nd_demand_storage_t *demand_storage;
};

_Static_assert(sizeof(struct nd_demand_registry)
                   <= ND_DEMAND_REGISTRY_STORAGE_BYTES,
               "nd_demand_registry_storage_t is too small");
_Static_assert(_Alignof(struct nd_demand_registry)
                   <= _Alignof(nd_demand_registry_storage_t),
               "nd_demand_registry_storage_t is under-aligned");

static nd_demand_t *demand_at(const nd_demand_registry_t *registry,
                              uint8_t index)
{
    return nd_demand_of(&registry->demand_storage[index]);
}

nd_demand_registry_t *nd_demand_registry_init(
    nd_demand_registry_storage_t *storage,
    const nd_demand_registry_config_t *config)
{
    if (storage == NULL || config == NULL || config->entries == NULL
        || config->demand_storage == NULL || config->count == 0) {
        return NULL;
    }
    memset(storage, 0, sizeof(*storage));
    nd_demand_registry_t *registry = nd_demand_registry_of(storage);
    registry->count = config->count;
    registry->entries = config->entries;
    registry->demand_storage = config->demand_storage;
    for (uint8_t index = 0; index < config->count; index++) {
        if (nd_demand_init(&config->demand_storage[index],
                           &config->entries[index].config) == NULL) {
            return NULL;
        }
    }
    return registry;
}

void nd_demand_registry_on_second(nd_demand_registry_t *registry)
{
    if (registry == NULL) {
        return;
    }
    for (uint8_t index = 0; index < registry->count; index++) {
        const int32_t *power = registry->entries[index].power;
        if (power != NULL) {
            nd_demand_on_second(demand_at(registry, index), *power);
        }
    }
}

void nd_demand_registry_on_minute(nd_demand_registry_t *registry,
                                  nd_demand_update_cb_t callback, void *ctx)
{
    if (registry == NULL) {
        return;
    }
    for (uint8_t index = 0; index < registry->count; index++) {
        const nd_demand_entry_config_t *entry = &registry->entries[index];
        nd_demand_t *demand = demand_at(registry, index);
        nd_demand_update_t update = nd_demand_on_minute(demand);

        if (update != ND_DEMAND_NONE && callback != NULL) {
            callback(ctx, entry->output_oad, update,
                     nd_demand_value(demand), nd_demand_fee_value(demand));
        }
    }
}

void nd_demand_registry_reset(nd_demand_registry_t *registry)
{
    if (registry == NULL) {
        return;
    }
    for (uint8_t index = 0; index < registry->count; index++) {
        nd_demand_reset(demand_at(registry, index));
    }
}
