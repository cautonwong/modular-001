#ifndef ND_TARGET_STATEGRID_CONTEXT_H
#define ND_TARGET_STATEGRID_CONTEXT_H

#include <stddef.h>
#include <stdint.h>
#include <time.h>

#include "components/profiles/stategrid_single/include/dl698_report_port.h"
#include "components/protocol/dl698/nd_dl698_report_port.h"
#include "components/profiles/stategrid_single/persistence/legacy_energy_store.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_record_port.h"
#include "components/protocol/dl698/nd698_engine.h"
#include "components/protocol/dl698/parameter_port.h"
#include "targets/metering/stategrid_single/app/display/display_data_port.h"
#include "components/profiles/stategrid_single/include/freeze_data_port.h"
#include "components/profiles/stategrid_single/include/event_data_port.h"
#include "components/core/ports/meter_base_queries.h"
#include "components/core/ports/platform.h"
#include "components/core/ports/record_storage.h"
#include "components/core/ports/resource_access.h"
#include "components/core/types/nd_span.h"
#include "components/core/fifo/fifo.h"
#include "components/core/utils/list.h"
#include "components/protocol/dl645/nd645_engine.h"
#include "components/protocol/dl698/nd698_frame.h"
#include "components/storage/engine/pulse_store.h"
#include "domains/common/store.h"
#include "domains/common/timer.h"
#include "domains/metering/metering.h"
#include "domains/telemetry/freeze/backfill.h"
#include "targets/metering/stategrid_single/app/display/backlight.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_connect_security_port.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_security_port.h"
#include "targets/metering/stategrid_single/security/dl698_esam_port.h"
#include "domains/power_control/load_control/relay_status.h"
#include "domains/power_control/load_control/load_control.h"
#include "targets/metering/stategrid_single/app/relay_control_ui.h"
#include "domains/metering/metering_input.h"
#include "domains/telemetry/events/mac_suspend.h"
#include "infra/drivers/storage/block/block_ops.h"
#include "components/storage/engine/pulse_snapshot.h"
#include "components/profiles/stategrid_single/include/demand_adapter.h"
#include "targets/metering/stategrid_single/board/board_state.h"
#include "targets/metering/stategrid_single/upgrade/upgrade_info.h"
#include "components/profiles/stategrid_single/include/context_view.h"
#include "app_core.h"

struct mbase_control_block_t;
struct stategrid_context_t;

/* RS485-1, the PLC module and IR carry the three 698 channels this product
 * has; the context and the 698 block are sized from this count. */
#define STG_698_LINK_COUNT 3u

typedef struct {
    uint8_t id;
    uint8_t channel;
    void *engine;
    void *meter;
    struct fifo_t *in;
    struct fifo_t *out;
    nd_dl698_record_ctx_t record_ctx;
    nd_dl698_report_ctx_t report_ctx;
    nd_dl698_security_ctx_t security_ctx;
    nd_dl698_esam_ctx_t esam_ctx;
    nd_dl698_connect_ctx_t connect_ctx;
    nd698_rx_frame_t shadow;
    nd_mut_span_t rx;
} stategrid_698_link_t;

typedef struct {
    void *engine;
    void *meter;
    nd645_effect_t effects[4];
} stategrid_645_link_t;

struct nd_energy_ledger {
    struct mbase_control_block_t *mbase_cb;
    struct stategrid_context_t *instance;
    nd_pulse_store_t *store;
    const nd_store_t *legacy_store;
    nd_store_t legacy_store_impl;
    nd_store_t parameter_store;
    uint32_t legacy_offset;
    uint32_t legacy_flag_offset;
    uint32_t ec2_energy_index;
    uint32_t ec2_month_index;
    uint8_t restore_pending;
    /* Pulses counted while the base is not restored. They were never appended
     * durably (the snapshot store has no append), so they live only here and
     * a power cut during the window loses them. */
    uint32_t pending[2][ND_TARIFF_SLOTS];
};

stg698_connect_t stategrid_698_default_connect(uint8_t channel);

struct nd_fr698_report_state {
    uint8_t rtc_cnt;
    uint16_t report_flag;
};

/* One instance work area replaces the nested event/report stack locals that
 * dominated the worst-case .ci stack (recv_record_process 928 B, list_update
 * 784 B, event_out 504 B). The record pass and the report commit never run at
 * the same time: the record pass posts its record id into the ring and the
 * top-level loop drains one id per pass, so one union serves both. The
 * verify window is separate because an indexed write runs while either the
 * record pass or the report wire is live. */
#define STG_EVENT_RECORD_MAX 400u
#define STG_EVENT_CAPTURE_SLOTS (50u + 1u)
#define STG_EVENT_CAPTURE_VALUE_MAX 200u
#define STG_REPORT_LIST_WIRE_BYTES 248u
#define STG_REPORT_COMMIT_QUEUE 16u

typedef struct stg_work_area {
    union {
        struct {
            uint8_t data[STG_EVENT_RECORD_MAX];
            uint8_t capture_value[STG_EVENT_CAPTURE_VALUE_MAX];
            uint32_t captures[STG_EVENT_CAPTURE_SLOTS];
        } record;
        struct {
            uint8_t wire[STG_REPORT_LIST_WIRE_BYTES];
            nd_dl698_report_list_t list;
        } report;
        struct {
            legacy_energy_workspace_t ws;
        } energy;
    } work;
    uint8_t verify[128];
    /* Fixed hand-off from the event record pass to the top-level loop. The
     * ring is full only if more than STG_REPORT_COMMIT_QUEUE events commit in
     * one loop pass; the post then drops the oldest id, matching the legacy
     * event FIFO's overwrite-on-full policy. */
    uint16_t commit_id[STG_REPORT_COMMIT_QUEUE];
    uint8_t commit_head;
    uint8_t commit_tail;
} stg_work_area_t;

_Static_assert(sizeof(((stg_work_area_t *)0)->work.record)
                   == STG_EVENT_RECORD_MAX + STG_EVENT_CAPTURE_VALUE_MAX
                      + STG_EVENT_CAPTURE_SLOTS * 4u,
               "record work layout changed; re-check the report member size");
_Static_assert(sizeof(((stg_work_area_t *)0)->work.report)
                   >= STG_REPORT_LIST_WIRE_BYTES
                      + ND_DL698_REPORT_LIST_MAX * 4u,
               "report work layout smaller than one encoded list");

/* The stategrid_meter composition context: the resource lists, the protocol
 * channel state and the persistent cache pointers used by the product. */
struct resource_table_t;

typedef struct stategrid_context_t
{
#ifdef ND_RESOURCE_TOOL_TEST
    const struct resource_table_t *resource_table;
#endif
    uint16_t resource_used[4];
    uint8_t *apdu_cache;
    /* 698 engine scratch and one shared frame/TX buffer; both are allocated
     * from the 698 resource block once in the composition root. */
    uint8_t *dl698_scratch;
    uint8_t *dl698_tx;
    /* One APDU work area serves every 698 link; its owner serializes use. */
    nd698_apdu_work_t *dl698_work;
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
    nd_demand_adapter_storage_t demand_storage;
    struct nd_demand_adapter *demand;
    /* Energy snapshot: the block adapter and the store storage live in the
     * instance, not in file-scope globals. legacy_energy_offset is the
     * measured 172-byte power-off record; the flag and EC2 indices are the
     * other sources the first-boot adoption mirrors from Check_EC_recover. */
    nd_eeprom_block_t energy_block;
    nd_pulse_snapshot_storage_t energy_store_storage;
    nd_pulse_store_t *energy_store;
    metering_storage_t energy_storage;
    metering_state_t *energy;
    struct nd_energy_ledger ledger;
    stategrid_698_link_t dl698_links[STG_698_LINK_COUNT];
    stategrid_645_link_t dl645_link;
    uint32_t legacy_energy_offset;
    uint32_t legacy_energy_flag_offset;
    uint32_t legacy_energy_ec2_energy_index;
    uint32_t legacy_energy_ec2_month_index;
    uint8_t storage_fault;
    /* MAC-error suspension state; the event engine owns it per instance. */
    nd_mac_suspend_state_storage_t mac_suspend;
    struct fifo_t *meter_events;
    struct fifo_t *lowpower_events;
    struct fifo_t *records;
    nd_dl698_report_ctx_t *dl698_report_ctx;
    const nd_dl698_record_port_t *dl698_record_port;
    void *dl698_record_ctx;
    const nd_display_data_port_t *display_data;
    const nd_freeze_data_port_t *freeze_data;
    struct nd_fr698_report_state fr698_report;
    relay_control_ui_state_t relay_ui;
    /* Relay load control owns instance storage like demand. */
    load_control_storage_t relay_control_storage;
    struct load_control_state *relay_control;
    stg698_connect_t cfg_connect;
    stategrid_board_state_t *board;
    nd_app_core_t core;
    stg_work_area_t work;
} stategrid_context_t;

static inline void *stategrid_record_storage_port(
    const stategrid_context_t *ctx)
{
    return (void *)ctx;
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

static inline void *stategrid_timer_port(const stategrid_context_t *ctx)
{
    return (void *)ctx;
}

static inline void *stategrid_backlight_port(const stategrid_context_t *ctx)
{
    return (void *)ctx;
}

static inline void *stategrid_relay_status_port(const stategrid_context_t *ctx)
{
    return (void *)ctx;
}

static inline void *stategrid_metering_input_port(const stategrid_context_t *ctx)
{
    return (void *)ctx;
}

void stategrid_context_init(stategrid_context_t *ctx);
void stategrid_context_set_mbase(stategrid_context_t *ctx,
                                 struct mbase_control_block_t *mbase);

#endif
