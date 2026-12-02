#ifndef ND_TARGET_STATEGRID_CONTEXT_H
#define ND_TARGET_STATEGRID_CONTEXT_H

#include <stddef.h>
#include <stdint.h>
#include <time.h>

#include "targets/stategrid_meter/app/dl698_report_port.h"
#include "targets/stategrid_meter/app/dl698_record_port.h"
#include "components/protocol/dl698/parameter_port.h"
#include "targets/stategrid_meter/app/display/display_data_port.h"
#include "targets/stategrid_meter/app/freeze/freeze_data_port.h"
#include "targets/stategrid_meter/app/events/event_data_port.h"
#include "components/core/ports/meter_base.h"
#include "components/core/ports/platform.h"
#include "components/core/ports/record_storage.h"
#include "components/core/ports/resource_access.h"
#include "components/core/fifo/fifo.h"
#include "components/core/types/list.h"
#include "domain/common/timer.h"
#include "targets/stategrid_meter/app/display/backlight.h"
#include "domain/load_control/relay_status.h"
#include "targets/stategrid_meter/app/relay_control_ui.h"
#include "domain/metering/metering_input.h"
#include "infra/drivers/storage/block/block_ops.h"
#include "infra/memory/arena.h"
#include "infra/storage/pulse_snapshot.h"
#include "targets/stategrid_meter/board/board_state.h"
#include "targets/stategrid_meter/upgrade/upgrade_info.h"

struct mbase_control_block_t;
struct nd_demand_adapter;
struct load_control_state;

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

stg698_connect_t stategrid_698_default_connect(uint8_t channel);

struct nd_fr698_report_state {
    uint8_t rtc_cnt;
    uint16_t report_flag;
};

/* The stategrid_meter composition context: the resource lists, the protocol
 * channel state and the persistent cache pointers used by the product. */
typedef struct stategrid_context_t
{
    struct list_head dev_list;
    struct list_head map_list;
    uint8_t ram_device;
    uint8_t resource_block;
    uint8_t *apdu_cache;
    /* 698 engine scratch and one shared frame/TX buffer; both are allocated
     * from the 698 resource block once in the composition root. */
    uint8_t *dl698_scratch;
    uint8_t *dl698_tx;
    struct tm time;
    struct upgrade_info_t upgrade_info;
    struct fifo_t pipe_rtc;
    struct fifo_t pipe_key;
    struct fifo_t pipe_uart[4];
    uint8_t ac_power_status;
    uint8_t reset_flag;
    uint8_t need_data_recovery;
    uint32_t ac_power_off_sec_cnt;
    uint32_t ms;
    struct mbase_control_block_t *mbase;
    uint8_t demand_arena_buffer[256];
    nd_arena_t demand_arena;
    struct nd_demand_adapter *demand;
    /* Energy snapshot: the block adapter and the store storage live in the
     * instance, not in file-scope globals. legacy_energy_offset is the
     * measured 172-byte power-off record; the flag and EC2 indices are the
     * other sources the first-boot adoption mirrors from Check_EC_recover. */
    nd_eeprom_block_t energy_block;
    nd_pulse_snapshot_storage_t energy_store_storage;
    nd_pulse_store_t *energy_store;
    uint32_t legacy_energy_offset;
    uint32_t legacy_energy_flag_offset;
    uint32_t legacy_energy_ec2_energy_index;
    uint32_t legacy_energy_ec2_month_index;
    uint8_t storage_fault;
    struct fifo_t *meter_events;
    struct fifo_t *lowpower_events;
    struct fifo_t *records;
    nd_dl698_report_ctx_t *dl698_report_ctx;
    const nd_dl698_record_port_t *dl698_record_port;
    void *dl698_record_ctx;
    nd_platform_port_t platform;
    nd_record_storage_port_t record_storage;
    nd_resource_port_t resource;
    nd_timer_port_t timer;
    nd_backlight_port_t backlight;
    nd_relay_status_port_t relay_status;
    nd_metering_input_port_t metering_input;
    nd_dl698_parameter_port_t parameter;
    const nd_display_data_port_t *display_data;
    const nd_freeze_data_port_t *freeze_data;
    const nd_event_data_port_t *event_data;
    const nd_meter_base_port_t *meter_base;
    struct nd_fr698_report_state fr698_report;
    relay_control_ui_state_t relay_ui;
    /* Relay load control owns a fixed arena in the instance like demand. */
    uint8_t relay_state_buffer[128];
    nd_arena_t relay_state_arena;
    struct load_control_state *relay_control;
    stg698_connect_t cfg_connect;
    stategrid_board_state_t *board;
} stategrid_context_t;

static inline const nd_platform_port_t *stategrid_platform_port(
    const stategrid_context_t *ctx)
{
    return ctx != NULL ? &ctx->platform : NULL;
}

static inline const nd_record_storage_port_t *stategrid_record_storage_port(
    const stategrid_context_t *ctx)
{
    return ctx != NULL ? &ctx->record_storage : NULL;
}

static inline const nd_resource_port_t *stategrid_resource_port(
    const stategrid_context_t *ctx)
{
    return ctx != NULL ? &ctx->resource : NULL;
}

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

/* 698 link operations the mappers call; the composition root owns the link
 * table in stategrid_meter_entry.c. */
int stategrid_dl698_disconnect(void *instance, uint8_t client,
                               uint8_t channel);
int stategrid_dl698_disconnect_all_channel(void *instance, uint8_t client);
int stategrid_dl698_active_report(void *instance);
int stategrid_dl698_read_record_data(void *instance, uint8_t *buf,
                                     uint32_t record_oad,
                                     uint32_t capture_oad, uint8_t last_no,
                                     uint16_t bufsize);

static inline const nd_timer_port_t *stategrid_timer_port(
    const stategrid_context_t *ctx)
{
    return ctx != NULL ? &ctx->timer : NULL;
}

static inline const nd_backlight_port_t *stategrid_backlight_port(
    const stategrid_context_t *ctx)
{
    return ctx != NULL ? &ctx->backlight : NULL;
}

static inline const nd_relay_status_port_t *stategrid_relay_status_port(
    const stategrid_context_t *ctx)
{
    return ctx != NULL ? &ctx->relay_status : NULL;
}

static inline const nd_metering_input_port_t *stategrid_metering_input_port(
    const stategrid_context_t *ctx)
{
    return ctx != NULL ? &ctx->metering_input : NULL;
}

static inline const nd_meter_base_port_t *stategrid_meter_base_port(
    const stategrid_context_t *ctx)
{
    return ctx != NULL ? ctx->meter_base : NULL;
}

void stategrid_context_init(stategrid_context_t *ctx);
void stategrid_context_set_mbase(stategrid_context_t *ctx,
                                 struct mbase_control_block_t *mbase);

#endif
