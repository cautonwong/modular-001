#include "targets/idis_ip_meter_freertos/cosem/nd_idis_profiles.h"

#include <string.h>

#include "targets/idis_ip_meter_freertos/mapper_idis/nd_idis_ids.h"

int nd_idis_profiles_init(nd_idis_profiles_t *profiles,
                          const nd_idis_profile_config_t *configs,
                          uint8_t count, uint8_t reset_legacy)
{
    if (profiles == NULL || configs == NULL || count > ND_IDIS_PROFILE_MAX) {
        return -1;
    }
    memset(profiles, 0, sizeof(*profiles));
    uint8_t legacy = 0;
    for (uint8_t index = 0; index < count; index++) {
        const nd_idis_profile_config_t *config = &configs[index];
        int status = nd_idis_profile_init(
            &profiles->items[index], config->store, config->base_offset,
            config->capacity, config->slot_size, config->sector_size,
            &config->store_opts, &config->ln, config->clock, config->captures,
            config->capture_count, config->capture_period, config->compressed,
            config->delta);
        if (status == ND_PROFILE_STORE_LEGACY_IMAGE) {
            if (reset_legacy == 0) {
                legacy = 1;
            } else if (nd_profile_store_reset(
                           &profiles->items[index].store) != 0) {
                return -1;
            }
            continue;
        }
        if (status != 0) {
            return -1;
        }
    }
    profiles->count = count;
    if (legacy != 0) {
        for (uint8_t index = 0; index < count; index++) {
            nd_profile_store_hold(&profiles->items[index].store);
        }
    }
    return 0;
}

void nd_idis_profiles_bind_port(nd_idis_profiles_t *profiles,
                                const nd_cosem_port_t *port)
{
    if (profiles == NULL) {
        return;
    }
    for (uint8_t index = 0; index < profiles->count; index++) {
        profiles->items[index].port = port;
    }
}

nd_idis_profile_state_t *nd_idis_profiles_find(nd_idis_profiles_t *profiles,
                                               const nd_obis_t *ln)
{
    if (profiles == NULL || ln == NULL) {
        return NULL;
    }
    for (uint8_t index = 0; index < profiles->count; index++) {
        if (nd_obis_eq(ln, &profiles->items[index].ln)) {
            return &profiles->items[index];
        }
    }
    return NULL;
}

int nd_idis_profiles_legacy_held(const nd_idis_profiles_t *profiles)
{
    if (profiles == NULL) {
        return 0;
    }
    for (uint8_t index = 0; index < profiles->count; index++) {
        if (profiles->items[index].store.legacy != 0) {
            return 1;
        }
    }
    return 0;
}

int nd_idis_profiles_release_legacy(nd_idis_profiles_t *profiles)
{
    if (profiles == NULL) {
        return -1;
    }
    if (!nd_idis_profiles_legacy_held(profiles)) {
        return 0;
    }
    for (uint8_t index = 0; index < profiles->count; index++) {
        if (nd_profile_store_reset(&profiles->items[index].store) != 0) {
            for (uint8_t hold = 0; hold < profiles->count; hold++) {
                nd_profile_store_hold(&profiles->items[hold].store);
            }
            return -1;
        }
    }
    return 0;
}

int nd_idis_profiles_reset(nd_idis_profiles_t *profiles,
                           nd_idis_profile_state_t *profile)
{
    if (profiles == NULL || profile == NULL
        || nd_idis_profiles_legacy_held(profiles)) {
        return -1;
    }
    return nd_profile_store_reset(&profile->store);
}

int nd_idis_profiles_on_second(nd_idis_profiles_t *profiles,
                               const nd_cosem_port_t *port, uint8_t client_sap,
                               const nd_clock_value_t *now)
{
    if (profiles == NULL || port == NULL || now == NULL) {
        return -1;
    }
    int captured = 0;
    for (uint8_t index = 0; index < profiles->count; index++) {
        int result = nd_idis_profile_on_second(&profiles->items[index], port,
                                               client_sap, now);
        if (result < 0) {
            return -1;
        }
        captured += result;
    }
    return captured;
}
