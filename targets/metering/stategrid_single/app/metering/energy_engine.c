/* State Grid energy glue: legacy EEPROM mirror, checksum recovery and the
 * pulse hand-off into the domain ledger. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "components/core/ports/resource_access.h"
#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/persistence/legacy_energy_layout.h"
#include "components/profiles/stategrid_single/persistence/legacy_energy_codec.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "targets/metering/stategrid_single/app/metering/metering_applications.h"
#include "targets/metering/stategrid_single/app/metering_energy_adapter.h"
#include "targets/metering/stategrid_single/app/param_access.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/board/board_state.h"
#define Max_tou_fee 12
#define ADD_POS 0x80
#define DEC_POS 0x40
#define ADD_NEG 0x20
#define DEC_NEG 0x10
/* 1 valid, -1 invalid, 0 unknown type. */
static int judge_ec_checksum(void *instance, uint8_t type) {
    const legacy_energy_record_t *record;
    if (type > 1) {
        return 0;
    }
    record = (const legacy_energy_record_t *)(const void *)
        nd_mbase_active_p(nd_mb_mbase(instance));
    if (type == 0) {
        return legacy_energy_valid_energy(record) ? 1 : -1;
    }
    return legacy_energy_valid_month(record) ? 1 : -1;
}
static int updata_ec_checksum(void *instance, uint8_t type) {
    struct mbase_control_block_t *m;
    legacy_energy_record_t *record;
    uint32_t sum;

    if (type > 1) {
        return 0;
    }
    m = nd_mb_mbase(instance);
    record = (legacy_energy_record_t *)(void *)nd_mbase_active_p(m);
    if (type == 0) {
        sum = legacy_energy_checksum((const uint8_t *)record,
                                     offsetof(legacy_energy_record_t, energy_checksum));
        nd_mbase_Energy_chksum(m) = sum;
    } else {
        sum = legacy_energy_checksum((const uint8_t *)&record->month_energy_dec,
                                     offsetof(legacy_energy_record_t, use_energy_checksum) -
                                     offsetof(legacy_energy_record_t, month_energy_dec));
        nd_mbase_UseEnergy_chksum(m) = sum;
    }
    return 1;
}
static __attribute__((noinline)) void ec_clear_save_flag(void *instance,
                                                         struct mbase_control_block_t *m) {
    uint32_t s_index =
        ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_persistent_eprom << 16) +
         legacy_energy_ec_offset());
    nd_mbase_ec_save_success(m) = 0;
    nd_set_offset_port(res_port(instance), s_index,
                       (uint8_t *)&nd_mbase_ec_save_success(m),
                       legacy_energy_ec_size());
}
static uint8_t *ec2_item(struct mbase_control_block_t *m, uint8_t type,
                        uint16_t *len, uint32_t *index) {
    legacy_energy_record_t *record =
        (legacy_energy_record_t *)(void *)nd_mbase_active_p(m);
    uint32_t base = (uint32_t)(DEV_EEPROM << 24)
                    + ((uint32_t)mbase_block_parameter_1 << 16);

    if (type == 0) {
        *len = (uint16_t)(offsetof(legacy_energy_record_t, energy_checksum) + 4u);
        *index = base + Energy_block;
        return (uint8_t *)record;
    }
    *len = (uint16_t)(offsetof(legacy_energy_record_t, use_energy_checksum) -
                      offsetof(legacy_energy_record_t, month_energy_dec) + 4u);
    *index = base + UseEnergy_block;
    return (uint8_t *)&record->month_energy_dec;
}

int16_t Save_EC2(void *instance, uint8_t type) {
    struct mbase_control_block_t *m;
    uint8_t *base;
    uint16_t len;
    uint32_t index;

    if (type > 1) {
        return -1;
    }
    m = nd_mb_mbase(instance);
    base = ec2_item(m, type, &len, &index);
    return nd_set_index_port(res_port(instance), index, base, len) < 0 ? -1 : 1;
}
/* mode 0: power-on recovery (EC1 then EC2); mode 1: run-time EC2 check. */
static int Check_EC_recover(void *instance, uint8_t type, uint8_t mode) {
    void *port = res_port(instance);
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t *base;
    uint16_t len;
    uint32_t index;

    if (type > 1) {
        return 0;
    }
    if (judge_ec_checksum(instance, type) > 0) {
        return 1;
    }
    if (mode == 0 && nd_mbase_ec_save_success(m) == 0x5AA5) {
        uint32_t s_index =
            ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_persistent_eprom << 16) +
             legacy_energy_persistent_offset());
        (void)nd_get_offset_port(port, s_index, (uint8_t *)nd_mbase_active_p(m),
                                 (uint16_t)legacy_energy_block_span());
        ec_clear_save_flag(instance, m);
        if (judge_ec_checksum(instance, type) > 0) {
            for (uint8_t i = 0; i < 2; i++) {
                updata_ec_checksum(instance, i);
                Save_EC2(instance, i);
            }
            return 1;
        }
    }
    base = ec2_item(m, type, &len, &index);
    if (nd_get_index_port(port, index, base, len) < 0) {
        return -1;
    }
    return judge_ec_checksum(instance, type) < 0 ? -1 : 1;
}
static void merge_update(nd_energy_update_t *total, nd_energy_update_t part) {
    total->energy_changed |= part.energy_changed;
    total->month_changed |= part.month_changed;
    total->energy_save_due |= part.energy_save_due;
    total->month_save_due |= part.month_save_due;
}
static __attribute__((noinline)) void add_pulses(void *instance, nd_energy_update_t *update) {
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    nd_energy_ledger_t *ledger =
        metering_energy_ledger_from_instance((stategrid_context_t *)instance);
    for (uint8_t side = 0; side < 2; side++) {
        uint8_t *pulse = side == 0 ? &nd_mbase_p_pluse(m) : &nd_mbase_n_pluse(m);
        nd_energy_update_t part = metering_energy_add(
            ledger, side == 0 ? ND_ENERGY_FORWARD : ND_ENERGY_REVERSE, *pulse);
        merge_update(update, part); *pulse = 0;
    }
}
static void save_updates(void *instance, const nd_energy_update_t *update) {
    for (uint8_t type = 0; type < 2; type++) {
        int changed = type == 0 ? update->energy_changed : update->month_changed;
        if (changed) {
            updata_ec_checksum(instance, type);
        }
    }
    for (uint8_t type = 0; type < 2; type++) {
        int due = type == 0 ? update->energy_save_due : update->month_save_due;
        if (due) {
            Save_EC2(instance, type);
        }
    }
    if (update->energy_save_due || update->month_save_due) (void)metering_energy_commit(instance);
}
void Energy_Meter(void *instance, void *pipeline) {
    (void)pipeline;
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    nd_energy_update_t update = {0};
    if ((nd_mbase_meter_const(m) / 100) == 0) {
        return;
    }
    if ((nd_mbase_EC_SaveDiff(m) < 30) || (nd_mbase_EC_SaveDiff(m) > 1000)) {
        nd_mbase_EC_SaveDiff(m) = 200;
    }
    for (uint8_t type = 0; type < 2; type++) {
        (void)Check_EC_recover(instance, type, 1);
    }
    add_pulses(instance, &update);
    save_updates(instance, &update);
}
void Energy_Meter_PowerON(void *instance, void *pipeline) {
    (void)pipeline;
    void *port = res_port(instance);
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    stategrid_board_state_t *board = stategrid_context_board(instance);
    if (board != NULL) {
        board->energy_pulse_count = 0;
    }
    for (uint8_t type = 0; type < 2; type++) {
        (void)Check_EC_recover(instance, type, 0);
    }
    if (nd_mbase_ec_save_success(m) == 0x5AA5) {
        ec_clear_save_flag(instance, m);
    }
    uint32_t s_index =
        ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_parameter_1 << 16) + EC_SaveDiff_E);
    if (nd_get_index_port(port, s_index, (uint8_t *)&nd_mbase_EC_SaveDiff(m), 2) < 0) {
        nd_mbase_EC_SaveDiff(m) = 200;
    }
}
/* Power-off path: mirror the pulse tail and the changed checksums. */
void Energy_Meter_PowerOFF(void *instance, void *pipeline) {
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    nd_energy_update_t update;
    update.energy_changed = 0;
    update.month_changed = 0;
    update.energy_save_due = 0;
    update.month_save_due = 0;
    nd_mbase_ec_save_success(m) = 0;
    for (uint8_t i = 0; i < 2; i++) {
        if (judge_ec_checksum(instance, i) < 0) {
            return;
        }
    }
    Energy_Pluse_Count(instance, pipeline);
    add_pulses(instance, &update);
    if (update.energy_changed) {
        updata_ec_checksum(instance, 0);
    }
    if (update.month_changed) {
        updata_ec_checksum(instance, 1);
    }
}
int64_t Get_Active_Energy_TABC(void *instance, uint8_t phase, uint8_t FeeNo, uint8_t type,
                               uint8_t pn) {
    if ((nd_mbase_meter_const(nd_mb_mbase(instance)) == 0) || (FeeNo > Max_tou_fee) ||
        (phase != 0)) {
        return 0;
    }
    return metering_energy_read(
        metering_energy_ledger_from_instance((stategrid_context_t *)instance),
        pn ? ND_ENERGY_REVERSE : ND_ENERGY_FORWARD, FeeNo,
        type ? ND_ENERGY_RES_0_0001_KWH : ND_ENERGY_RES_0_01_KWH);
}
int64_t Get_Cal_Active_Energy_T(void *instance, uint8_t FeeNo, uint8_t type) {
    if ((nd_mbase_meter_const(nd_mb_mbase(instance)) == 0) || (FeeNo > Max_tou_fee)) {
        return 0;
    }
    return metering_energy_read_combined(
        metering_energy_ledger_from_instance((stategrid_context_t *)instance), FeeNo,
        type ? ND_ENERGY_RES_0_0001_KWH : ND_ENERGY_RES_0_01_KWH);
}
void Energy_Pluse_Count(void *instance, void *pipeline) {
    (void)pipeline;
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    stategrid_board_state_t *board = stategrid_context_board(instance);
    uint32_t count = (board == NULL) ? 0 : board->energy_pulse_count;
    if ((count - 1u) < 63u) {
        if (nd_mbase_power_dir(m) == 0) {
            nd_mbase_p_pluse(m) += count;
        } else {
            nd_mbase_n_pluse(m) += count;
        }
        board->energy_pulse_count = 0;
    }
}
/* The pulse timer runs without an instance carrier; the board aggregate owns
 * the counter and the composition root hands it over once. */
void Energy_Pluse_Add(void *board) {
    if (board != NULL) {
        ((stategrid_board_state_t *)board)->energy_pulse_count++;
    }
}
static void write_ec1(void *instance) {
    uint32_t s_index =
        ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_persistent_eprom << 16) +
         legacy_energy_persistent_offset());
    nd_set_offset_port(res_port(instance), s_index,
                       (uint8_t *)nd_mbase_active_p(nd_mb_mbase(instance)),
                       legacy_energy_block_span());
}
static void commit_energy_change(void *instance) {
    for (uint8_t type = 0; type < 2; type++) {
        updata_ec_checksum(instance, type);
    }
    for (uint8_t type = 0; type < 2; type++) {
        Save_EC2(instance, type);
    }
    write_ec1(instance);
}
int Energy_clr(void *instance) {
    if (metering_energy_clear(
            metering_energy_ledger_from_instance((stategrid_context_t *)instance)) != 0) {
        return 0;
    }
    commit_energy_change(instance);
    return 1;
}
int Energy_Set(void *instance, uint32_t basedata, uint8_t dir) {
    if (nd_mbase_factor_mode(nd_mb_mbase(instance)) == false) {
        return 1;
    }
    if (metering_energy_set_total(
            metering_energy_ledger_from_instance((stategrid_context_t *)instance),
            dir == 0 ? ND_ENERGY_FORWARD : ND_ENERGY_REVERSE, basedata) != 0) {
        return 0;
    }
    commit_energy_change(instance);
    return 1;
}
