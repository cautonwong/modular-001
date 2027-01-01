/* Unified State Grid cardinality-1 adapters:
 *   - shared persistence/datetime/capture helpers
 *   - freeze data port (sg_freeze_*, nd_freeze_data_port)
 *   - display data port (sg_display_*, nd_display_data_port)
 *   - display control (check_RtcBat_volt, backlight_pro)
 *   - relay control (save_relay_state, relay_control_second, relay_control_led)
 *   - meter base view & queries (nd_mb_*)
 */

#include "targets/metering/stategrid_single/app/sg_adapters.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#include "components/core/ports/meter_base_queries.h"
#include "components/core/ports/resource_access.h"
#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/include/app_config.h"
#include "components/profiles/stategrid_single/include/dl698_report_adapter.h"
#include "components/profiles/stategrid_single/include/fr_645_report.h"
#include "components/profiles/stategrid_single/include/freeze_data_port.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/message.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/include/meter_wire_status.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "components/profiles/stategrid_single/persistence/legacy_control_block.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/protocol/dl698/nd_dl698_object_port.h"
#include "domains/power_control/load_control/load_control.h"
#include "domains/telemetry/events/event_id.h"
#include "targets/metering/stategrid_single/app/display/backlight.h"
#include "targets/metering/stategrid_single/app/display/backlight_control.h"
#include "targets/metering/stategrid_single/app/display/display_data_port.h"
#include "targets/metering/stategrid_single/app/display_control_adapter.h"
#include "targets/metering/stategrid_single/app/events/events_applications.h"
#include "targets/metering/stategrid_single/app/metering/metering_applications.h"
#include "targets/metering/stategrid_single/app/relay_control_adapter.h"
#include "targets/metering/stategrid_single/app/relay_control_ui.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/board/board_io.h"
#include "targets/metering/stategrid_single/board/board_state.h"
#include "targets/metering/stategrid_single/board/relay_config.h"
#include "targets/metering/stategrid_single/protocol698/resource_map.h"
#include "targets/metering/stategrid_single/tools/app_resource_tool/resource_tool.h"

#define MBASE_OF(ctx) (((stategrid_context_t *)(ctx))->mbase)
#define PERSISTENT_OFF(offset) \
    ((uint16_t)((uint32_t)(offset) - nd_mbase_offset_persistent_section_start()))

/* -------------------------------------------------------------------------
 * Shared helpers (reused by sg_record_engine.c)
 * ------------------------------------------------------------------------- */

__attribute__((noinline))
#ifdef __arm__
void sg_persist_io_arm(uint32_t off, uint8_t *buf, uint16_t len, uint8_t is_write)
{
    void *ctx = stategrid_arm_ctx();
#else
void sg_persist_io(void *ctx, uint32_t off, uint8_t *buf, uint16_t len,
                   uint8_t is_write)
{
#endif
    sg_ee_region_io(ctx, SG_EE_PERSIST, PERSISTENT_OFF(off), buf, len, is_write);
}

__attribute__((noinline))
void sg_tm_to_wire7(const struct tm *when, int round_minute, uint8_t *out7)
{
    uint8_t tmp[7];

    rtc_format_change_from_tm((struct tm *)(uintptr_t)when, tmp);
    if (round_minute) {
        tmp[0] = 0u;
    }
    mem_swap_cpy(out7, tmp, 7u);
}

__attribute__((noinline))
void sg_datetime_payload(uint32_t oad, const struct tm *when,
                         int round_minute, uint8_t *out)
{
    uint32_to_buf_msb(oad, out);
    out[4] = 8u;
    out[5] = 0x1Cu;
    sg_tm_to_wire7(when, round_minute, &out[6]);
}

/* -------------------------------------------------------------------------
 * Freeze data adapter (freeze_data_port.h)
 * ------------------------------------------------------------------------- */

static const uint8_t k_freeze_oad_hi[6] = {
    0x02u, 0x03u, 0x04u, 0x06u, 0x05u, 0x00u,
};
static const uint8_t k_freeze_record[6] = {
    MinuteFreeze1, HourFreeze, DayFreeze, MonthFreeze, BillFreeze,
    InstantFreeze,
};

int sg_freeze_record_info(void *ctx, nd_freeze_key_t key,
                          nd_freeze_record_info_t *out)
{
    struct record_storage_id_info_t info;
    uint8_t kind = key.kind;

    if (out == NULL || kind >= 6u) {
        return -1;
    }
    uint32_t oad = 0x50000200u | ((uint32_t)k_freeze_oad_hi[kind] << 16);
    if (kind == ND_FREEZE_MINUTE) {
        oad += (uint32_t)(key.scheme & 0x07u) << 13;
    }
    if (get_record_id_info(ctx, oad, &info) < 0) {
        return -1;
    }
    uint8_t on_flash = (uint8_t)(kind <= ND_FREEZE_MONTH);
    out->save_index = info.save_index;
    out->sequence_index = info.sequence_index;
    out->capture_index = info.capture_index;
    out->depth_index = info.depth_index;
    out->on_flash = on_flash;
    out->default_depth = 0u;
    if (kind == ND_FREEZE_MINUTE) {
        out->area_bytes = (uint32_t)MinuteFreeze_SECTION_SIZE * 4096u;
        return 0;
    }
    uint32_t addr = 0u;
    uint16_t rec_id = (uint16_t)info.save_index;
    out->area_bytes = 0u;
    int ret = on_flash
        ? supply_event_flash_2_info(ctx, rec_id, &addr, &out->area_bytes,
                                    &out->default_depth)
        : supply_event_info(ctx, rec_id, &addr, &out->area_bytes,
                            &out->default_depth);
    return ret < 0 ? -1 : 0;
}

int sg_freeze_capture_bytes(void *ctx, uint8_t scheme, const uint8_t *capture,
                            uint32_t *out)
{
    uint8_t *tmpbuf =
        ctx != NULL ? ((stategrid_context_t *)ctx)->work.work.record.capture_value
                    : NULL;
    uint32_t offset = 10u;

    if (capture == NULL || out == NULL) {
        return -1;
    }
    const uint8_t *p = capture + 1;
    for (uint8_t n = capture[0]; n != 0u; n--, p += 4) {
        uint32_t obj = buf_to_uint32_msb((uint8_t *)(uintptr_t)p);
        if ((uint8_t)((obj >> 13) & 0x07u) != scheme) {
            continue;
        }
        int16_t len = nd_size(ctx, tmpbuf, obj);
        if (len > 0) {
            int ret = record_change_format(ctx, NULL, NULL, obj, 0u,
                                           RFC_GET_STORE_LEN);
            if (ret >= 0) {
                len = (int16_t)ret;
            }
        } else {
            len = 1;
        }
        offset += (uint32_t)len;
    }
    *out = offset;
    return 0;
}

int sg_freeze_record_create(void *ctx, nd_freeze_key_t key,
                            const struct tm *when)
{
    uint8_t payload[20];
    uint8_t kind = key.kind;
    uint8_t *arg = NULL;

    if (kind >= 6u) {
        return -1;
    }
    uint16_t record_id = (uint16_t)(k_freeze_record[kind]
                                    + (kind == ND_FREEZE_MINUTE
                                           ? (key.scheme & 0x07u) : 0u));
    if (when != NULL) {
        sg_datetime_payload(0x20210200u, when, kind == ND_FREEZE_INSTANT,
                            payload);
        arg = payload;
    }
    (void)recv_record_process(ctx, record_id, arg);
    return 0;
}

int sg_freeze_last_sequence(void *ctx, uint8_t scheme, uint32_t *out)
{
    uint8_t buf[20];

    if (out == NULL) {
        return -1;
    }
    memset(&buf[2], 0, 4u);
    if (stategrid_dl698_read_record_data(
            ctx, buf, 0x50020200u,
            0x20230200u + ((uint32_t)(scheme & 0x07u) << 13), 1u,
            sizeof(buf)) <= 0) {
        return -1;
    }
    *out = buf_to_uint32_msb(buf + 1 + CIRCULAR_OFFSET_SEQUENCE);
    return 0;
}

int sg_freeze_time_change_markers(void *ctx, uint32_t *before_seconds,
                                  uint32_t *after_seconds)
{
    uint8_t buffer[7];

    if (before_seconds == NULL || after_seconds == NULL) {
        return -1;
    }
    for (uint8_t i = 0u; i < 2u; i++) {
        if (sg_param_read(ctx, (uint16_t)(BeforSetT_Time + i), buffer,
                          sizeof(buffer)) < 0) {
            return -1;
        }
        *(i == 0u ? before_seconds : after_seconds) = dt_buf_to_second(buffer);
    }
    return 0;
}

static const nd_freeze_data_port_t freeze_data_table = {
    .record_info = sg_freeze_record_info,
    .capture_bytes = sg_freeze_capture_bytes,
    .record_create = sg_freeze_record_create,
    .last_sequence = sg_freeze_last_sequence,
    .time_change_markers = sg_freeze_time_change_markers,
};

const nd_freeze_data_port_t *nd_freeze_data_port(void)
{
    return &freeze_data_table;
}

/* -------------------------------------------------------------------------
 * Display data adapter (display_data_port.h)
 * ------------------------------------------------------------------------- */

static uint32_t display_energy_oad(nd_display_energy_dir_t direction,
                                   uint8_t tariff)
{
    uint32_t id = ((unsigned int)direction > 2u) ? 0u : (uint32_t)direction;
    return (id << 20) + 0x400u + tariff;
}

int sg_display_energy(void *ctx, nd_display_energy_dir_t direction,
                      uint8_t tariff, uint8_t *out)
{
    return nd_sg698_read_oad(ctx, display_energy_oad(direction, tariff),
                             out, 32u);
}

int sg_display_settlement(void *ctx, nd_display_energy_dir_t direction,
                          uint8_t tariff, uint8_t months_ago,
                          uint8_t *out, uint16_t capacity)
{
    return stategrid_dl698_read_record_data(
        ctx, out, 0x50050200u, display_energy_oad(direction, tariff),
        months_ago, capacity);
}

int sg_display_identity(void *ctx, nd_display_identity_t item, uint8_t *out)
{
    uint32_t oad;

    if (item == ND_DISPLAY_ID_METER_CONSTANT) {
        oad = 0x41090200u;
    } else if ((unsigned int)item - 1u > 2u) {
        return -1;
    } else {
        oad = 0x40000200u + ((uint32_t)item << 16);
    }
    return nd_sg698_read_oad(ctx, oad, out, 64u);
}

static const nd_display_data_port_t display_data_table = {
    .energy = sg_display_energy,
    .settlement = sg_display_settlement,
    .identity = sg_display_identity,
};

const nd_display_data_port_t *nd_display_data_port(void)
{
    return &display_data_table;
}

/* -------------------------------------------------------------------------
 * Display control adapter (display_control_adapter.h)
 * ------------------------------------------------------------------------- */

void check_RtcBat_volt(stategrid_context_t *instance)
{
    struct mbase_control_block_t *m = MBASE_OF(instance);
    stategrid_board_state_t *board = stategrid_board_root();
    nd_rtc_battery_state_t s = {
        .undervoltage = nd_mbase_RtcBat_UnderV_state(m),
        .counter = board->app.rtc_battery_counter,
    };

    nd_rtc_battery_tick(nd_mbase_voltage_battery(m),
                        RtcBat_Low_Level_Dwn, RtcBat_Low_Level_Up, &s);
    board->app.rtc_battery_counter = s.counter;
    nd_mbase_RtcBat_UnderV_state(m) = s.undervoltage;
}

__attribute__((noinline))
int backlight_pro(stategrid_context_t *instance, void *task,
                  struct message_t *mesg)
{
    (void)task;
    (void)mesg;
    struct mbase_control_block_t *m = MBASE_OF(instance);
    nd_backlight_inputs_t inputs = {
        .page_id = nd_mbase_Page_ID(m),
        .remote_alarm = (nd_mbase_sta(m) & F_RemoteAlarm) != 0,
        .alarm_minutes_active = nd_mbase_alarmmin(m) > 0,
        .current_limit_active = nd_mbase_imaxmin(m) > 0,
        .alarm_word = nd_mbase_blt_alarm(m),
        .rtc_battery_undervoltage = nd_mbase_RtcBat_UnderV_state(m) != 0,
    };
    uint16_t timer = nd_mbase_BackLightTmr(m);
    int on = nd_backlight_tick(&inputs, &timer);

    nd_mbase_BackLightTmr(m) = timer;
    nd_backlight_set(stategrid_backlight_port(instance), on);
    return on;
}

/* -------------------------------------------------------------------------
 * Relay control adapter (relay_control_adapter.h)
 * ------------------------------------------------------------------------- */

#define sg_relay_off_chk (stategrid_board_root()->relay_off_chk)
#define sg_relay_on_chk (stategrid_board_root()->relay_on_chk)

void save_relay_state(stategrid_context_t *instance)
{
    struct mbase_control_block_t *m = MBASE_OF(instance);
    uint16_t len = (uint16_t)(nd_mbase_offset_sta() - nd_mbase_offset_cmd()
                              + sizeof(nd_mbase_sta(m)));

    sg_persist_io(stategrid_resource_port(instance), nd_mbase_offset_cmd(),
                  (uint8_t *)&nd_mbase_cmd(m), len, 1u);
}

static void relay_switch_event(void *instance, uint16_t record_id, uint8_t *flag)
{
    send_event_mesg_pro(instance, NULL, record_id, NULL, 1);
    *flag = 0x5Au;
}

static __attribute__((noinline)) void report_switch_success(
    void *instance, uint8_t *flag, uint32_t code)
{
    if (*flag == 0x5Au) {
        *flag = 0u;
        report_645state_judge(instance, code);
        stategrid_report_2015_state_update(instance, code);
    }
}

#ifdef __arm__
enum {
    SG_RF_SWITCH_ON  = 1u << 0,
    SG_RF_LAST_ON    = 1u << 1,
    SG_RF_LAST_KNOWN = 1u << 2,
    SG_RF_ON_SUC     = 1u << 3,
    SG_RF_OFF_SUC    = 1u << 4,
    SG_RF_RELAY_TRUE = 1u << 5,
    SG_RF_MISOP      = 1u << 6,
};

__attribute__((noinline))
void relay_control_second(void *instance)
{
    stategrid_context_t *ctx = (stategrid_context_t *)instance;
    struct mbase_control_block_t *m = ctx->mbase;
    uint8_t *rflags = (uint8_t *)(void *)&ctx->relay_control_storage;

    int32_t cur = nd_mbase_current_l(m);
    uint32_t cur_mag = cur < 0 ? (uint32_t)(-(cur + 1)) + 1u : (uint32_t)cur;
    uint32_t prot_cur = nd_mbase_I_Prot(m);
    uint32_t limit = prot_cur / 10u;

    if (nd_mbase_alarmmin(m) > 0u) {
        if (--nd_mbase_alarmmin(m) == 0u) {
            nd_mbase_imaxmin(m) = (prot_cur != 0u && cur_mag > limit)
                                      ? nd_mbase_Prot_time(m) * 60u : 0u;
        }
    } else if (nd_mbase_imaxmin(m) > 0u) {
        nd_mbase_imaxmin(m)--;
        if (prot_cur == 0u || cur_mag < limit) {
            nd_mbase_imaxmin(m) = 0u;
        }
    }
    if (nd_mbase_imaxmin(m) == 0u && nd_mbase_limitmin(m) > 0u) {
        nd_mbase_limitmin(m)--;
    }

    uint32_t volt = nd_mbase_voltage_ac(m);
    if (!nd_mbase_factor_mode(m)
        && (volt < nd_mbase_volt_78(m) || volt > nd_mbase_volt_120(m))) {
        return;
    }

    uint8_t command = nd_mbase_sta(m);
    {
        uint8_t clear = 0u;
        if ((command & ND_LOAD_REMOTE_ON)
            && (command & (ND_LOAD_REMOTE_OFF | ND_LOAD_REMOTE_ON_ALLOW))) {
            clear = (uint8_t)(ND_LOAD_REMOTE_OFF | ND_LOAD_REMOTE_ON_ALLOW);
        } else if ((command & ND_LOAD_REMOTE_ON_ALLOW)
                   && !(command & (ND_LOAD_REMOTE_ON | ND_LOAD_REMOTE_OFF
                                   | ND_LOAD_REMOTE_PRETRIP_DIRECT
                                   | ND_LOAD_REMOTE_PRETRIP_ALLOW))) {
            clear = ND_LOAD_REMOTE_ON_ALLOW;
        }
        if (clear != 0u) {
            if (nd_board_key_pressed()) {
                if (ctx->relay_ui.key_ticks < 2u) {
                    ctx->relay_ui.key_ticks++;
                } else {
                    command &= (uint8_t)~clear;
                    if (clear != ND_LOAD_REMOTE_ON_ALLOW) {
                        command |= ND_LOAD_REMOTE_ON;
                    }
                    ctx->relay_ui.key_ticks = 0u;
                    ctx->relay_ui.led_flash = 2u;
                }
            } else {
                ctx->relay_ui.key_ticks = 0u;
            }
        }
    }

    uint8_t rf = *rflags;
    uint8_t sw_on = (uint8_t)((rf & SG_RF_SWITCH_ON) != 0u);
    uint8_t close_blocked = (uint8_t)((command & ND_LOAD_REMOTE_ALARM) != 0u
                                      || nd_mbase_alarmmin(m) > 0u);
    if ((command & ND_LOAD_REMOTE_ON) || command == ND_LOAD_REMOTE_NULL) {
        if (!((command & ND_LOAD_REMOTE_ON)
              && (command & (ND_LOAD_REMOTE_OFF | ND_LOAD_REMOTE_ON_ALLOW)))
            && !close_blocked) {
            sw_on = 1u;
        }
    } else if (command & ND_LOAD_REMOTE_OFF) {
        if (nd_mbase_alarmmin(m) == 0u && nd_mbase_imaxmin(m) == 0u) {
            sw_on = 0u;
        }
    } else if (command & (ND_LOAD_REMOTE_PRETRIP_DIRECT | ND_LOAD_REMOTE_PRETRIP_ALLOW)) {
        if (nd_mbase_imaxmin(m) == 0u) {
            sw_on = 0u;
            if (nd_mbase_limitmin(m) == 0u) {
                if (command & ND_LOAD_REMOTE_PRETRIP_DIRECT) {
                    if (!close_blocked) {
                        sw_on = 1u;
                    }
                } else {
                    command |= ND_LOAD_REMOTE_ON_ALLOW;
                }
                command &= (uint8_t)~(ND_LOAD_REMOTE_PRETRIP_DIRECT
                                      | ND_LOAD_REMOTE_PRETRIP_ALLOW);
            }
        }
    } else if (!(command & ND_LOAD_REMOTE_ON_ALLOW) && !close_blocked) {
        sw_on = 1u;
    }

    if ((rf & SG_RF_LAST_KNOWN) == 0u) {
        rf = (uint8_t)((rf & ~SG_RF_LAST_ON) | SG_RF_LAST_KNOWN | (sw_on ? SG_RF_LAST_ON : 0u));
    }

    uint8_t do_act = 0u;
    if (((rf & SG_RF_LAST_ON) != 0u) != sw_on) {
        do_act = 1u;
        if (sw_on) {
            if (nd_mbase_meterclear(m) != 0x5Au) {
                relay_switch_event(instance, SwitchOnS, &nd_mbase_switch_on_succees(m));
                rf |= SG_RF_ON_SUC;
            }
            rf |= SG_RF_LAST_ON;
        } else {
            relay_switch_event(instance, SwitchOffS, &nd_mbase_switch_off_succees(m));
            rf = (uint8_t)((rf | SG_RF_OFF_SUC) & ~SG_RF_LAST_ON);
        }
        nd_mbase_relayerr_record(m) = 0x5Au;
        nd_mbase_relay_do(m) = 0u;
    } else if (nd_mbase_relay_do(m) == 0x5Au) {
        do_act = 1u;
        nd_mbase_relay_do(m) = 0u;
    }

    if (do_act) {
        if (sw_on) {
            Magnetic_hold_relay_connect();
        } else {
            Magnetic_hold_relay_disconnect();
        }
        sg_relay_off_chk = 0u;
        sg_relay_on_chk = 0u;
    }
    *rflags = (uint8_t)((rf & ~SG_RF_SWITCH_ON) | (sw_on ? SG_RF_SWITCH_ON : 0u));
    nd_mbase_sta(m) = command;
    nd_mbase_meterclear(m) = 0u;
}

__attribute__((noinline))
void relay_control_led(void *instance)
{
    stategrid_context_t *ctx = (stategrid_context_t *)instance;
    struct mbase_control_block_t *m = ctx->mbase;

    if (nd_mbase_Page_ID(m) == 0xFFFFu) {
        nd_board_relay_led_set(1);
        return;
    }

    uint8_t *rflags = (uint8_t *)(void *)&ctx->relay_control_storage;
    uint8_t rf = *rflags;
    int32_t ap = nd_mbase_active_power(m);
    if (ap == 0 && sg_relay_off_chk >= Relay_Ck_Time) {
        rf |= SG_RF_RELAY_TRUE;
    }
    if (ap > 0 || sg_relay_on_chk >= Relay_Ck_Time) {
        rf &= (uint8_t)~SG_RF_RELAY_TRUE;
    }
    uint8_t rtrue = (uint8_t)((rf & SG_RF_RELAY_TRUE) != 0u);
    uint8_t cmd = nd_mbase_sta(m);
    uint8_t blink;
    if (ctx->relay_ui.led_flash > 0u) {
        ctx->relay_ui.led_flash--;
        blink = 1u;
    } else {
        blink = (uint8_t)(((cmd & ND_LOAD_REMOTE_ON_ALLOW) && rtrue)
                          || ((cmd & ND_LOAD_REMOTE_ON) && (cmd & ND_LOAD_REMOTE_OFF)));
    }
    nd_mbase_relay_true_sta(m) = rtrue;
    nd_board_relay_led_set(blink ? (uint8_t)(ctx->time.tm_sec & 1u) : rtrue);
    if (blink) {
        *rflags = rf;
        return;
    }

    if ((rf & SG_RF_SWITCH_ON) == 0u) {
        if (!rtrue || nd_mbase_current_l(m) > (int32_t)MIN_CURRENT) {
            rf |= SG_RF_MISOP;
        } else {
            if (rf & SG_RF_OFF_SUC) {
                rf &= (uint8_t)~SG_RF_OFF_SUC;
                report_switch_success(instance, &nd_mbase_switch_off_succees(m),
                                      RPT_2015_SWITCH_OFF_SUCCEES);
            }
            rf &= (uint8_t)~SG_RF_MISOP;
        }
    } else {
        if (rtrue) {
            rf |= SG_RF_MISOP;
        } else {
            if (rf & SG_RF_ON_SUC) {
                rf &= (uint8_t)~SG_RF_ON_SUC;
                report_switch_success(instance, &nd_mbase_switch_on_succees(m),
                                      RPT_2015_SWITCH_ON_SUCCEES);
            }
            rf &= (uint8_t)~SG_RF_MISOP;
        }
    }
    nd_mbase_SwitchErrS_status(m) = (uint8_t)((rf & SG_RF_MISOP) != 0u);
    *rflags = rf;
}
#else
__attribute__((noinline))
void relay_control_second(void *instance)
{
    stategrid_context_t *ctx = (stategrid_context_t *)instance;
    struct mbase_control_block_t *m = ctx->mbase;
    load_control_state_t *state = ctx->relay_control;

    if (state == NULL) {
        return;
    }

    nd_load_inputs_t inputs = {
        .current = nd_mbase_current_l(m),
        .voltage = nd_mbase_voltage_ac(m),
        .volt_low = nd_mbase_volt_78(m),
        .volt_high = nd_mbase_volt_120(m),
        .protection_current = nd_mbase_I_Prot(m),
        .protection_minutes = nd_mbase_Prot_time(m),
        .factory_mode = nd_mbase_factor_mode(m),
    };
    nd_load_actions_t actions;
    uint8_t command = nd_mbase_sta(m);
    uint8_t voltage_ok = (uint8_t)(inputs.factory_mode
                                   || (inputs.voltage >= inputs.volt_low
                                       && inputs.voltage <= inputs.volt_high));

    load_control_set_timers(state, nd_mbase_alarmmin(m), nd_mbase_imaxmin(m),
                            nd_mbase_limitmin(m));
    relay_control_ui_key_tick(&ctx->relay_ui, &command,
                              (uint8_t)nd_board_key_pressed(), voltage_ok);
    load_control_set_command(state, command);
    load_control_set_meter_clear(state,
                                 (uint8_t)(nd_mbase_meterclear(m) == 0x5Au));
    if (nd_mbase_relay_do(m) == 0x5Au) {
        load_control_request_repeat(state);
    }

    load_control_second(state, &inputs, &actions);

    nd_mbase_alarmmin(m) = load_control_alarm_minutes(state);
    nd_mbase_imaxmin(m) = load_control_current_limit_minutes(state);
    nd_mbase_limitmin(m) = load_control_limit_minutes(state);
    nd_mbase_sta(m) = load_control_command(state);

    uint8_t moved = (uint8_t)(actions.connect || actions.disconnect);
    if (moved) {
        if (actions.connect) {
            Magnetic_hold_relay_connect();
        }
        if (actions.disconnect) {
            Magnetic_hold_relay_disconnect();
        }
        sg_relay_off_chk = 0u;
        sg_relay_on_chk = 0u;
    }
    if (actions.event_switch_on) {
        relay_switch_event(instance, SwitchOnS, &nd_mbase_switch_on_succees(m));
    }
    if (actions.event_switch_off) {
        relay_switch_event(instance, SwitchOffS, &nd_mbase_switch_off_succees(m));
    }
    if (actions.transition) {
        nd_mbase_relayerr_record(m) = 0x5Au;
        nd_mbase_relay_do(m) = 0u;
    } else if (moved && nd_mbase_relay_do(m) == 0x5Au) {
        nd_mbase_relay_do(m) = 0u;
    }
    if (voltage_ok) {
        nd_mbase_meterclear(m) = 0u;
    }
}

__attribute__((noinline))
void relay_control_led(void *instance)
{
    stategrid_context_t *ctx = (stategrid_context_t *)instance;
    struct mbase_control_block_t *m = ctx->mbase;
    load_control_state_t *state = ctx->relay_control;

    if (nd_mbase_Page_ID(m) == 0xFFFFu) {
        nd_board_relay_led_set(1);
        return;
    }
    if (state == NULL) {
        return;
    }

    nd_load_feedback_inputs_t inputs = {
        .active_power = nd_mbase_active_power(m),
        .current = nd_mbase_current_l(m),
        .relay_off_elapsed = sg_relay_off_chk,
        .relay_on_elapsed = sg_relay_on_chk,
        .feedback_threshold = Relay_Ck_Time,
        .min_current = MIN_CURRENT,
        .suppress_feedback = (uint8_t)(ctx->relay_ui.led_flash > 0u),
    };
    nd_load_feedback_t feedback;

    load_control_feedback(state, &inputs, &feedback);

    uint8_t relay_true = load_control_relay_true(state);
    relay_control_led_t led = relay_control_ui_led(
        &ctx->relay_ui, load_control_command(state), relay_true,
        ctx->time.tm_sec);
    nd_mbase_relay_true_sta(m) = relay_true;
    nd_board_relay_led_set(led.led_on);
    if (led.led_blink) {
        return;
    }

    nd_mbase_SwitchErrS_status(m) = feedback.misoperation;
    if (feedback.event_switch_off) {
        report_switch_success(instance, &nd_mbase_switch_off_succees(m),
                              RPT_2015_SWITCH_OFF_SUCCEES);
    }
    if (feedback.event_switch_on) {
        report_switch_success(instance, &nd_mbase_switch_on_succees(m),
                              RPT_2015_SWITCH_ON_SUCCEES);
    }
}
#endif

/* -------------------------------------------------------------------------
 * Meter base view & queries adapter (meter_base_view.h, meter_base_queries.h)
 * ------------------------------------------------------------------------- */

struct mbase_control_block_t *nd_mb_mbase(void *instance)
{
    struct mbase_control_block_t *m = ((stategrid_context_t *)instance)->mbase;
#ifdef __arm__
    if (m == NULL) __builtin_unreachable();
#endif
    return m;
}

#ifdef __arm__
#define MB_NONNULL(m) (1)
#else
#define MB_NONNULL(m) ((m) != NULL)
#endif

static int32_t mb_get32(void *instance, uint32_t off)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    return MB_NONNULL(m) ? (int32_t)*(const uint32_t *)(const void *)((const uint8_t *)m + off) : 0;
}

static int32_t mb_get16(void *instance, uint32_t off)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    return MB_NONNULL(m) ? (int32_t)*(const uint16_t *)(const void *)((const uint8_t *)m + off) : 0;
}

static int32_t mb_get8(void *instance, uint32_t off)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    return MB_NONNULL(m) ? (int32_t)*((const uint8_t *)m + off) : 0;
}

static void mb_set32(void *instance, uint32_t off, int32_t value)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    if (MB_NONNULL(m)) {
        *(uint32_t *)(void *)((uint8_t *)m + off) = (uint32_t)value;
    }
}

static void mb_set16(void *instance, uint32_t off, int32_t value)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    if (MB_NONNULL(m)) {
        *(uint16_t *)(void *)((uint8_t *)m + off) = (uint16_t)value;
    }
}

static void mb_set8(void *instance, uint32_t off, int32_t value)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    if (MB_NONNULL(m)) {
        *((uint8_t *)m + off) = (uint8_t)value;
    }
}

static void mb_copy(void *instance, uint32_t off, uint8_t *buf, uint16_t len)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    if (MB_NONNULL(m)) {
        memcpy(buf, (const uint8_t *)m + off, len);
    }
}

uint32_t (*nd_mb_connect_timeout_ptr(void *instance))[2]
{
    return nd_mbase_connect_timeout(nd_mb_mbase(instance));
}

uint8_t (*nd_mb_connect_status_ptr(void *instance))[2]
{
    return nd_mbase_connect_status(nd_mb_mbase(instance));
}

int nd_mb_get_valid(void *instance)
{
#ifdef __arm__
    (void)instance;
    return 1;
#else
    return (instance != NULL) && (((stategrid_context_t *)instance)->mbase != NULL);
#endif
}

int nd_mb_valid(void *instance)
{
#ifdef __arm__
    (void)instance;
    return 1;
#else
    return (instance != NULL) && (((stategrid_context_t *)instance)->mbase != NULL);
#endif
}

void nd_mb_save_report_2015_state(void *instance)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    if (m == NULL) {
        return;
    }
    sg_persist_io(stategrid_resource_port((stategrid_context_t *)instance),
                  nd_mbase_offset_report_2015state(),
                  (uint8_t *)&nd_mbase_report_2015state(m)[0], 16u, 1u);
}

void nd_mb_save_active_report_state(void *instance)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    if (m == NULL) {
        return;
    }
    uint16_t len = (uint16_t)(nd_mbase_offset_active_report_retry_cnt()
                              - nd_mbase_offset_active_report_CMDtype()
                              + sizeof(nd_mbase_active_report_retry_cnt(m)));

    sg_persist_io(stategrid_resource_port((stategrid_context_t *)instance),
                  nd_mbase_offset_active_report_CMDtype(),
                  (uint8_t *)&nd_mbase_active_report_CMDtype(m), len, 1u);
}

uint32_t nd_mb_offset_limit_t_max(void) { return nd_mbase_offset_Limit_T_Max(); }
uint32_t nd_mb_offset_limit_t_min(void) { return nd_mbase_offset_Limit_T_Min(); }
uint32_t nd_mb_offset_active_energy_cal_word(void) { return nd_mbase_offset_active_energy_cal_word(); }
uint32_t nd_mb_offset_lcd_autodis_list_num(void) { return nd_mbase_offset_lcd_autodis_list_num(); }
uint32_t nd_mb_offset_lcd_poweron_all_dis_time(void) { return nd_mbase_offset_lcd_poweron_all_dis_time(); }
uint32_t nd_mb_offset_baut_rs485(void) { return nd_mbase_offset_Baut_rs485(); }
uint32_t nd_mb_offset_factor_mode(void) { return nd_mbase_offset_factor_mode(); }
uint32_t nd_mb_offset_lcd_autodis_keep_sec(void) { return nd_mbase_offset_lcd_autodis_keep_sec(); }
uint32_t nd_mb_offset_lcd_keydis_keep_sec(void) { return nd_mbase_offset_lcd_keydis_keep_sec(); }
uint32_t nd_mb_offset_lcd_keydis_list_num(void) { return nd_mbase_offset_lcd_keydis_list_num(); }
uint32_t nd_mb_offset_baut_plc(void) { return nd_mbase_offset_Baut_plc(); }
uint32_t nd_mb_offset_meter_no(void) { return nd_mbase_offset_meterNo(); }
uint32_t nd_mb_offset_relay_ctl_mode(void) { return nd_mbase_offset_relay_ctl_mode(); }
uint32_t nd_mb_offset_over_current_threshold(void) { return nd_mbase_offset_OverCurrent_threshold(); }
uint32_t nd_mb_offset_zero_line_errs_duration_para(void) { return nd_mbase_offset_ZeroLineErrS_duration_para(); }
uint32_t nd_mb_offset_report_2015mode(void) { return nd_mbase_offset_report_2015mode(); }
uint32_t nd_mb_offset_persistent_section_start(void) { return nd_mbase_offset_persistent_section_start(); }
uint32_t nd_mb_offset_sta(void) { return nd_mbase_offset_sta(); }
uint32_t nd_mb_offset_tsa(void) { return nd_mbase_offset_tsa(); }
uint32_t nd_mb_offset_no_filt(void) { return nd_mbase_offset_no_filt(); }
uint32_t nd_mb_offset_report_mode_645(void) { return nd_mbase_offset_report_mode_645(); }
uint32_t nd_mb_offset_energy_point(void) { return nd_mbase_offset_energy_point(); }
uint32_t nd_mb_offset_over_current_duration_para(void) { return nd_mbase_offset_OverCurrent_duration_para(); }
uint32_t nd_mb_offset_power_point(void) { return nd_mbase_offset_power_point(); }
uint32_t nd_mb_offset_active_report_sec_limit(void) { return nd_mbase_offset_active_report_sec_limit(); }
uint32_t nd_mb_offset_lcd_12_mean(void) { return nd_mbase_offset_lcd_12_mean(); }
uint32_t nd_mb_offset_active_flag(void) { return nd_mbase_offset_active_flag(); }
uint32_t nd_mb_offset_minute_freeze_seq(void) { return nd_mbase_offset_minute_freeze_seq(); }
uint32_t nd_mb_offset_power_on_sec_accum(void) { return nd_mbase_offset_power_on_sec_accum(); }
uint32_t nd_mb_offset_record_rollback_flag(void) { return nd_mbase_offset_record_rollback_flag(); }

int64_t nd_mb_cal_active_energy(void *instance, uint8_t fee, uint8_t type)
{
    return Get_Cal_Active_Energy_T(instance, fee, type);
}

int64_t nd_mb_active_energy_tabc(void *instance, uint8_t phase, uint8_t fee,
                                 uint8_t type, uint8_t pn)
{
    return Get_Active_Energy_TABC(instance, phase, fee, type, pn);
}

int32_t nd_mb_get_voltage_battery(void *instance)
{
    return mb_get32(instance, nd_mbase_offset_voltage_battery());
}

int32_t nd_mb_get_esam_chip_abnormal(void *instance)
{
    return nd_wire_status_to_semantic((uint8_t)mb_get8(
        instance, nd_mbase_offset_esam_chip_abnormal()));
}

int32_t nd_mb_get_auth_on(void *instance)
{
    return mb_get8(instance, nd_mbase_offset_AuthOn());
}

int32_t nd_mb_get_term_auth_timeout(void *instance)
{
    return mb_get32(instance, nd_mbase_offset_term_auth_timeout());
}

void nd_mb_set_term_auth_timeout(void *instance, int32_t value)
{
    mb_set32(instance, nd_mbase_offset_term_auth_timeout(), value);
}

int32_t nd_mb_get_infrared_auth_timeout(void *instance)
{
    return mb_get32(instance, nd_mbase_offset_infrared_auth_timeout());
}

int32_t nd_mb_get_factor_mode(void *instance)
{
    return mb_get8(instance, nd_mbase_offset_factor_mode());
}

int32_t nd_mb_get_key_state(void *instance)
{
    return mb_get8(instance, nd_mbase_offset_key_state());
}

void nd_mb_set_backlight_tmr(void *instance, int32_t value)
{
    mb_set16(instance, nd_mbase_offset_BackLightTmr(), value);
}

void nd_mb_set_commdisp_ir485(void *instance, int32_t value)
{
    mb_set8(instance, nd_mbase_offset_commdisp_ir485(), value);
}

void nd_mb_set_commdisp_plc(void *instance, int32_t value)
{
    mb_set8(instance, nd_mbase_offset_commdisp_plc(), value);
}

int32_t nd_mb_get_lcd_autodis_keep_sec(void *instance)
{
    return mb_get16(instance, nd_mbase_offset_lcd_autodis_keep_sec());
}

int32_t nd_mb_get_lcd_autodis_list_num(void *instance)
{
    return mb_get8(instance, nd_mbase_offset_lcd_autodis_list_num());
}

int32_t nd_mb_get_power_on_sec_accum(void *instance)
{
    return mb_get32(instance, nd_mbase_offset_power_on_sec_accum());
}

int32_t nd_mb_get_poweron_active_report_dly(void *instance)
{
    return mb_get8(instance, nd_mbase_offset_poweron_active_report_dly());
}

int32_t nd_mb_get_active_report_sec_limit(void *instance)
{
    return mb_get16(instance, nd_mbase_offset_active_report_sec_limit());
}

int32_t nd_mb_get_active_report_cmdtype(void *instance)
{
    return mb_get16(instance, nd_mbase_offset_active_report_CMDtype());
}

void nd_mb_set_active_report_cmdtype(void *instance, int32_t value)
{
    mb_set16(instance, nd_mbase_offset_active_report_CMDtype(), value);
}

int32_t nd_mb_get_report_2015_cache(void *instance)
{
    return mb_get32(instance, nd_mbase_offset_report_2015state_cache());
}

void nd_mb_set_report_2015_cache(void *instance, int32_t value)
{
    mb_set32(instance, nd_mbase_offset_report_2015state_cache(), value);
}

int32_t nd_mb_get_report_2015_mode(void *instance)
{
    return mb_get32(instance, nd_mbase_offset_report_2015mode());
}

int32_t nd_mb_get_report_piid(void *instance)
{
    return mb_get8(instance, nd_mbase_offset_report_piid());
}

void nd_mb_set_report_piid(void *instance, int32_t value)
{
    mb_set8(instance, nd_mbase_offset_report_piid(), value);
}

int32_t nd_mb_get_power_state(void *instance)
{
    if (nd_mb_mbase(instance) == NULL) {
        return 0;
    }
    return nd_wire_power_to_semantic(
        ((stategrid_context_t *)instance)->ac_power_status);
}

int32_t nd_mb_get_connect_timeout(void *instance, uint16_t channel,
                                  uint16_t client)
{
    return mb_get32(instance, nd_mbase_offset_connect_timeout()
                                  + ((uint32_t)channel * 2u + client) * 4u);
}

void nd_mb_set_connect_timeout(void *instance, uint16_t channel,
                               uint16_t client, int32_t value)
{
    mb_set32(instance, nd_mbase_offset_connect_timeout()
                           + ((uint32_t)channel * 2u + client) * 4u,
             value);
}

int32_t nd_mb_get_esam_connect_timeout(void *instance, uint16_t channel,
                                       uint16_t client)
{
    return mb_get32(instance, nd_mbase_offset_esam_connect_timeout()
                                  + ((uint32_t)channel * 2u + client) * 4u);
}

void nd_mb_set_esam_connect_timeout(void *instance, uint16_t channel,
                                    uint16_t client, int32_t value)
{
    mb_set32(instance, nd_mbase_offset_esam_connect_timeout()
                           + ((uint32_t)channel * 2u + client) * 4u,
             value);
}

int32_t nd_mb_get_connect_status(void *instance, uint16_t channel,
                                 uint16_t client)
{
    return mb_get8(instance, nd_mbase_offset_connect_status()
                                 + ((uint32_t)channel * 2u + client));
}

void nd_mb_set_connect_status(void *instance, uint16_t channel,
                              uint16_t client, int32_t value)
{
    mb_set8(instance, nd_mbase_offset_connect_status()
                          + ((uint32_t)channel * 2u + client),
            value);
}

int32_t nd_mb_get_connect_timeout_cnt(void *instance, uint16_t channel,
                                      uint16_t client)
{
    return mb_get32(instance, nd_mbase_offset_connect_timeout_cnt()
                                  + ((uint32_t)channel * 2u + client) * 4u);
}

void nd_mb_set_connect_timeout_cnt(void *instance, uint16_t channel,
                                   uint16_t client, int32_t value)
{
    mb_set32(instance, nd_mbase_offset_connect_timeout_cnt()
                           + ((uint32_t)channel * 2u + client) * 4u,
             value);
}

int32_t nd_mb_get_current_connect_channel(void *instance, uint16_t client)
{
    return mb_get8(instance, nd_mbase_offset_current_connect_channel() + client);
}

void nd_mb_set_current_connect_channel(void *instance, uint16_t client,
                                       int32_t value)
{
    mb_set8(instance, nd_mbase_offset_current_connect_channel() + client, value);
}

void nd_mb_set_clientaddr(void *instance, uint16_t channel, int32_t value)
{
    mb_set8(instance, nd_mbase_offset_clientaddr() + channel, value);
}

int32_t nd_mb_get_report_2015_state(void *instance, uint16_t channel)
{
    return mb_get32(instance,
                    nd_mbase_offset_report_2015state() + (uint32_t)channel * 4u);
}

void nd_mb_set_report_2015_state(void *instance, uint16_t channel,
                                 int32_t value)
{
    mb_set32(instance,
             nd_mbase_offset_report_2015state() + (uint32_t)channel * 4u, value);
}

int32_t nd_mb_get_active_report_retry_cnt(void *instance, uint16_t type)
{
    return mb_get8(instance, nd_mbase_offset_active_report_retry_cnt() + type);
}

void nd_mb_set_active_report_retry_cnt(void *instance, uint16_t type,
                                       int32_t value)
{
    mb_set8(instance, nd_mbase_offset_active_report_retry_cnt() + type, value);
}

int32_t nd_mb_get_active_report_retry_dly(void *instance, uint16_t type)
{
    return mb_get8(instance, nd_mbase_offset_active_report_retry_dly() + type);
}

void nd_mb_set_active_report_retry_dly(void *instance, uint16_t type,
                                       int32_t value)
{
    mb_set8(instance, nd_mbase_offset_active_report_retry_dly() + type, value);
}

void nd_mb_get_tsa(void *instance, uint8_t *buf, uint16_t length)
{
    mb_copy(instance, nd_mbase_offset_tsa(), buf, length);
}

void nd_mb_get_report_random_data(void *instance, uint8_t *buf,
                                  uint16_t length)
{
    mb_copy(instance, nd_mbase_offset_report_random_data(), buf, length);
}

void nd_mb_do_save_active_report_state(void *instance)
{
    nd_mb_save_active_report_state(instance);
}

void nd_mb_do_save_report_2015_state(void *instance)
{
    nd_mb_save_report_2015_state(instance);
}
