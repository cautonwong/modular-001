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
static int judge_ec_checksum(struct mbase_control_block_t *m, uint8_t type) {
    const legacy_energy_record_t *record;
    if (type > 1) {
        return 0;
    }
    record = (const legacy_energy_record_t *)(const void *)
        nd_mbase_active_p(m);
    return (type == 0 ? legacy_energy_valid_energy(record)
                      : legacy_energy_valid_month(record)) * 2 - 1;
}
static void seal_record(struct mbase_control_block_t *m) {
    legacy_energy_seal((legacy_energy_record_t *)(void *)
                       nd_mbase_active_p(m));
}
static __attribute__((noinline)) void ec_clear_save_flag(void *instance,
                                                         struct mbase_control_block_t *m) {
    nd_mbase_ec_save_success(m) = 0;
    sg_ee_region_io(res_port(instance), SG_EE_PERSIST,
                    (uint16_t)legacy_energy_ec_offset(),
                    (uint8_t *)&nd_mbase_ec_save_success(m),
                    legacy_energy_ec_size(), 1);
}
static __attribute__((noinline)) int16_t ec2_io(
    void *instance, struct mbase_control_block_t *m, uint8_t type,
    uint8_t is_write) {
    legacy_energy_record_t *record =
        (legacy_energy_record_t *)(void *)nd_mbase_active_p(m);
    uint8_t *base;
    uint16_t len;
    uint32_t index;

    if (type == 0) {
        len = (uint16_t)(offsetof(legacy_energy_record_t, energy_checksum) + 4u);
        index = Energy_block;
        base = (uint8_t *)record;
    } else {
        len = (uint16_t)(offsetof(legacy_energy_record_t, use_energy_checksum) -
                         offsetof(legacy_energy_record_t, month_energy_dec) + 4u);
        index = UseEnergy_block;
        base = (uint8_t *)&record->month_energy_dec;
    }
    return sg_param1_io(res_port(instance), (uint16_t)index, base, len, is_write);
}
int16_t Save_EC2(void *instance, uint8_t type) {
    if (type > 1) {
        return -1;
    }
    return ec2_io(instance, nd_mb_mbase(instance), type, 1) < 0 ? -1 : 1;
}
static __attribute__((noinline)) void seal_ec2(
    void *instance, struct mbase_control_block_t *m) {
    seal_record(m);
    for (uint8_t type = 0; type < 2; type++) {
        ec2_io(instance, m, type, 1);
    }
}
static __attribute__((noinline)) void ec1_io(
    void *instance, struct mbase_control_block_t *m, uint8_t is_write) {
    sg_ee_region_io(res_port(instance), SG_EE_PERSIST,
                    (uint16_t)legacy_energy_persistent_offset(),
                    (uint8_t *)nd_mbase_active_p(m),
                    (uint16_t)legacy_energy_block_span(), is_write);
}
/* mode 0: power-on recovery (EC1 then EC2); mode 1: run-time EC2 check. */
static int Check_EC_recover(void *instance, struct mbase_control_block_t *m,
                            uint8_t type, uint8_t mode) {
    if (type > 1) {
        return 0;
    }
    if (judge_ec_checksum(m, type) > 0) {
        return 1;
    }
    if (mode == 0 && nd_mbase_ec_save_success(m) == 0x5AA5) {
        ec1_io(instance, m, 0);
        ec_clear_save_flag(instance, m);
        if (judge_ec_checksum(m, type) > 0) {
            seal_ec2(instance, m);
            return 1;
        }
    }
    if (ec2_io(instance, m, type, 0) < 0) {
        return -1;
    }
    return judge_ec_checksum(m, type) < 0 ? -1 : 1;
}
static void merge_update(nd_energy_update_t *total,
                         const nd_energy_update_t *part) {
    total->energy_changed |= part->energy_changed;
    total->month_changed |= part->month_changed;
    total->energy_save_due |= part->energy_save_due;
    total->month_save_due |= part->month_save_due;
}
static __attribute__((noinline)) void add_pulses(void *instance, nd_energy_update_t *update) {
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    nd_energy_ledger_t *ledger =
        metering_energy_ledger_from_instance((stategrid_context_t *)instance);
    for (uint8_t side = 0; side < 2; side++) {
        uint8_t *pulse = side == 0 ? &nd_mbase_p_pluse(m) : &nd_mbase_n_pluse(m);
        nd_energy_update_t part = metering_energy_add(
            ledger, side == 0 ? ND_ENERGY_FORWARD : ND_ENERGY_REVERSE, *pulse);
        merge_update(update, &part);
        *pulse = 0;
    }
}
static void save_updates(void *instance, struct mbase_control_block_t *m,
                         const nd_energy_update_t *update) {
    if (update->energy_changed || update->month_changed) {
        seal_record(m);
    }
    for (uint8_t type = 0; type < 2; type++) {
        int due = type == 0 ? update->energy_save_due : update->month_save_due;
        if (due) {
            ec2_io(instance, m, type, 1);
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
        (void)Check_EC_recover(instance, m, type, 1);
    }
    add_pulses(instance, &update);
    save_updates(instance, m, &update);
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
        (void)Check_EC_recover(instance, m, type, 0);
    }
    if (nd_mbase_ec_save_success(m) == 0x5AA5) {
        ec_clear_save_flag(instance, m);
    }
    if (sg_param1_io(port, EC_SaveDiff_E, (uint8_t *)&nd_mbase_EC_SaveDiff(m), 2, 0) < 0) {
        nd_mbase_EC_SaveDiff(m) = 200;
    }
}
/* Power-off path: mirror the pulse tail and the changed checksums. */
void Energy_Meter_PowerOFF(void *instance, void *pipeline) {
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    nd_energy_update_t update = {0};
    nd_mbase_ec_save_success(m) = 0;
    for (uint8_t i = 0; i < 2; i++) {
        if (judge_ec_checksum(m, i) < 0) {
            return;
        }
    }
    Energy_Pluse_Count(instance, pipeline);
    add_pulses(instance, &update);
    if (update.energy_changed || update.month_changed) {
        seal_record(m);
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
static void commit_energy_change(void *instance) {
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    seal_ec2(instance, m);
    ec1_io(instance, m, 1);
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
