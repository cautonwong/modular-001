#ifndef ND_PROFILES_STATEGRID_CONTEXT_VIEW_H
#define ND_PROFILES_STATEGRID_CONTEXT_VIEW_H

#include <stdint.h>
#include <time.h>

#include "components/core/ports/meter_base_queries.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"

/* Consumer-defined view of the State Grid composition context. The object
 * handlers keep the product's `void *ctx` opaque; the target implements the
 * accessors against its own context and remains the only owner of the full
 * struct (board state, stores, protocol channels). */

typedef struct stategrid_context_t stategrid_context_t;

/* CONNECT configuration the product keeps for object 0x4400 reads. It mirrors
 * the 38-byte wire DTO until the protocol public header forwards to
 * nd698_types.h (S4), when this target copy is replaced. */
typedef struct {
    uint16_t pro_ver;
    uint8_t protocal_conformance[8];
    uint8_t function_conformance[16];
    uint16_t send_frm_size;
    uint16_t recv_frm_size;
    uint8_t client_win_size;
    uint16_t client_apdu_size;
    uint32_t connect_time;
    uint8_t connect_mode;
} stg698_connect_t;

const struct tm *nd_sg_profile_time(const stategrid_context_t *ctx);
struct tm *nd_sg_profile_time_mut(stategrid_context_t *ctx);
uint8_t *nd_sg_profile_scratch(void *ctx);
void *nd_sg_profile_demand(const stategrid_context_t *ctx);
void *nd_sg_profile_report_ctx(const stategrid_context_t *ctx);
stg698_connect_t nd_sg_profile_connect(const stategrid_context_t *ctx);
/* Implemented by the target protocol adapter. */
stg698_connect_t stategrid_698_default_connect(uint8_t channel);
uint8_t read_mcu_rtc(uint8_t addr, struct tm *time);
uint8_t write_mcu_rtc(uint8_t addr, uint8_t *buf, uint16_t len);
void opreate_second_pluse(uint8_t mode);
void save_relay_state(stategrid_context_t *instance);
int stategrid_dl698_disconnect(void *instance, uint8_t client,
                               uint8_t channel);
int stategrid_dl698_disconnect_all_channel(void *instance, uint8_t client);

/* 698 helpers the target used to borrow from the protocol: the OAD header
 * bytes and the meter-base session lookups. */
static inline uint8_t stategrid_698_logic_name(uint8_t *buf, uint16_t oi)
{
    uint8_t *p = buf;

    *p++ = 0x09; /* A-XDR octet-string tag, same as TYPE_octet_string */
    *p++ = 2;
    *p++ = (uint8_t)(oi >> 8);
    *p++ = (uint8_t)oi;
    return (uint8_t)(p - buf);
}

static inline uint8_t stategrid_698_connect_status(void *instance,
                                                   uint8_t client_index)
{
    uint8_t channel;
    int32_t current;

    if (!nd_mb_get_valid(instance)) {
        return 0;
    }
    current = nd_mb_get_current_connect_channel(instance, client_index);
    if ((current < 0) || (current >= 4)) {
        return 0;
    }
    channel = (uint8_t)current;
    return (uint8_t)nd_mb_get_connect_status(instance, channel, client_index);
}

static inline uint32_t stategrid_698_esam_timeout(void *instance,
                                                  uint8_t client_index)
{
    int32_t current;

    if (!nd_mb_get_valid(instance)) {
        return 0;
    }
    current = nd_mb_get_current_connect_channel(instance, client_index);
    if ((current < 0) || (current >= 4)) {
        return 0;
    }
    return (uint32_t)nd_mb_get_esam_connect_timeout(
        instance, (uint16_t)current, client_index);
}

/* The legacy object rows pass the context itself as the resource port. */
static inline void *stategrid_resource_port(const stategrid_context_t *ctx)
{
    return (void *)ctx;
}

#endif
