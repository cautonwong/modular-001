#include "targets/host/composition.h"

#include <string.h>

#include "components/profiles/stategrid_single/persistence/legacy_energy_store.h"
#include "components/profiles/stategrid_single/persistence/legacy_tariff_parser.h"

struct host_composition {
    nd_store_t *energy_store;
    nd_parameter_store_t *parameters;
    uint32_t energy_block_offset;
    metering_storage_t metering_storage;
    metering_state_t *metering;
    nd_demand_storage_t demand_storage;
    nd_demand_t *demand;
    load_control_storage_t load_storage;
    load_control_state_t *load;
    nd_tariff_table_t tariff;
    meter_application_storage_t application_storage;
    meter_application_t *application;
};

_Static_assert(sizeof(struct host_composition)
                   <= HOST_COMPOSITION_STORAGE_BYTES,
               "host_composition_storage_t is too small");
_Static_assert(_Alignof(struct host_composition)
                   <= _Alignof(host_composition_storage_t),
               "host_composition_storage_t is under-aligned");

host_composition_t *host_composition_init(host_composition_storage_t *storage,
                                          const host_config_t *config)
{
    if (storage == NULL || config == NULL || config->energy_store == NULL
        || config->parameters == NULL) {
        return NULL;
    }

    memset(storage, 0, sizeof(*storage));
    host_composition_t *composition = host_composition_of(storage);

    composition->metering =
        metering_init(&composition->metering_storage, &config->metering);
    if (composition->metering == NULL) {
        return NULL;
    }

    composition->demand =
        nd_demand_init(&composition->demand_storage, &config->demand);
    if (composition->demand == NULL) {
        return NULL;
    }

    composition->load = load_control_init(&composition->load_storage);
    if (composition->load == NULL) {
        return NULL;
    }

    composition->energy_store = config->energy_store;
    composition->parameters = config->parameters;
    composition->energy_block_offset = config->energy_block_offset;
    nd_tariff_table_init(&composition->tariff);
    composition->application =
        meter_application_init(&composition->application_storage,
                               composition->metering, composition->demand,
                               composition->load, &composition->tariff);
    if (composition->application == NULL) {
        return NULL;
    }
    return composition;
}

int host_composition_boot(host_composition_t *composition)
{
    if (legacy_energy_load(composition->energy_store, composition->energy_block_offset,
                           composition->metering) != 0) {
        return -1;
    }
    if (legacy_tariff_load(composition->parameters, &composition->tariff) != 0) {
        return -1;
    }
    return 0;
}

void host_composition_set_load_command(host_composition_t *composition,
                                       uint8_t command)
{
    load_control_set_command(composition->load, command);
}

void host_composition_second(host_composition_t *composition,
                             const host_tick_t *tick)
{
    meter_application_on_second(composition->application, tick);
}

int host_composition_save(host_composition_t *composition)
{
    return legacy_energy_save(composition->energy_store,
                              composition->energy_block_offset,
                              composition->metering);
}

void host_composition_status(const host_composition_t *composition,
                             host_status_t *status)
{
    const meter_status_t *application_status =
        meter_application_status(composition->application);

    status->fee = application_status->fee;
    status->day_table = application_status->day_table;
    status->relay_connected = application_status->relay_connected;
    status->demand = nd_demand_value(composition->demand);
    status->energy_0_01_kwh = metering_read(composition->metering,
                                            ND_ENERGY_FORWARD, 0,
                                            ND_ENERGY_RES_0_01_KWH);
}
