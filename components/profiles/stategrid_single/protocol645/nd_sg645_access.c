/* DL/T 645 parameter/field backend shared by the 645 adapter.
 *
 * One compact C11 row map (nd_sg645_table.c) drives both directions through a
 * single BCD/A-XDR conversion path. Reads and writes use the same domain and
 * resource access primitives as the 698 object backend: energy reads go
 * through nd_sg698_read_oad, records through the 698 record port, and EEPROM
 * fields through nd_get_index_port/nd_set_index_port.
 */
#include "components/profiles/stategrid_single/include/nd_sg645_access.h"
#include "components/profiles/stategrid_single/include/nd_sg645_record.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "components/core/ports/resource_access.h"
#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/include/context_view.h"
#include "components/profiles/stategrid_single/include/dl698_report_adapter.h"
#include "components/profiles/stategrid_single/include/fr_645_report.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/include/nd_sg_generated.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/tariff_applications.h"
#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "components/profiles/stategrid_single/persistence/legacy_control_block.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/services/time_format/time_format.h"
#include "domains/power_control/tariff/tariff.h"

#define PARAM_BASE  ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_parameter << 16))
#define PARAM1_BASE ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_parameter_1 << 16))
#define STATIC_BASE ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16))
#define FEE_TARIFF  (F_TOUChange + F_ChangeTmOn + F_DAYTABChange)

const display_645_entry_t k_display_645_tab[DISPLAY_645_TAB_COUNT] = {
    { 0x04000101u, 0xA001u, 0u }, { 0x04000102u, 0xA002u, 0u },
    { 0x02010100u, 0xA003u, 0u }, { 0x02020100u, 0xA006u, 0u },
    { 0x02800001u, 0xA009u, 0u }, { 0x02030000u, 0xA00Au, 0u },
    { 0x02030100u, 0xA00Bu, 0u }, { 0x02060000u, 0xA012u, 0u },
    { 0x02060100u, 0xA013u, 0u }, { 0x04000401u, 0xB001u, 0u },
    { 0x04000401u, 0xB002u, 1u }, { 0x04000402u, 0xB003u, 0u },
    { 0x04000402u, 0xB004u, 1u }, { 0x0400040Eu, 0xB005u, 0u },
    { 0x0400040Eu, 0xB006u, 1u }, { 0x04000409u, 0xB007u, 0u },
};

static unsigned long software_chk(void)
{
    unsigned long sum = 0;
    for (unsigned long i = 0; i < 0x1FFFF; i++) {
        sum += *((const unsigned char *)(i));
        mcu_clear_watchdog();
    }
    return sum;
}

static void display_id_to_645_id(void *instance, unsigned long id, uint8_t *p_tx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t idl1 = (uint8_t)(id >> 8), idl0 = (uint8_t)id;
    uint16_t displayid = 0;
    uint32_t addr = (idl1 == 0x01) ? AutoDisplayList + idl0 - 1
                                   : KeyDisplayList + idl0 - 1;
    nd_get_index_port(port, PARAM_BASE + addr, (uint8_t *)&displayid, 2);
    for (uint8_t i = 0; i < DISPLAY_645_TAB_COUNT; i++) {
        if (displayid == k_display_645_tab[i].fsid) {
            uint32_t v = k_display_645_tab[i].oad;
            memcpy(p_tx, &v, 4);
            p_tx[4] = k_display_645_tab[i].sequ;
            return;
        }
    }
    uint16_t f1 = (displayid & 0x0FF0) >> 4;
    uint8_t f0 = (uint8_t)(displayid & 0x0F);
    uint8_t f2 = (uint8_t)((displayid & 0xF000) >> 8);
    uint32_t id645 = 0;
    if (f2 == 0xC0) id645 = 0x00010000u + ((uint32_t)(f0 - 1) << 8) + f1;
    else if (f2 == 0xD0) id645 = 0x00020000u + ((uint32_t)(f0 - 1) << 8) + f1;
    else if (f2 == 0xE0) id645 = ((uint32_t)(f0 - 1) << 8) + f1;
    memcpy(p_tx, &id645, 4);
    p_tx[4] = 0;
}

static int tariff_rows_read(void *instance, uint32_t count_addr, uint32_t base,
                            uint8_t max, uint8_t stride, uint8_t *p_tx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t num = 0, temp[42];
    nd_get_index_port(port, PARAM_BASE + count_addr, &num, 1);
    if (num > max) num = max;
    if (stride == 1) {
        for (uint8_t i = 0; i < num; i++) {
            nd_get_index_port(port, PARAM_BASE + base + i, temp, 3);
            p_tx[0] = BYTE_BCD(temp[2]);
            p_tx[1] = BYTE_BCD(temp[1]);
            p_tx[2] = BYTE_BCD(temp[0]);
            p_tx += 3;
        }
    } else {
        nd_get_index_port(port, PARAM_BASE + base, temp, 42);
        for (uint8_t i = 0; i < num; i++) {
            p_tx[0] = BYTE_BCD(temp[2 + 3 * i]);
            p_tx[1] = BYTE_BCD(temp[1 + 3 * i]);
            p_tx[2] = BYTE_BCD(temp[0 + 3 * i]);
            p_tx += 3;
        }
    }
    return (int)(num * 3);
}

static int seasonday_645_table(void *instance, unsigned long id, uint8_t *p_tx)
{
    if ((uint8_t)id == 0) {
        return tariff_rows_read(instance, SeasonDay_Para,
                                id == 0x04020000u ? Season_Table1 : Season_Table0,
                                ND_TARIFF_MAX_SEASONS, 1, p_tx);
    }
    uint32_t addr;
    if ((id >> 16) == 0x0401) addr = Day_Table00 + (uint8_t)id - 1;
    else if ((id >> 16) == 0x0402) addr = Day_Table10 + (uint8_t)id - 1;
    else return 0;
    return tariff_rows_read(instance, SeasonDay_Para + 2, addr,
                            ND_TARIFF_MAX_PERIODS, 3, p_tx);
}

static int holiday_645_table(void *instance, unsigned long id, uint8_t *p_tx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t idl0 = (uint8_t)id, temp[6] = { 0 };
    uint16_t year;
    if (idl0 > ND_TARIFF_MAX_HOLIDAYS) return -1;
    nd_get_index_port(port, PARAM_BASE + HoliDay_Table + idl0 - 1, temp, 6);
    p_tx[0] = BYTE_BCD(temp[5]);
    p_tx[1] = BYTE_BCD(temp[3]);
    p_tx[2] = BYTE_BCD(temp[2]);
    mem_swap_cpy((uint8_t *)&year, temp, 2);
    p_tx[3] = (year == 0xFFFF) ? 0 : BYTE_BCD((uint8_t)(year - 2000u));
    return 4;
}

static void read_tm_fields(void *instance, uint8_t *databuf, uint8_t start,
                           uint8_t count)
{
    const struct tm *tm = nd_sg_profile_time((stategrid_context_t *)instance);
    uint8_t fields[7] = {
        (uint8_t)tm->tm_sec, (uint8_t)tm->tm_min, (uint8_t)tm->tm_hour,
        (uint8_t)tm->tm_wday, (uint8_t)tm->tm_mday,
        (uint8_t)(tm->tm_mon + 1), (uint8_t)(tm->tm_year + 1900 - 2000),
    };
    for (uint8_t i = 0; i < count; i++) databuf[i] = BYTE_BCD(fields[start + i]);
}

static void save_time_entry(void *instance, int32_t id)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t temp[7], buffer[7];
    rtc_get_from_tm(instance, temp);
    mem_swap_cpy(buffer, temp, 7);
    nd_set_index_port(port, PARAM_BASE + id, buffer, 7);
}

static void rtc_commit(void *instance, uint8_t *set, uint8_t len,
                       int8_t week_src, int8_t week_at, uint8_t check_day)
{
    struct tm *now = nd_sg_profile_time_mut((stategrid_context_t *)instance);
    uint8_t day = (uint8_t)now->tm_mday;
    if (week_src >= 0) set[week_at] = GetWeek645(&set[week_src]);
    if (len == 7) write_mcu_rtc(0, set, 7);
    else if (len == 4) write_mcu_rtc_date(0, set, 4);
    else write_mcu_rtc_time(0, set, len);
    read_mcu_rtc(0x00, now);
    if (check_day && day != (uint8_t)now->tm_mday)
        nd_mbase_boardadjtime(nd_mb_mbase(instance)) = 0;
    save_time_entry(instance, AfterSetT_Time);
    record_event_no_mesg_pro(instance, NULL, SetTimeS, NULL, 1);
    after_Time_set_hook(instance);
}

static void rtc_set_from_wire(void *instance, uint8_t *prx, uint8_t format)
{
    uint8_t set[7] = { 0 };
    save_time_entry(instance, BeforSetT_Time);
    if (format == FORMAT_01) {
        set[0] = prx[1]; set[1] = prx[2]; set[2] = prx[3];
        rtc_commit(instance, set, 4, 0, 3, 1);
    } else if (format == FORMAT_02) {
        set[0] = prx[0]; set[1] = prx[1]; set[2] = prx[2];
        rtc_commit(instance, set, 3, -1, 0, 0);
    } else {
        set[0] = prx[0]; set[1] = prx[1]; set[2] = prx[2];
        set[3] = prx[4]; set[4] = prx[5]; set[5] = prx[6];
        rtc_commit(instance, set, 7, 3, 6, 1);
    }
}

static void read_chgtime(void *instance, uint32_t addr, uint8_t *databuf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t buf[7] = { 0 };
    uint16_t year;
    nd_get_index_port(port, PARAM_BASE + addr, buf, 7);
    databuf[0] = BYTE_BCD(buf[5]);
    databuf[1] = BYTE_BCD(buf[4]);
    databuf[2] = BYTE_BCD(buf[3]);
    databuf[3] = BYTE_BCD(buf[2]);
    mem_swap_cpy((uint8_t *)&year, buf, 2);
    if (year >= 2000) year = (uint16_t)(year - 2000u);
    databuf[4] = BYTE_BCD((uint8_t)year);
}

static void write_chgtime(void *instance, uint32_t addr, uint8_t *prx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t buf[7] = { 0 };
    uint16_t year = (uint16_t)(BCD_BYTE(prx[4]) + 2000u);
    buf[6] = 0xFF;
    buf[5] = BCD_BYTE(prx[0]);
    buf[4] = BCD_BYTE(prx[1]);
    buf[3] = BCD_BYTE(prx[2]);
    buf[2] = BCD_BYTE(prx[3]);
    mem_swap_cpy(buf, (uint8_t *)&year, 2);
    nd_set_index_port(port, PARAM_BASE + addr, buf, 7);
}

static uint8_t hex_bcd_storage_len(uint32_t addr, uint8_t length)
{
    if (addr == ImaxProtectValue || addr == Meter_CT || addr == Meter_PT
        || addr == IrAuthenTime || addr == Meter_Const1) return 4;
    if (addr == (SeasonDay_Para + 4)) return 1;
    return length;
}

static void read_hex_bcd(void *instance, uint32_t addr, uint8_t *databuf,
                         uint8_t length)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t temp = 0;
    uint8_t buf[4] = { 0 };
    uint8_t storage_len = hex_bcd_storage_len(addr, length);
    nd_get_index_port(port, PARAM_BASE + addr, buf, storage_len);
    mem_swap_cpy((uint8_t *)&temp, buf, storage_len);
    if (addr == ImaxProtectValue) temp /= 10u;
    HEX_BCD(databuf, temp);
}

static void write_hex_bcd(void *instance, uint32_t addr, uint8_t *prx,
                          uint8_t length)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint32_t temp = 0, data = 0;
    uint8_t storage_len = hex_bcd_storage_len(addr, length);
    uint16_t temp_u16 = 0;
    memcpy(&temp, prx, length);
    if (length == 1) data = BCD_BYTE((uint8_t)temp);
    else if (length == 2) data = word_bcd_to_hex((uint16_t)temp);
    else data = long_bcd_tohex(temp);
    if (addr == ImaxProtectValue) data *= 10u;
    mem_swap_cpy(&temp, &data, storage_len);
    nd_set_index_port(port, PARAM_BASE + addr, (uint8_t *)&temp, storage_len);
    if (addr == ImaxProtectTime) {
        mem_swap_cpy(&nd_mbase_Prot_time(m), (uint8_t *)&temp, 2);
        if (nd_mbase_imaxmin(m) > 0)
            nd_mbase_imaxmin(m) = nd_mbase_Prot_time(m) * 60;
    } else if (addr == ImaxProtectValue) {
        mem_swap_cpy(&nd_mbase_I_Prot(m), (uint8_t *)&temp, 4);
    } else if (addr == Remote_RelayOffTime) {
        mem_swap_cpy(&temp_u16, (uint8_t *)&temp, 2);
        if (nd_mbase_alarmmin(m) > 0)
            nd_mbase_alarmmin(m) = temp_u16 * 60u;
    }
}

static uint16_t reverse16(uint8_t *src)
{
    uint16_t state = 0, result = 0;
    mem_swap_cpy((uint8_t *)&state, src, 2);
    for (uint8_t i = 0; i < 16; i++) {
        result = (uint16_t)(result >> 1);
        if (state & 0x8000u) result |= 0x8000u;
        state = (uint16_t)(state << 1);
    }
    return result;
}

static uint8_t baud_645_from_698(uint8_t baut)
{
    static const uint8_t map[8] = { 0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80 };
    static const uint8_t src[8] = { 0x00, 0x01, 0x02, 0x03, 0x04, 0x06, 0x07, 0x00 };
    for (uint8_t i = 0; i < 8; i++) if (baut == src[i]) return map[i];
    return 0x80;
}

typedef struct {
    uint32_t di;
    uint16_t off;
    uint8_t rw;     /* low nibble rkind, high nibble wkind (0xF read-only) */
    uint8_t size_oidx; /* low nibble size, high nibble static offset index */
} ram_rw_t;

static uint32_t (*const k_static_offsets[])(void) = {
    nd_mb_offset_lcd_autodis_list_num, nd_mb_offset_lcd_autodis_keep_sec,
    nd_mb_offset_energy_point, nd_mb_offset_power_point,
    nd_mb_offset_lcd_keydis_list_num, nd_mb_offset_lcd_poweron_all_dis_time,
    nd_mb_offset_baut_plc, nd_mb_offset_baut_rs485,
    nd_mb_offset_report_mode_645, nd_mb_offset_over_current_threshold,
    nd_mb_offset_over_current_duration_para, nd_mb_offset_lcd_keydis_keep_sec,
    nd_mb_offset_active_report_sec_limit, nd_mb_offset_no_filt,
};

static const ram_rw_t k_ram_rw[] = {
    { 0x04000301u, offsetof(struct mbase_control_block_t, lcd_autodis_list_num), 0x01, 0x01 },
    { 0x04000302u, offsetof(struct mbase_control_block_t, lcd_autodis_keep_sec), 0x11, 0x12 },
    { 0x04000303u, offsetof(struct mbase_control_block_t, energy_point), 0x01, 0x21 },
    { 0x04000304u, offsetof(struct mbase_control_block_t, power_point), 0x01, 0x31 },
    { 0x04000305u, offsetof(struct mbase_control_block_t, lcd_keydis_list_num), 0x01, 0x41 },
    { 0x04000308u, offsetof(struct mbase_control_block_t, lcd_poweron_all_dis_time), 0x01, 0x51 },
    { 0x04000701u, 0, 0xFC, 0x01 },
    { 0x04000703u, offsetof(struct mbase_control_block_t, Baut_rs485), 0x46, 0x71 },
    { 0x04000705u, offsetof(struct mbase_control_block_t, Baut_plc), 0x37, 0x61 },
    { 0x04001104u, offsetof(struct mbase_control_block_t, report_mode_645), 0x53, 0x88 },
    { 0x04090801u, offsetof(struct mbase_control_block_t, OverCurrent_threshold), 0x64, 0x94 },
    { 0x04090802u, offsetof(struct mbase_control_block_t, OverCurrent_duration_para), 0x01, 0xA1 },
    { 0x04100901u, offsetof(struct mbase_control_block_t, lcd_keydis_keep_sec), 0x11, 0xB2 },
    { 0xA601100Fu, 0, 0xFB, 0x04 },
    { 0xA8000100u, offsetof(struct mbase_control_block_t, factor_mode), 0xF8, 0x01 },
    { 0xA8F00002u, offsetof(struct mbase_control_block_t, blt_alarm), 0x7A, 0x04 },
    { 0xA8F00003u, offsetof(struct mbase_control_block_t, metertype), 0x89, 0x02 },
    { 0xA8F00051u, offsetof(struct mbase_control_block_t, active_report_sec_limit), 0x23, 0xC2 },
    { 0xA8F00052u, offsetof(struct mbase_control_block_t, no_filt), 0x23, 0xD1 },
    { 0xA8F00055u, offsetof(struct mbase_control_block_t, EC_SaveDiff), 0x83, 0x02 },
};

static const ram_rw_t *ram_find(uint32_t id)
{
    for (uint8_t i = 0; i < sizeof(k_ram_rw) / sizeof(k_ram_rw[0]); i++) {
        if (k_ram_rw[i].di == id) {
            return &k_ram_rw[i];
        }
    }
    return NULL;
}

static bool ram_read(void *instance, uint32_t id, uint8_t *databuf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *cb = nd_mb_mbase(instance);
    const ram_rw_t *row;
    uint8_t rkind, size;

    if (id >= 0x04000501u && id <= 0x04000507u) {
        uint16_t r = reverse16((uint8_t *)&cb->run_state[id & 0xFFu]);
        memcpy(databuf, &r, 2);
        return true;
    }
    if (id == 0x040005FFu) {
        for (uint8_t j = 0; j < 7; j++) {
            uint16_t r = reverse16((uint8_t *)&cb->run_state[j + 1]);
            memcpy(databuf + 2 * j, &r, 2);
        }
        return true;
    }
    row = ram_find(id);
    if (row == NULL) {
        return true;
    }
    rkind = row->rw & 0x0Fu;
    size = row->size_oidx & 0x0Fu;
    const uint8_t *src = (const uint8_t *)cb + row->off;
    if (rkind == 3) {
        memcpy(databuf, src, size);
    } else if (rkind == 8) {
        *databuf = (cb->factor_mode == true) ? 0xAA : 0x00;
    } else if (rkind == 9) {
        memset(databuf, 0, 2);
        nd_get_index_port(port, PARAM1_BASE + Meter_Type, databuf, 2);
    } else if (rkind == 10) {
        memset(databuf, 0, 4);
        nd_get_index_port(port, PARAM_BASE + Blt_Alarm_Byte, databuf, 4);
    } else if (rkind == 11) {
        uint32_t sum = (uint32_t)software_chk();
        memcpy(databuf, &sum, 4);
    } else if (rkind == 12) {
        *databuf = 0x04;
    } else if (rkind == 6) {
        *databuf = baud_645_from_698(cb->Baut_rs485);
    } else if (rkind == 7) {
        *databuf = baud_645_from_698(get_current_plc_baud(instance));
    } else {
        uint32_t v = 0;
        memcpy(&v, src, size);
        if (rkind == 1) *databuf = BYTE_BCD((uint8_t)v);
        else if (rkind == 2) WORD_BCD2(databuf, (uint16_t)v);
        else if (rkind == 4) WORD_BCD2(databuf, (uint16_t)(v / 1000u));
    }
    return true;
}

static void ram_write(void *instance, uint32_t id, uint8_t *databuf,
                      uint8_t *length)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    const ram_rw_t *row = ram_find(id);
    uint8_t wkind, size, oidx;

    (void)length;
    if (row == NULL) {
        return;
    }
    wkind = (row->rw >> 4) & 0x0Fu;
    size = row->size_oidx & 0x0Fu;
    oidx = row->size_oidx >> 4;
    if (wkind == 0x0Fu) {
        return;
    }
    uint8_t *field = (uint8_t *)m + row->off;
    uint16_t temp = 0;
    if (wkind == 0) {
        uint8_t v = BCD_BYTE(*databuf);
        memcpy(field, &v, 1);
    } else if (wkind == 1) {
        memcpy(&temp, databuf, 2);
        temp = word_bcd_to_hex(temp);
        memcpy(field, &temp, 2);
    } else if (wkind == 6) {
        memcpy(&temp, databuf, 2);
        uint32_t oc = (uint32_t)word_bcd_to_hex(temp) * 1000u;
        memcpy(field, &oc, 4);
    } else if (wkind == 3 || wkind == 4) {
        uint8_t code = dl645_baud_code(*databuf);
        if (code != 0) *field = code;
        m->baud_chg = (wkind == 3) ? 0x02 : 0x01;
    } else if (wkind == 5) {
        memcpy(field, databuf, 8);
        nd_set_offset_port(port, STATIC_BASE + k_static_offsets[oidx](),
                           field, 8);
        report_mode_set_from_645(instance, databuf);
        return;
    } else if (wkind == 7) {
        memcpy(field, databuf, 4);
        nd_set_index_port(port, PARAM_BASE + Blt_Alarm_Byte, field, 4);
        return;
    } else if (wkind == 8) {
        memcpy(field, databuf, size);
        nd_set_index_port(port, (id == 0xA8F00003u ? PARAM1_BASE + Meter_Type
                                                   : PARAM1_BASE + EC_SaveDiff_E),
                          field, size);
        return;
    } else {
        memcpy(field, databuf, size);
    }
    nd_set_offset_port(port, STATIC_BASE + k_static_offsets[oidx](),
                       field, size);
}

static uint8_t bit_reverse8(uint8_t v)
{
    uint8_t out = 0;
    for (uint8_t i = 0; i < 8; i++) {
        if (v & 0x80u) out |= (uint8_t)(1u << i);
        v = (uint8_t)(v << 1);
    }
    return out;
}

static void location_read(void *instance, uint8_t *pbuf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t buf[10] = { 0 };
    for (uint8_t k = 0; k < 2; k++) {
        nd_get_index_port(port, PARAM_BASE + Meter_Location1 + k, buf, 10);
        pbuf[0] = buf[9]; pbuf[1] = buf[7]; pbuf[2] = buf[5]; pbuf[3] = buf[3];
        pbuf += 4;
    }
    nd_get_index_port(port, PARAM_BASE + Meter_Location3, buf, 5);
    pbuf[0] = buf[4]; pbuf[1] = buf[3]; pbuf[2] = buf[2];
}

static void balance_read(void *instance, uint32_t addr, uint8_t *pbuf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t buf[2] = { 0 };
    nd_get_index_port(port, PARAM_BASE + addr, buf, 2);
    pbuf[0] = BYTE_BCD(buf[1]);
    pbuf[1] = BYTE_BCD(buf[0]);
}

static void runword_read(void *instance, uint32_t addr, uint8_t *pbuf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    nd_get_index_port(port, PARAM_BASE + addr, pbuf, 1);
    if (m->relay_ctl_mode == 0) *pbuf |= 0x01;
    else if (m->relay_ctl_mode == 1) *pbuf &= (uint8_t)~0x01;
    if ((m->metertype & F_ExternRelay_En) == 0) *pbuf &= (uint8_t)~0x01;
    if (m->lcd_12_mean == 1) *pbuf |= 0x02;
    else *pbuf &= (uint8_t)~0x02;
}

static uint8_t hexstring_read(void *instance, uint32_t addr, uint8_t *pbuf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t word = 0;
    if (addr == Measure_Mode) word = m->active_energy_cal_word;
    else if (addr == Weekend) nd_get_index_port(port, PARAM_BASE + addr, &word, 1);
    *pbuf = bit_reverse8(word);
    return 0;
}

__attribute__((noinline))
int nd_sg645_format_io(void *instance, uint32_t id, uint32_t addr,
                       uint16_t format, int write, uint8_t *buf, uint8_t *len)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *m = nd_mb_mbase(instance);

    if (!write) {
        switch (format) {
        case FORMAT_01: read_tm_fields(instance, buf, 3, 4); return 0;
        case FORMAT_02: read_tm_fields(instance, buf, 0, 3); return 0;
        case FORMAT_03: read_tm_fields(instance, buf, 0, 7); return 0;
        case FORMAT_04: read_chgtime(instance, addr, buf); return 0;
        case FORMAT_05: memcpy(buf, nd_mbase_tsa(m), 6); return 0;
        case FORMAT_07: mem_swap_cpy(buf, nd_mbase_meterNo(m), 6); return 0;
        case FORMAT_06: read_hex_bcd(instance, addr, buf, *len); return 0;
        case FORMAT_08: ram_read(instance, id, buf); return 0;
        case FORMAT_09: location_read(instance, buf); return 0;
        case FORMAT_0A: balance_read(instance, addr, buf); return 0;
        case FORMAT_0B: runword_read(instance, addr, buf); return 0;
        case FORMAT_0C: return hexstring_read(instance, addr, buf);
        case FORMAT_0E:
            *len = (uint8_t)rn8209c_get(instance, (uint8_t *)&addr, buf);
            return 0;
        case FORMAT_10:
            report_state_read_pro(instance, buf, len);
            return 0;
        default: return 1;
        }
    }
    switch (format) {
    case FORMAT_01: case FORMAT_02: case FORMAT_03:
        rtc_set_from_wire(instance, buf, (uint8_t)format);
        return 0;
    case FORMAT_04: write_chgtime(instance, addr, buf); return 0;
    case FORMAT_05:
        memcpy(nd_mbase_tsa(m), buf, 6);
        nd_set_offset_port(port, STATIC_BASE + nd_mb_offset_tsa(),
                           nd_mbase_tsa(m), 6);
        return 0;
    case FORMAT_06: write_hex_bcd(instance, addr, buf, *len); return 0;
    case FORMAT_08: ram_write(instance, id, buf, len); return 0;
    case FORMAT_09:
        nd_set_index_port(port, PARAM_BASE + Meter_Location1, buf, 10);
        nd_set_index_port(port, PARAM_BASE + Meter_Location2, buf, 10);
        nd_set_index_port(port, PARAM_BASE + Meter_Location3, buf, 5);
        return 0;
    case FORMAT_0A: {
        uint8_t b2[2] = { 0 }, buftmp[20] = { 0 };
        nd_sg698_read_oad(instance, 0x41160200, buftmp, 20);
        nd_set_index_port(port, PARAM_BASE + BeforSet_Balance, buftmp, 20);
        b2[1] = BCD_BYTE(buf[0]);
        b2[0] = BCD_BYTE(buf[1]);
        nd_set_index_port(port, PARAM_BASE + addr, b2, 2);
        if (addr == Balance_Time && (b2[0] != buftmp[5] || b2[1] != buftmp[7])) {
            m->first_MbillDay_flag = 0x5A;
            record_event_no_mesg_pro(instance, NULL, BillFreeze, NULL, 1);
        }
        record_event_no_mesg_pro(instance, NULL, BillDayWrS, NULL, 1);
        return 0;
    }
    case FORMAT_0B:
        m->relay_ctl_mode = (*buf & 0x01) ? 0 : 1;
        nd_set_offset_port(port, STATIC_BASE + nd_mb_offset_relay_ctl_mode(),
                           &m->relay_ctl_mode, 1);
        m->lcd_12_mean = (*buf & 0x02) ? 1 : 0;
        nd_set_offset_port(port, STATIC_BASE + nd_mb_offset_lcd_12_mean(),
                           &m->lcd_12_mean, 1);
        nd_set_index_port(port, PARAM_BASE + addr, buf, 1);
        return 0;
    case FORMAT_0C: {
        uint8_t word = bit_reverse8(*buf);
        if (addr == Measure_Mode) {
            uint8_t tmpbuf[3] = { 0 };
            nd_sg698_read_oad(instance, 0x41120200, tmpbuf, 3);
            nd_set_index_port(port, PARAM_BASE + BeforSet_ActCom, tmpbuf, 3);
            m->active_energy_cal_word = word;
            nd_set_offset_port(port, STATIC_BASE + nd_mb_offset_active_energy_cal_word(),
                               &m->active_energy_cal_word, 1);
            record_event_no_mesg_pro(instance, NULL, ActCombWrS, NULL, 1);
        } else if (addr == Weekend) {
            nd_set_index_port(port, PARAM_BASE + addr, &word, 1);
        }
        return 0;
    }
    case FORMAT_0D: {
        uint8_t temp[42] = { 0 };
        if (addr == Season_Table0 || addr == Season_Table1) {
            for (uint8_t i = 0; i < 14; i++) {
                uint8_t row[3] = { BCD_BYTE(buf[2]), BCD_BYTE(buf[1]), BCD_BYTE(buf[0]) };
                buf += 3;
                nd_set_index_port(port, PARAM_BASE + addr + i, row, 3);
            }
        } else {
            for (uint8_t i = 0; i < 14; i++) {
                temp[i * 3 + 2] = BCD_BYTE(buf[0]);
                temp[i * 3 + 1] = BCD_BYTE(buf[1]);
                temp[i * 3] = BCD_BYTE(buf[2]);
                buf += 3;
            }
            nd_set_index_port(port, PARAM_BASE + addr, temp, 3 * ND_TARIFF_MAX_PERIODS);
        }
        return 0;
    }
    case FORMAT_0E:
        *len = (uint8_t)rn8209c_set(instance, buf);
        return 0;
    case FORMAT_0F: {
        uint8_t *stat = nd_mbase_report_stat_645(m);
        uint8_t *cache = nd_mbase_report_stat_read_cache645(m);
        if (m->report_stat_already_read645 == 0) return RS_ERR_OTHERS;
        for (uint8_t cnt = 0; cnt < 12; cnt++) {
            for (uint8_t bit = 0; bit < 8; bit++) {
                uint8_t mask = (uint8_t)(1u << bit);
                if ((buf[cnt] & mask) == 0) {
                    if ((cache[cnt] & mask) == 0 && (stat[cnt] & mask) != 0)
                        return RS_ERR_OTHERS;
                    if (cache[cnt] & mask) {
                        stat[12 + 8 * cnt + bit] = 0;
                        report_645stat_reset_from_645(instance, (uint8_t)(8 * cnt + bit));
                    }
                }
            }
            stat[cnt] &= buf[cnt];
            cache[cnt] &= buf[cnt];
        }
        report_645stat_save(instance);
        m->report_stat_already_read645 = 0;
        event_out_check(instance);
        return 0;
    }
    default: return 1;
    }
}

static int read_param_di(void *instance, unsigned long id, uint8_t *p_rx,
                         uint8_t *p_tx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t buf[200] = { 0 };
    uint8_t len, mem_type;
    uintptr_t t_addr;
    uint16_t format;
    uint32_t info, addr;
    uint32_t idx = (uint32_t)(id & 0xFFFFFF00u);

    if (idx == 0x04040100u || idx == 0x04040200u) {
        display_id_to_645_id(instance, id, p_tx);
        return 5;
    }
    if (idx == 0x04010000u || idx == 0x04020000u) return seasonday_645_table(instance, id, p_tx);
    if (idx == 0x04030000u) return holiday_645_table(instance, id, p_tx);
    if (!nd_sg645_lookup((uint32_t)id, &t_addr, &format, &info)) return -1;
    if ((info & SG645_INFO_R) == 0) return -1;
    len = SG645_INFO_LEN(info);
    mem_type = SG645_INFO_MEM(info);
    addr = (uint32_t)t_addr;
    if (format != FORMAT_00) {
        if (id == 0xA800020Cu) addr = p_rx[4];
        if (nd_sg645_format_io(instance, (uint32_t)id, addr, format, 0, p_tx, &len) == 0)
            return len;
    }
    if (mem_type == SG645_INFO_MEM_E2PROM) {
        nd_get_index_port(port, PARAM_BASE + addr, buf, len);
        mem_swap_cpy(p_tx, buf, len);
    } else if (mem_type == SG645_INFO_MEM_BP) {
        nd_get_index_port(port, PARAM1_BASE + addr, p_tx, len);
    } else {
        memcpy(p_tx, (unsigned char *)(uintptr_t)addr, len);
    }
    return len;
}

static int rd_energy(void *instance, unsigned long ID, uint8_t *p_tx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t idl0 = (uint8_t)ID, idl1 = (uint8_t)(ID >> 8);
    uint16_t idh = (uint16_t)(ID >> 16);
    uint8_t data[100] = { 0 };
    uint32_t oad;

    switch (idh) {
    case 0x0000: oad = 0x00000200u; break;
    case 0x0001: oad = 0x00100200u; break;
    case 0x0002: oad = 0x00200200u; break;
    case 0x000B: case 0x000C: oad = 0x20310200u; break;
    default: return -1;
    }
    if (idl1 == 0xFF) oad &= 0xFFFFFF00u;
    else if (idh < 3) {
        uint8_t fv = 0;
        nd_get_index_port(port, PARAM_BASE + SeasonDay_Para + 3, &fv, 1);
        if (idl1 > fv) return -1;
        oad |= (uint32_t)(idl1 + 1);
    }
    if (idl0 != 0) return 0;
    nd_sg698_read_oad(instance, oad, data, 9);
    uint8_t count = (idl1 == 0xFF) ? data[1] : 1;
    for (uint8_t i = 0; i < count; i++) {
        uint32_t temp;
        uint8_t *src = (idl1 == 0xFF) ? data + 3 + 5 * i : data + 1;
        mem_swap_cpy((uint8_t *)&temp, src, 4);
        if (idh == 0x0000 || idh == 0x0003 || idh == 0x0004)
            HEX_BCD_Signed((int32_t)temp, p_tx + i * 4, 4);
        else HEX_BCD(p_tx + i * 4, temp);
    }
    return (int)(count * 4);
}

static void enc_signed_hex(uint8_t *p, int32_t v, uint8_t sign_at)
{
    if (v < 0) { HEX_BCD(p, (uint32_t)(~v + 1)); p[sign_at] |= 0x80; }
    else HEX_BCD(p, (uint32_t)v);
}

static void enc_signed_word(uint8_t *p, int32_t v, uint8_t sign_at)
{
    if (v < 0) { WORD_BCD2(p, (uint32_t)(~v + 1)); p[sign_at] |= 0x80; }
    else WORD_BCD2(p, (uint32_t)v);
}

static int measure_extra(void *instance, unsigned long ID, uint8_t *p_tx)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    if (ID == 0x0280000Au) {
        uint32_t v = 0;
        nd_get_index_port(port, PARAM_BASE + Bat_UseTime, (uint8_t *)&v, 4);
        HEX_BCD(p_tx, v / 60u);
        return 4;
    }
    if (ID == 0x02800022u) {
        uint32_t v = ((uint32_t)m->auth_timeout_645 + 59u) / 60u;
        if (v > 9999u) v = 9999u;
        v = shorthex_to_bcd((uint16_t)v);
        p_tx[0] = (uint8_t)v;
        p_tx[1] = (uint8_t)(v >> 8);
        return 2;
    }
    if (ID == 0x02800023u) {
        uint32_t v = ((uint32_t)m->infrared_auth_timeout + 59u) / 60u;
        if (v > 99u) v = 99u;
        p_tx[0] = bytehex_to_bcd((uint8_t)v);
        return 1;
    }
    return -2;
}

static int rd_measure(void *instance, unsigned long ID, uint8_t *p_tx)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    typedef struct { uint32_t di; uint16_t off; uint8_t kind; uint8_t len; } meas_t;
    static const meas_t k_measure[] = {
        { 0x02010100u, offsetof(struct mbase_control_block_t, voltage_ac), 0, 2 },
        { 0x0201FF00u, offsetof(struct mbase_control_block_t, voltage_ac), 1, 6 },
        { 0x02020100u, offsetof(struct mbase_control_block_t, current_l), 2, 3 },
        { 0x0202FF00u, offsetof(struct mbase_control_block_t, current_l), 3, 9 },
        { 0x02030000u, offsetof(struct mbase_control_block_t, active_power), 2, 3 },
        { 0x02030100u, offsetof(struct mbase_control_block_t, active_power), 2, 3 },
        { 0x0203FF00u, offsetof(struct mbase_control_block_t, active_power), 4, 12 },
        { 0x02050000u, offsetof(struct mbase_control_block_t, apparent_power), 8, 3 },
        { 0x02050100u, offsetof(struct mbase_control_block_t, apparent_power), 8, 3 },
        { 0x0205FF00u, offsetof(struct mbase_control_block_t, apparent_power), 9, 12 },
        { 0x02060000u, offsetof(struct mbase_control_block_t, power_factor), 5, 2 },
        { 0x02060100u, offsetof(struct mbase_control_block_t, power_factor), 5, 2 },
        { 0x0206FF00u, offsetof(struct mbase_control_block_t, power_factor), 6, 8 },
        { 0x02800001u, offsetof(struct mbase_control_block_t, current_n), 2, 3 },
        { 0x02800002u, offsetof(struct mbase_control_block_t, frequency), 8, 2 },
        { 0x02800007u, offsetof(struct mbase_control_block_t, temperature), 7, 2 },
        { 0x02800008u, offsetof(struct mbase_control_block_t, voltage_battery), 8, 2 },
        { 0x0280000Bu, 0, 10, 4 },
        { 0x02800020u, 0, 10, 4 },
        { 0x02800021u, 0, 10, 4 },
    };
    for (uint8_t i = 0; i < sizeof(k_measure) / sizeof(k_measure[0]); i++) {
        if (k_measure[i].di != ID) continue;
        int32_t v = 0;
        if (k_measure[i].off != 0) memcpy(&v, (const uint8_t *)m + k_measure[i].off, 4);
        switch (k_measure[i].kind) {
        case 0: WORD_BCD2(p_tx, (uint16_t)v); break;
        case 1: WORD_BCD2(p_tx, (uint16_t)v); memset(p_tx + 2, 0xFF, 4); break;
        case 2: enc_signed_hex(p_tx, v, 2); break;
        case 3: enc_signed_hex(p_tx, v, 2); memset(p_tx + 3, 0xFF, 6); break;
        case 4:
            enc_signed_hex(p_tx, v, 2);
            memcpy(p_tx + 3, p_tx, 3);
            memset(p_tx + 6, 0xFF, 6);
            break;
        case 9:
            HEX_BCD(p_tx, (uint32_t)v);
            memcpy(p_tx + 3, p_tx, 3);
            memset(p_tx + 6, 0xFF, 6);
            break;
        case 8: HEX_BCD(p_tx, (uint32_t)v); break;
        case 5: enc_signed_word(p_tx, v, 1); break;
        case 6:
            enc_signed_word(p_tx, v, 1);
            memcpy(p_tx + 2, p_tx, 2);
            memset(p_tx + 4, 0xFF, 4);
            break;
        case 7: enc_signed_hex(p_tx, v, 1); break;
        default: break;
        }
        return (int)k_measure[i].len;
    }
    int r = measure_extra(instance, ID, p_tx);
    if (r != -2) return r;
    *(p_tx - 4) = RS_ERR_ID;
    return -1;
}

__attribute__((noinline))
int nd_sg645_read_di(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                     uint8_t *len, struct context_645_t *ctx)
{
    uint32_t id;
    int err_byte = 0;
    if (!nd_mb_valid(instance)) return -1;
    if (p_rx[-1] == 0x07 || p_rx[-1] == 0x11) {
        err_byte = ft_adj_meter(instance, p_rx);
        if (err_byte != 0) { *p_tx = (uint8_t)err_byte; return 1; }
        return 0;
    }
    memcpy(p_tx, p_rx, 4);
    p_tx += 4;
    memcpy(&id, p_rx, 4);
    if (!nd_sg645_prepay_ok(instance, id, 0x11)) { *len = 1; return RS_ERR_ID; }
    if (!nd645_ir_chl_check(instance, id, ctx->channel)) { *len = 1; return RS_ERR_PASS; }
    switch ((uint8_t)(id >> 24)) {
    case 0x00u:
        if ((uint8_t)id == 0) err_byte = rd_energy(instance, id, p_tx);
        else return nd_sg645_read_05(instance, id, p_rx, p_tx, len);
        break;
    case 0x02u: err_byte = rd_measure(instance, id, p_tx); break;
    case 0x04u: case 0xA8u: case 0xA6u: err_byte = read_param_di(instance, id, p_rx, p_tx); break;
    case 0x03u: case 0x1Du: case 0x1Eu: case 0x19u: case 0x05u:
        return nd_sg645_read_05(instance, id, p_rx, p_tx, len);
    case 0x06u: return nd_sg645_read_06(instance, id, p_rx, p_tx, len, ctx);
    default: *len = 1; return RS_ERR_ID;
    }
    if (err_byte < 0) { *len = 1; return 1; }
    *len = (id == 0xA800020Cu) ? 9 : (uint8_t)(err_byte + 4);
    return 0;
}

static const uint32_t k_prepay_set[] = {
    0x04000108u, 0x04000109u, 0x0400010Au, 0x04001001u, 0x04001002u,
    0x04001003u, 0x04001004u, 0x04001005u, 0x04001006u, 0x0405FFFFu,
    0x0406FFFFu, 0x040700FFu, 0x04000306u, 0x04000307u, 0x04000207u,
};
static const uint32_t k_prepay_rd[] = {
    0x000D00FFu, 0x00900200u, 0x00900201u, 0x0280000Bu, 0x02800020u,
    0x02800021u, 0x03300FFFu, 0x033010FFu, 0x0333FFFFu, 0x033400FFu,
    0x0505FFFFu, 0x0507FFFFu, 0x050802FFu, 0x050AFFFFu,
};

static uint8_t prepay_match(uint32_t di, uint32_t pattern)
{
    if ((di & 0xFFFF0000u) != (pattern & 0xFFFF0000u)) return 0;
    uint8_t p1 = (uint8_t)(pattern >> 8), p0 = (uint8_t)pattern;
    return (p1 == 0xFFu || (uint8_t)(di >> 8) == p1)
           && (p0 == 0xFFu || (uint8_t)di == p0);
}

uint8_t nd_sg645_prepay_ok(void *instance, uint32_t id, uint8_t cmd)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    if ((cmd != 0x14u && cmd != 0x11u) || nd_mbase_factor_mode(m) == true
        || (nd_mbase_metertype(m) & F_Crad_En))
        return true;
    for (unsigned i = 0; i < sizeof(k_prepay_set) / sizeof(k_prepay_set[0]); i++)
        if (prepay_match(id, k_prepay_set[i])) return false;
    if (cmd == 0x11u) {
        for (unsigned i = 0; i < sizeof(k_prepay_rd) / sizeof(k_prepay_rd[0]); i++)
            if (prepay_match(id, k_prepay_rd[i])) return false;
    }
    return true;
}

static uint8_t get_645displayid_info(void *instance, uint8_t *prx, uint32_t ID,
                                     uint8_t *Addr, uint8_t *Format, uint8_t *Info)
{
    uint8_t idl0 = (uint8_t)ID, idl1 = (uint8_t)(ID >> 8), i;
    uint16_t displayid = 0;
    (void)instance;
    if (idl0 == 0u || (idl1 != 0x01u && idl1 != 0x02u)) return RS_ERR_OTHERS;
    uint32_t oad = buf_to_uint32_lsb(prx + 12);
    for (i = 0; i < DISPLAY_645_TAB_COUNT; i++) {
        if (k_display_645_tab[i].oad == oad && k_display_645_tab[i].sequ == prx[16]) {
            displayid = k_display_645_tab[i].fsid;
            break;
        }
    }
    if (i >= DISPLAY_645_TAB_COUNT) {
        uint16_t idh = (uint16_t)(oad >> 16);
        uint8_t fl = (uint8_t)(oad >> 8);
        uint16_t last = (uint16_t)((uint8_t)oad << 4);
        if (last > 12u || fl > 12u) return RS_ERR_OTHERS;
        if (idh == 0x0000u) displayid = (uint16_t)(0xE000u | fl | last);
        else if (idh == 0x0001u) displayid = (uint16_t)(0xC000u | fl | last);
        else if (idh == 0x0002u) displayid = (uint16_t)(0xD000u | fl | last);
        else return RS_ERR_OTHERS;
    }
    uint32_t s_index = (idl1 == 0x01u ? AutoDisplayList : KeyDisplayList) + idl0 - 1u;
    memcpy(Addr, &s_index, 4);
    *Format = FORMAT_00;
    s_index = SG645_INFO_R | SG645_INFO_W | SG645_INFO_E2PROM | 2u;
    memcpy(Info, &s_index, 2);
    mem_swap_cpy(prx + 12, (uint8_t *)&displayid, 2);
    return 0;
}

static uint8_t get_645daytable_info(void *instance, uint8_t *prx, uint32_t ID,
                                    uint8_t *Addr, uint8_t *Format, uint8_t *Info)
{
    uint16_t idh = (uint16_t)(ID >> 16);
    uint8_t idl0 = (uint8_t)ID;
    uint32_t addr;
    (void)instance; (void)prx;
    if (idl0 > ND_TARIFF_MAX_DAY_TABLES) return RS_ERR_OTHERS;
    if (idh == 0x0401u) addr = (idl0 == 0u) ? Season_Table0 : Day_Table00;
    else if (idh == 0x0402u) addr = (idl0 == 0u) ? Season_Table1 : Day_Table10;
    else return RS_ERR_OTHERS;
    memcpy(Addr, &addr, 4);
    *Format = FORMAT_0D;
    addr = SG645_INFO_R | SG645_INFO_W | (SG645_INFO_E2PROM + 3u * ND_TARIFF_MAX_SEASONS);
    memcpy(Info, &addr, 2);
    return 0;
}

static uint8_t get_645holiday_info(void *instance, uint8_t *prx, uint32_t ID,
                                   uint8_t *Addr, uint8_t *Format, uint8_t *Info)
{
    uint8_t idl0 = (uint8_t)ID, temp[6] = { 0 };
    uint16_t year;
    uint32_t addr;
    (void)instance;
    if (idl0 == 0u || idl0 > ND_TARIFF_MAX_HOLIDAYS) return RS_ERR_OTHERS;
    temp[5] = BCD_BYTE(prx[12]);
    temp[3] = BCD_BYTE(prx[13]);
    temp[2] = BCD_BYTE(prx[14]);
    temp[1] = BCD_BYTE(prx[15]);
    temp[4] = GetWeek(&temp[3]);
    year = (uint16_t)(temp[1] + 2000u);
    temp[1] = (uint8_t)year;
    temp[0] = (uint8_t)(year >> 8);
    mem_swap_cpy(prx + 12, temp, 6);
    addr = HoliDay_Table + idl0 - 1u;
    memcpy(Addr, &addr, 4);
    *Format = FORMAT_00;
    addr = SG645_INFO_R | SG645_INFO_W | (SG645_INFO_E2PROM + 6u);
    memcpy(Info, &addr, 2);
    return 0;
}

static int8_t get_comm_addr_info(void *instance, uint8_t *p_rx, uint32_t ID,
                                 uint8_t *Addr, uint8_t *Format, uint8_t *Info)
{
    switch ((uint16_t)(ID >> 16)) {
    case 0x0404u: return (int8_t)get_645displayid_info(instance, p_rx, ID, Addr, Format, Info);
    case 0x0401u:
    case 0x0402u: return (int8_t)get_645daytable_info(instance, p_rx, ID, Addr, Format, Info);
    case 0x0403u: return (int8_t)get_645holiday_info(instance, p_rx, ID, Addr, Format, Info);
    default: return RS_ERR_OTHERS;
    }
}

static uint8_t comm_write_datacheck(void *instance, uint32_t ID, uint8_t *p_rx,
                                    uint8_t *Len)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    typedef struct {
        uint16_t lo;
        uint16_t hi;
        uint8_t op;
        uint8_t a;
        uint8_t b;
        uint8_t err;
        uint8_t fee;
    } write_rule_t;
    static const write_rule_t rules[] = {
        { 0x0101u, 0x0101u, 4, 0, 0, 0, FEE_TARIFF },
        { 0x0102u, 0x0102u, 5, 0, 0, 0, FEE_TARIFF },
        { 0x010Cu, 0x010Cu, 6, 0, 0, 0, FEE_TARIFF },
        { 0x0201u, 0x0201u, 1, 1, ND_TARIFF_MAX_SEASONS, RS_ERR_SEAOV, FEE_TARIFF },
        { 0x0202u, 0x0202u, 1, 1, ND_TARIFF_MAX_DAY_TABLES, RS_ERR_OTHERS, FEE_TARIFF },
        { 0x0203u, 0x0203u, 1, 1, ND_TARIFF_MAX_PERIODS, RS_ERR_TOUOV, FEE_TARIFF },
        { 0x0204u, 0x0204u, 1, 0, 12, RS_ERR_FEEOV, FEE_TARIFF },
        { 0x0A02u, 0x0A05u, 2, 1, 0x60, RS_ERR_OTHERS, 0 },
        { 0x0207u, 0x0207u, 1, 0, 6, RS_ERR_OTHERS, 0 },
        { 0x0205u, 0x0205u, 3, 0, ND_TARIFF_MAX_HOLIDAYS, RS_ERR_OTHERS, FEE_TARIFF },
        { 0x0802u, 0x0802u, 12, 0, 0, 0, FEE_TARIFF },
        { 0x0106u, 0x0109u, 13, 0, 0, 0, F_ChangeTmOn },
        { 0x1203u, 0x1203u, 9, 0x59, 0x23, RS_ERR_OTHERS, 0 },
        { 0x0B01u, 0x0B03u, 10, 0, 0, RS_ERR_OTHERS, 0 },
        { 0x0302u, 0x0302u, 0, 0x05, 0x20, RS_ERR_OTHERS, 0 },
        { 0x0308u, 0x0308u, 0, 0x05, 0x30, RS_ERR_OTHERS, 0 },
        { 0x0703u, 0x0703u, 11, 0, 0, 0, 0 },
        { 0x1404u, 0x1404u, 0, 1, 0xFF, RS_ERR_OTHERS, 0 },
        { 0x0208u, 0x0208u, 0, 0, 0x20, RS_ERR_OTHERS, 0 },
        { 0x1201u, 0x1201u, 7, 0, 0, 0, 0 },
        { 0x1202u, 0x1202u, 8, 0, 0, RS_ERR_OTHERS, 0 },
        { 0x0303u, 0x0304u, 0, 0, 4, RS_ERR_OTHERS, 0 },
    };
    uint8_t i, err = 0, fee = 0;

    if ((ID & 0xFFFF0000u) == 0x04000000u) {
      for (i = 0; i < (uint8_t)(sizeof(rules) / sizeof(rules[0])); i++) {
        const write_rule_t *r = &rules[i];
        if ((uint16_t)ID < r->lo || (uint16_t)ID > r->hi) {
            continue;
        }
        switch (r->op) {
        case 0:
            if (*p_rx < r->a || *p_rx > r->b) err = r->err;
            break;
        case 1: {
            uint16_t v = BCD_BYTE(*p_rx);
            if (v < r->a || v > r->b) err = r->err;
            break;
        }
        case 2: {
            uint16_t v = buf_to_uint16_lsb(p_rx);
            if (v < r->a || v > r->b || !Isbcddataarray(p_rx, 2)) err = r->err;
            break;
        }
        case 3:
            if (word_bcd_to_hex(buf_to_uint16_lsb(p_rx)) > r->b) err = r->err;
            break;
        case 4: err = Date_645Format_Check(p_rx); break;
        case 5: err = Time_645Format_Check(p_rx); break;
        case 6:
            err = Time_645Format_Check(p_rx) == 0
                ? Date_645Format_Check(p_rx + 3) : 1;
            break;
        case 7:
            if (*p_rx != 0x00 && *p_rx != 0x30) err = RS_ERR_OTHERS;
            else err = ChangeTime_Format_Check(p_rx);
            break;
        case 8:
            if (*p_rx != 0x15 && *p_rx != 0x30 && *p_rx != 0x60) err = r->err;
            break;
        case 9:
            if (*p_rx > r->a || p_rx[1] > r->b) err = r->err;
            break;
        case 10:
            if (((*p_rx > 0x23) || (p_rx[1] < 1) || (p_rx[1] > 0x28))
                && (*p_rx != 0x99) && (p_rx[1] != 0x99)) err = r->err;
            else if (((p_rx[0] == 0x99) || (p_rx[1] == 0x99))
                     && ((p_rx[0] != 0x99) || (p_rx[1] != 0x99))) err = r->err;
            break;
        case 11: err = Comm485Baut_Check(*p_rx); break;
        case 12: {
            uint8_t tmp[2] = { 0 };
            if (*p_rx == 0 || *p_rx > ND_TARIFF_MAX_DAY_TABLES) err = RS_ERR_OTHERS;
            nd_sg698_read_oad(instance, 0x40130200, tmp, 2);
            nd_set_index_port(port, PARAM_BASE + BeforSet_WeekTab, tmp, 2);
            record_event_no_mesg_pro(instance, NULL, WeekTabWrS, NULL, 1);
            break;
        }
        default: break;
        }
        fee = r->fee;
        if (fee != 0) m->Fee |= fee;
        return err;
      }
    }
    {
        uint8_t idh1 = (uint8_t)(ID >> 24), idh0 = (uint8_t)(ID >> 16);
        uint8_t idl1 = (uint8_t)(ID >> 8), idl0 = (uint8_t)ID;
        if (idh1 == 0x04 && (idh0 == 0x01 || idh0 == 0x02) && idl1 == 0) {
            if (idl0 == 0) err = SeasonTab_Format_Check(instance, p_rx, Len);
            else if (idl0 <= ND_TARIFF_MAX_DAY_TABLES)
                err = TouTab_Format_Check(instance, p_rx, Len);
        } else if (ID >= 0x04030001u && ID <= 0x040300FEu) {
            uint8_t num = 0;
            nd_get_index_port(port, PARAM_BASE + SeasonDay_Para + 4, &num, 1);
            if (num > ND_TARIFF_MAX_DAY_TABLES) num = ND_TARIFF_MAX_DAY_TABLES;
            if (p_rx[0] == 0 && p_rx[1] == 0 && p_rx[2] == 0
                && p_rx[3] == 0 && p_rx[4] == 0 && p_rx[5] == 0) {
                fee = F_TOUChange + F_DAYTABChange;
            } else if (p_rx[0] == 0 || p_rx[0] > num || p_rx[2] < 1 || p_rx[2] > 31
                       || p_rx[3] < 1 || p_rx[3] > 12
                       || p_rx[2] > GetMonMaxDay(p_rx + 3)) {
                err = RS_ERR_OTHERS;
            } else {
                fee = F_TOUChange + F_DAYTABChange;
            }
        }
    }
    if (fee != 0) m->Fee |= fee;
    return err;
}

static unsigned char cmp_comm_data_len(unsigned long ID, unsigned char DataLen,
                                       unsigned char TableLen)
{
    uint8_t idh1 = (uint8_t)(ID >> 24), idh0 = (uint8_t)(ID >> 16);
    uint8_t idl1 = (uint8_t)(ID >> 8), idl0 = (uint8_t)ID;
    if (idh1 == 0x04 && (idh0 == 0x01 || idh0 == 0x02) && idl1 == 0) {
        if (idl0 == 0) {
            if ((DataLen % 3) != 0) return RS_ERR_LEN;
            return DataLen > 3 * ND_TARIFF_MAX_SEASONS ? RS_ERR_SEAOV : 0;
        }
        if (idl0 <= ND_TARIFF_MAX_DAY_TABLES) {
            if ((DataLen % 3) != 0) return RS_ERR_LEN;
            return DataLen > 3 * ND_TARIFF_MAX_PERIODS ? RS_ERR_TOUOV : 0;
        }
        return 0;
    }
    if (idh1 == 0x04 && idh0 == 0x04 && (idl1 == 0x01 || idl1 == 0x02))
        return TableLen == 2 ? 0 : RS_ERR_LEN;
    if (idh1 == 0x04 && idh0 == 0x03) return TableLen == 6 ? 0 : RS_ERR_LEN;
    if (idh1 == 0x04 && idh0 == 0x00 && idl1 == 0x02 && idl0 == 0x05)
        return DataLen == 2 ? 0 : RS_ERR_LEN;
    return DataLen == TableLen ? 0 : RS_ERR_LEN;
}

uint8_t dl645_baud_code(uint8_t raw)
{
    static const uint8_t raw_codes[6] = { 0x02, 0x04, 0x08, 0x10, 0x20, 0x40 };
    static const uint8_t codes[6] = { 1, 2, 3, 4, 6, 7 };
    for (uint8_t i = 0; i < 6; i++) if (raw == raw_codes[i]) return codes[i];
    return 0;
}

__attribute__((noinline))
int8_t nd_sg645_comm_write(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                           uint8_t *len, struct context_645_t *ctx,
                           nd_sg645_spec_fn spec)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint8_t err = 0, format = 0, rx_len, buf[32] = { 0 };
    uint32_t addr = 0, info = 0, block = 0, id;
    uintptr_t t_addr;
    uint16_t t_format;

    if (!nd_mb_valid(instance)) return RS_ERR_OTHERS;
    (void)Check_para_Pro(instance);
    memcpy(&id, p_rx, 4);
    if (!nd_sg645_prepay_ok(instance, id, 0x14)) return RS_ERR_ID;
    if (nd_sg645_lookup(id, &t_addr, &t_format, &info)) {
        addr = (uint32_t)t_addr;
        format = (uint8_t)t_format;
    } else {
        uint8_t a[4], f, i[2];
        if (get_comm_addr_info(instance, p_rx, id, a, &f, i) != 0) return RS_ERR_OTHERS;
        memcpy(&addr, a, 4);
        format = f;
        memcpy(&info, i, 2);
    }
    if ((info & SG645_INFO_W) == 0
        || ((info & SG645_INFO_FACTORY) && m->factor_mode == false)) return RS_ERR_WR;
    *len = SG645_INFO_LEN(info);
    if (id == 0xA8000100u) {
        if (m->CoverOpenS_status != 0xAAu && p_rx[12] == 0xAA
            && nd_mbase_key_state(m) == false) return RS_ERR_PASS;
        if (p_rx[12] == 0xAA || p_rx[12] == 0xFB) m->factor_mode = true;
        else if (p_rx[12] == 0x00) m->factor_mode = false;
        else err = RS_ERR_OTHERS;
        if (err == 0) {
            nd_set_offset_port(port, STATIC_BASE + nd_mb_offset_factor_mode(),
                               &m->factor_mode, 1);
            return 0;
        }
        return (signed char)err;
    }
    memcpy(ctx->password, p_rx + 4, 4);
    int8_t sec = security_judge_645(instance, p_rx, p_tx, len, ctx);
    if (sec < 0) return (uint8_t)-sec;
    rx_len = p_rx[-1];
    if (sec <= 0) return RS_ERR_PASS;
    err = cmp_comm_data_len(id, (uint8_t)(rx_len - 12u), *len);
    if (err != 0) return (signed char)err;
    err = comm_write_datacheck(instance, id, p_rx + 12, len);
    if (err != 0) return (signed char)err;
    if (format != FORMAT_00
        && nd_sg645_format_io(instance, id, addr, format, 1, p_rx + 12, len) == 0)
        return 0;
    int8_t sp = (int8_t)spec(instance, p_rx + 12, id);
    if (sp == 1) {
        uint8_t mem = SG645_INFO_MEM(info);
        if (mem == SG645_INFO_MEM_BP) block = mbase_block_parameter_1;
        else if (mem == SG645_INFO_MEM_E2PROM) block = mbase_block_parameter;
        else return RS_ERR_OTHERS;
        if (*len > 32) return RS_ERR_OTHERS;
        mem_swap_cpy(buf, p_rx + 12, *len);
        nd_set_index_port(port,
            ((uint32_t)(DEV_EEPROM << 24) + (block << 16) + addr), buf, *len);
        return 0;
    }
    return sp == 0 ? 0 : RS_ERR_OTHERS;
}
