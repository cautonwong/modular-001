/* State Grid tariff glue: clock seconds, the tariff lookup refresh and the
 * season/day-table switch records. */
#include <stdint.h>
#include <string.h>
#include "components/core/ports/resource_access.h"
#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/include/meter_wire_status.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/tariff_applications.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/services/time_format/time_format.h"
#include "domains/common/timer.h"
#include "targets/metering/stategrid_single/board/time_link_instance.h"
#include "infra/soc/v85xxp/v8500/time_link.h"
#include "domains/power_control/tariff/tariff.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/app/tariff_lookup.h"
#include "targets/metering/stategrid_single/app/param_access.h"
static struct mbase_control_block_t *mbase_of(void *instance)
{
    return ((stategrid_context_t *)instance)->mbase;
}

static void tariff_now_datetime(const struct tm *time, nd_datetime_t *out) {
    out->second = (uint8_t)time->tm_sec;
    out->minute = (uint8_t)time->tm_min;
    out->hour = (uint8_t)time->tm_hour;
    out->day = (uint8_t)time->tm_mday;
    out->month = (uint8_t)(time->tm_mon + 1);
    out->year = (uint16_t)(time->tm_year + 1900);
}
unsigned long GetTotalMin(unsigned char *Addr) {
    unsigned long Day = GetTotalDay(Addr + 2);
    unsigned long Hour = *(Addr + 1);
    unsigned long Min = *Addr;
    return Min + Hour * 60 + Day * 60 * 24;
}
static void tm_to_hex_rtc(const struct tm *time, uint8_t *p) {
    uint16_t year = (uint16_t)(time->tm_year + 1900);
    p[0] = (uint8_t)time->tm_sec;
    p[1] = (uint8_t)time->tm_min;
    p[2] = (uint8_t)time->tm_hour;
    p[3] = (uint8_t)time->tm_mday;
    p[4] = (uint8_t)(time->tm_mon + 1);
    p[5] = (uint8_t)year;
    p[6] = (uint8_t)(year >> 8);
}
void rtc_get_from_tm(void *instance, uint8_t *p) {
    tm_to_hex_rtc(&((stategrid_context_t *)instance)->time, p);
}
void rtc_format_change_from_tm(struct tm *time, uint8_t *p) {
    tm_to_hex_rtc(time, p);
}
static void switch_record(void *instance, uint16_t record_id) {
    uint8_t payload[13], tmp[7];
    payload[0] = 0x20;
    payload[1] = 0x21;
    payload[2] = 0x02;
    payload[3] = 0x00;
    payload[4] = 8;
    payload[5] = 0x1C;
    tm_to_hex_rtc(&((stategrid_context_t *)instance)->time, tmp);
    tmp[0] = 0;
    mem_swap_cpy(&payload[6], &tmp[0], 7);
    (void)recv_record_process(instance, record_id, payload);
}
/* The season table switches in 14 three-byte rows, the day table in 8
 * forty-two-byte rows; both copy the standby region over the active one. */
typedef struct {
    uint16_t record_id;
    uint8_t fee_add;
    uint16_t src, dst;
    uint8_t rows, len;
} table_switch_t;
static const table_switch_t table_switches[2] = {
    {SeasonTabCutFreeze, F_TOUChange + F_DAYTABChange, Season_Table1, Season_Table0, 14, 3},
    {DayTabCutFreeze, F_TOUChange, Day_Table10, Day_Table00, 8, 42},
};
void FeeTable_Change(void *instance, void *pipeline) {
    (void)pipeline;
    void *port = res_port(instance);
    struct tm *time = &((stategrid_context_t *)instance)->time;
    struct mbase_control_block_t *m = mbase_of(instance);
    uint8_t Buf[50], row[42];
    unsigned long CurrentTime;
    Buf[0] = (uint8_t)time->tm_min;
    Buf[1] = (uint8_t)time->tm_hour;
    Buf[2] = (uint8_t)time->tm_mday;
    Buf[3] = (uint8_t)(time->tm_mon + 1);
    Buf[4] = (uint8_t)((time->tm_year + 1900) - 2000);
    CurrentTime = GetTotalMin(Buf);
    for (uint8_t i = 0; i < 2; i++) {
        uint16_t addr = (uint16_t)(SeasonTable_Changetime + i);
        (void)sg_param_read(port, addr, Buf, 7);
        Buf[6] = 0;
        unsigned int year = ((uint16_t)Buf[0] << 8) + Buf[1];
        Buf[1] = (uint8_t)(year - 2000);
        mem_swap_cpy(&Buf[7], &Buf[1], 5);
        unsigned long ChangeTime = GetTotalMin(&Buf[7]);
        nd_mbase_Disp12(m) = 0;
        if (Time_Format_Check(&Buf[4]) || Date_Format_Check(&Buf[9])) {
            continue;
        }
        if (CurrentTime < ChangeTime) {
            nd_mbase_Disp12(m) = (uint8_t)(i == 1);
            continue;
        }
        const table_switch_t *sw = &table_switches[i];
        switch_record(instance, sw->record_id);
        nd_mbase_Fee(m) |= sw->fee_add;
        for (uint8_t j = 0; j < sw->rows; j++) {
            (void)sg_param_read(port, (uint16_t)(sw->src + j), row, sw->len);
            (void)sg_param_write(port, (uint16_t)(sw->dst + j), row, sw->len);
        }
        if (i == 0) {
            nd_mbase_PortTouCut(m) = 1;
        }
        static const uint8_t clear[7] = {0, 0, 0, 0, 0, 0, 0xFF};
        (void)sg_param_write(port, addr, clear, 7);
    }
}
static __attribute__((noinline)) int reload_tariff(void *instance, nd_datetime_t *now) {
    tariff_now_datetime(&((stategrid_context_t *)instance)->time, now);
    return tariff_lookup_reload(instance);
}
static void GetFeeTab(void *instance, struct mbase_control_block_t *m) {
    nd_datetime_t now;
    if (reload_tariff(instance, &now) != 0) {
        return;
    }
    uint8_t day_table = tariff_lookup_day_table(&stategrid_board_root()->app.tariff_table, &now);
    if (nd_mbase_DayTableNo(m) != day_table) {
        nd_mbase_PortTouCut(m) = 1;
    }
    nd_mbase_DayTableNo(m) = day_table;
    nd_mbase_Fee(m) |= F_TOUChange;
}
static void GetTOUFee(void *instance, struct mbase_control_block_t *m) {
    nd_datetime_t now;
    uint8_t period_changed;
    uint8_t day_table = nd_mbase_DayTableNo(m);
    if (day_table == 0) {
        day_table = 1;
    }
    if (day_table > ND_TARIFF_MAX_DAY_TABLES) {
        day_table = ND_TARIFF_MAX_DAY_TABLES;
    }
    nd_mbase_DayTableNo(m) = day_table;
    if (reload_tariff(instance, &now) != 0) {
        return;
    }
    stategrid_board_state_t *board = stategrid_board_root();
    uint8_t fee = tariff_lookup_fee(&board->app.tariff_table, &board->app.tariff_last_period,
                                    day_table, &now, &period_changed);
    nd_mbase_TouBefNo(m) = fee;
    if (nd_mbase_TOUNo(m) != fee) {
        nd_mbase_PortTouCut(m) = 1;
    }
    nd_mbase_TOUNo(m) = fee;
    if (period_changed && (nd_mbase_MulPortMode(m) == F_PortTouCut)) {
        nd_mbase_PortTouCut(m) = 1;
    }
}
void TouFeePro(void *instance, void *pipeline) {
    struct mbase_control_block_t *m = mbase_of(instance);
    nd_mbase_PortTouCut(m) = 0;
    if (nd_mbase_Fee(m) & F_ChangeTmOn) {
        nd_mbase_Fee(m) &= (uint8_t)~F_ChangeTmOn;
        FeeTable_Change(instance, pipeline);
    }
    if (nd_mbase_Fee(m) & F_DAYTABChange) {
        nd_mbase_Fee(m) &= (uint8_t)~F_DAYTABChange;
        GetFeeTab(instance, m);
    }
    if (nd_mbase_Fee(m) & F_TOUChange) {
        nd_mbase_Fee(m) &= (uint8_t)~F_TOUChange;
        GetTOUFee(instance, m);
    }
    if (nd_mbase_PortTouCut(m) && (nd_mbase_MulPortMode(m) == F_PortTouCut)) {
        opreate_second_pluse(2);
        nd_timer_start_one(stategrid_timer_port((stategrid_context_t *)instance),
                           ND_TIMER_MULTIFUNCTION_PORT, 8);
    }
}
void Rtc_Prossecc(void *instance, void *pipeline) {
    (void)pipeline;
    struct tm *time = &((stategrid_context_t *)instance)->time;
    struct mbase_control_block_t *m = mbase_of(instance);
    uint8_t power_on = (((stategrid_context_t *)instance)->ac_power_status == ND_WIRE_POWER_ON);
    if (power_on && (time->tm_sec == 20)) {
        read_mcu_rtc(0x00, time);
    } else {
        time->tm_sec++;
        rtc_tm_normalize(time);
    }
    if (power_on && (time->tm_sec == 0)) {
        nd_mbase_Fee(m) |= (F_TOUChange + F_ChangeTmOn + F_DAYTABChange);
    }
    if ((time->tm_hour == 0) && (time->tm_min == 0) && (time->tm_sec == 0)) {
        nd_mbase_boardadjtime(m) = 0;
        if (time->tm_year == 200) {
            time->tm_year = 100;
        }
    }
}

void nd_timer_start_one(void *ctx, uint8_t timer_id, uint32_t count)
{
    (void)ctx;
    ndv_timer_start_one(&ndv_time_link_instance, timer_id, count);
}
