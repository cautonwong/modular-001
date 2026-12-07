#include "targets/metering/stategrid_single/protocol645/dl645_read.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "components/core/ports/resource_access.h"
#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/include/fr_645_report.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/tariff_applications.h"
#include "components/profiles/stategrid_single/object/nd_obj_model.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/protocol/dl645/nd645_types.h"
#include "components/protocol/dl698/nd698_types.h"
#include "domains/power_control/tariff/tariff.h"
#include "infra/soc/v85xxp/v8500/v85xxp_system.h"
#include "targets/metering/stategrid_single/app/metering/metering_applications.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/protocol645/645id_table.h"
#include "targets/metering/stategrid_single/protocol645/dl645_policy.h"
#include "targets/metering/stategrid_single/protocol698/nd698_core.h"

/* The 645 read path: the generated DI table selects the row and one explicit
 * format switch replaces the legacy find_check_rd_fun function-pointer table.
 * Parameter-class rows read the shared parameter store through the resource
 * port; runtime rows read the meter-base view the 698 generic functions also
 * read. Energy, variable, record and load classes keep their own encoders
 * until their own a class flip lands. */

typedef struct {
    unsigned short fsid;
    unsigned long id645;
    unsigned char sequ;
} display_tab_t;

/* CODE CHECK: sum the first 128 KiB of flash. The 0xA601100F row carries the
 * same running sum the legacy Direct_Read returned. */
static unsigned long SoftwareCHK(void)
{
    unsigned long sum = 0;
    unsigned long i;

    for (i = 0; i < 0x1FFFF; i++) {
        sum += *((const unsigned char *)(i));
        v85xxp_clear_watchdog();
    }
    return sum;
}

static const display_tab_t display_645_tab[] = {
    { 0xA001, 0x04000101, 0x00 },
    { 0xA002, 0x04000102, 0x00 },
    { 0xA003, 0x02010100, 0x00 },
    { 0xA006, 0x02020100, 0x00 },
    { 0xA009, 0x02800001, 0x00 },
    { 0xA00A, 0x02030000, 0x00 },
    { 0xA00B, 0x02030100, 0x00 },
    { 0xA012, 0x02060000, 0x00 },
    { 0xA013, 0x02060100, 0x00 },
    { 0xB001, 0x04000401, 0x00 },
    { 0xB002, 0x04000401, 0x01 },
    { 0xB003, 0x04000402, 0x00 },
    { 0xB004, 0x04000402, 0x01 },
    { 0xB005, 0x0400040E, 0x00 },
    { 0xB006, 0x0400040E, 0x01 },
    { 0xB007, 0x04000409, 0x00 },
};

static void display_id_to_645_id(void *instance, unsigned long id,
                                 uint8_t *p_tx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t idl1;
    uint8_t idl0;
    uint8_t maxnum;
    uint8_t i;
    uint8_t fields[3] = { 0 };
    uint32_t addr = 0;
    uint32_t s_index;
    uint32_t id_645 = 0;
    uint16_t displayid = 0;

    idl1 = (uint8_t)((id & 0x0000FF00) >> 8);
    idl0 = (uint8_t)(id & 0x000000FF);

    maxnum = (uint8_t)(sizeof(display_645_tab) / sizeof(display_tab_t));

    if (idl1 == 0x01) {
        addr = AutoDisplayList + idl0 - 1;
    } else if (idl1 == 0x02) {
        addr = KeyDisplayList + idl0 - 1;
    }

    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + addr);
    nd_get_index_port(port, s_index, (uint8_t *)&displayid, 2);

    for (i = 0; i < maxnum; i++) {
        if (displayid == display_645_tab[i].fsid) {
            memcpy(p_tx, (const uint8_t *)&display_645_tab[i].id645, 4);
            p_tx[4] = display_645_tab[i].sequ;
            return;
        }
    }

    fields[2] = (uint8_t)((displayid & 0xF000) >> 8);
    fields[1] = (uint8_t)(((displayid & 0x0FF0) >> 4) & 0x7F);
    fields[0] = displayid & 0x000F;
    switch (fields[2]) {
    case 0xC0:
        id_645 = 0x00010000 + ((uint32_t)(fields[0] - 1) << 8) + fields[1];
        break;
    case 0xD0:
        id_645 = 0x00020000 + ((uint32_t)(fields[0] - 1) << 8) + fields[1];
        break;
    case 0xE0:
        id_645 = 0x00000000 + ((uint32_t)(fields[0] - 1) << 8) + fields[1];
        break;
    default:
        break;
    }
    memcpy(p_tx, (const uint8_t *)&id_645, 4);
    p_tx[4] = 0;
}

static uint8_t seasonday_645_table(void *instance, unsigned long id,
                                   uint8_t *p_tx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t addr = 0;
    uint32_t s_index;
    uint8_t season_num = 0;
    uint8_t day_num = 0;
    uint8_t temp[42] = { 0 };
    uint8_t i;
    uint8_t idl0;
    uint16_t idh;

    idh = (uint16_t)((id & 0xFFFF0000) >> 16);
    idl0 = (uint8_t)(id & 0x000000FF);

    if (idl0 == 0) {
        if (id == 0x04010000) {
            addr = Season_Table0;
        } else if (id == 0x04020000) {
            addr = Season_Table1;
        }

        s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16)
                   + SeasonDay_Para);
        nd_get_index_port(port, s_index, &season_num, 1);
        if (season_num > ND_TARIFF_MAX_SEASONS) {
            season_num = ND_TARIFF_MAX_SEASONS;
        }

        for (i = 0; i < season_num; i++) {
            s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16)
                       + addr + i);
            nd_get_index_port(port, s_index, temp, 3);
            *p_tx++ = BYTE_BCD(temp[2]);
            *p_tx++ = BYTE_BCD(temp[1]);
            *p_tx++ = BYTE_BCD(temp[0]);
        }
        return (uint8_t)(season_num * 3);
    }

    if (idh == 0x0401) {
        addr = Day_Table00 + idl0 - 1;
    } else if (idh == 0x0402) {
        addr = Day_Table10 + idl0 - 1;
    }

    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16)
               + SeasonDay_Para + 2);
    nd_get_index_port(port, s_index, &day_num, 1);
    if (day_num > ND_TARIFF_MAX_PERIODS) {
        day_num = ND_TARIFF_MAX_PERIODS;
    }

    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + addr);
    nd_get_index_port(port, s_index, temp, 42);

    for (i = 0; i < day_num; i++) {
        *p_tx++ = BYTE_BCD(temp[2 + 3 * i]);
        *p_tx++ = BYTE_BCD(temp[1 + 3 * i]);
        *p_tx++ = BYTE_BCD(temp[0 + 3 * i]);
    }
    return (uint8_t)(day_num * 3);
}

static int8_t holiday_645_table(void *instance, unsigned long id,
                                uint8_t *p_tx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t s_index;
    uint8_t idl0;
    uint8_t temp[6] = { 0 };
    uint16_t year = 0;

    idl0 = (uint8_t)(id & 0x000000FF);
    if (idl0 > ND_TARIFF_MAX_HOLIDAYS) {
        return -1;
    }

    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16)
               + HoliDay_Table + idl0 - 1);
    nd_get_index_port(port, s_index, temp, 6);
    *p_tx++ = BYTE_BCD(temp[5]);
    *p_tx++ = BYTE_BCD(temp[3]);
    *p_tx++ = BYTE_BCD(temp[2]);
    mem_swap_cpy((uint8_t *)&year, temp, 2);
    if (year == 0xFFFF) {
        *p_tx++ = 0;
    } else {
        year = (uint16_t)(year - 2000);
        *p_tx++ = BYTE_BCD((uint8_t)year);
    }
    return 4;
}

/* FORMAT_01/02/03 encode slices of one canonical field order:
 * sec, min, hour, wday, mday, mon, year. Month and year carry the
 * 645 one-based month and 2000-based year. */
static uint8_t read_tm_fields(void *instance, uint8_t *databuf, uint8_t start,
                              uint8_t count)
{
    const struct tm *tm = &((stategrid_context_t *)instance)->time;
    uint8_t fields[7];
    uint8_t i;

    fields[0] = (uint8_t)tm->tm_sec;
    fields[1] = (uint8_t)tm->tm_min;
    fields[2] = (uint8_t)tm->tm_hour;
    fields[3] = (uint8_t)tm->tm_wday;
    fields[4] = (uint8_t)tm->tm_mday;
    fields[5] = (uint8_t)(tm->tm_mon + 1);
    fields[6] = (uint8_t)(tm->tm_year + 1900 - 2000);

    for (i = 0; i < count; i++) {
        *databuf++ = BYTE_BCD(fields[start + i]);
    }
    return 0;
}

static uint8_t read_chgtime(void *instance, uint32_t addr, uint8_t *databuf,
                            uint8_t *length)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t addr1;
    uint16_t temp = 0;
    uint8_t buf[7] = { 0 };

    (void)length;
    addr1 = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + addr);
    nd_get_index_port(port, addr1, buf, 7);

    *databuf++ = BYTE_BCD(buf[5]);
    *databuf++ = BYTE_BCD(buf[4]);
    *databuf++ = BYTE_BCD(buf[3]);
    *databuf++ = BYTE_BCD(buf[2]);
    mem_swap_cpy((uint8_t *)&temp, buf, 2);
    if (temp >= 2000) {
        temp = (uint16_t)(temp - 2000);
    }
    *databuf++ = BYTE_BCD((uint8_t)temp);

    return 0;
}

/* FORMAT_05/07 carry the six control-block bytes as stored; the meter number
 * goes out in the reverse order. */
static uint8_t read_meter_id(uint8_t *databuf, void *src, uint8_t swap)
{
    if (swap) {
        mem_swap_cpy(databuf, src, 6);
    } else {
        memcpy(databuf, src, 6);
    }
    return 0;
}

static uint8_t read_hex_bcd(void *instance, uint32_t addr, uint8_t *databuf,
                            uint8_t *length)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t addr1;
    uint32_t temp = 0;
    uint8_t buf[4] = { 0 };
    uint8_t len;
    uint8_t storage_len;

    if ((addr == ImaxProtectValue) || (addr == Meter_CT)
        || (addr == Meter_PT) || (addr == IrAuthenTime)
        || (addr == Meter_Const1)) {
        len = 4;
        storage_len = 4;
    } else if (addr == (SeasonDay_Para + 4)) {
        len = 2;
        storage_len = 1;
    } else {
        len = *length;
        storage_len = len;
    }

    addr1 = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + addr);
    nd_get_index_port(port, addr1, buf, storage_len);
    mem_swap_cpy((uint8_t *)&temp, buf, storage_len);

    if (addr == ImaxProtectValue) {
        temp = temp / 10;
    }
    HEX_BCD(databuf, temp);

    return 0;
}

static const uint8_t baud_645[8] = {
    0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80
};
static const uint8_t baud_698[8] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x06, 0x07, 0x00
};

static uint8_t read_ram(void *instance, uint32_t id, uint8_t *databuf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t addr = 0;
    uint32_t s_index = 0;
    uint8_t i;
    uint8_t j;
    uint8_t index = 0;
    uint8_t baut = 0;
    uint16_t state = 0;
    uint16_t result = 0;

    switch (id) {
    case 0x04000301:
        *databuf = BYTE_BCD(nd_mbase_lcd_autodis_list_num(nd_mb_mbase(instance)));
        break;
    case 0x04000302:
        WORD_BCD2(databuf, nd_mbase_lcd_autodis_keep_sec(nd_mb_mbase(instance)));
        break;
    case 0x04000303:
        *databuf = BYTE_BCD(nd_mbase_energy_point(nd_mb_mbase(instance)));
        break;
    case 0x04000304:
        *databuf = BYTE_BCD(nd_mbase_power_point(nd_mb_mbase(instance)));
        break;
    case 0x04000305:
        *databuf = BYTE_BCD(nd_mbase_lcd_keydis_list_num(nd_mb_mbase(instance)));
        break;
    case 0x04000308:
        *databuf = BYTE_BCD(nd_mbase_lcd_poweron_all_dis_time(nd_mb_mbase(instance)));
        break;
    case 0x04000501:
    case 0x04000502:
    case 0x04000503:
    case 0x04000504:
    case 0x04000505:
    case 0x04000506:
    case 0x04000507:
    case 0x040005FF:
        index = (uint8_t)(id & 0x000000FF);
        if (index != 0xFF) {
            mem_swap_cpy((uint8_t *)&state,
                         (uint8_t *)&(nd_mbase_run_state(nd_mb_mbase(instance)))[index],
                         2);
            for (i = 0; i < 16; i++) {
                result = (uint16_t)(result >> 1);
                if ((state & 0x8000) != 0) {
                    result |= 0x8000;
                }
                state = (uint16_t)(state << 1);
            }
            memcpy(databuf, (uint8_t *)&result, 2);
        } else {
            for (j = 1; j < 8; j++) {
                mem_swap_cpy((uint8_t *)&state,
                             (uint8_t *)&(nd_mbase_run_state(nd_mb_mbase(instance)))[j],
                             2);
                result = 0;
                for (i = 0; i < 16; i++) {
                    result = (uint16_t)(result >> 1);
                    if ((state & 0x8000) != 0) {
                        result |= 0x8000;
                    }
                    state = (uint16_t)(state << 1);
                }
                memcpy(databuf + 2 * (j - 1), (uint8_t *)&result, 2);
            }
        }
        break;
    case 0x04001104:
        ndv_memcopy(databuf,
                    (nd_mbase_report_mode_645(nd_mb_mbase(instance))), 8);
        break;
    case 0x04100901:
        WORD_BCD2(databuf, nd_mbase_lcd_keydis_keep_sec(nd_mb_mbase(instance)));
        break;
    case 0x04000705:
        baut = get_current_plc_baud(instance);
        for (i = 0; i < 8; i++) {
            if (baut == baud_698[i]) {
                *databuf = baud_645[i];
                return 0;
            }
        }
        *databuf = 0x80;
        break;
    case 0x04000703:
        for (i = 0; i < 8; i++) {
            if (nd_mbase_Baut_rs485(nd_mb_mbase(instance)) == baud_698[i]) {
                *databuf = baud_645[i];
                return 0;
            }
        }
        *databuf = 0x80;
        break;
    case 0x04000701:
        *databuf = 0x04;
        break;
    case 0x04090801:
        state = (uint16_t)(nd_mbase_OverCurrent_threshold(nd_mb_mbase(instance))
                           / 1000);
        WORD_BCD2(databuf, state);
        break;
    case 0x04090802:
        *databuf = BYTE_BCD(nd_mbase_OverCurrent_duration_para(
            nd_mb_mbase(instance)));
        break;
    case 0xA8000100:
        *databuf = (nd_mbase_factor_mode(nd_mb_mbase(instance)) == true)
                   ? 0xAA : 0x00;
        break;
    case 0xA8F00003:
        memset(databuf, 0, 2);
        addr = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16)
                + Meter_Type);
        nd_get_index_port(port, addr, databuf, 2);
        break;
    case 0xA8F00002:
        memset(databuf, 0, 4);
        addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16)
                + Blt_Alarm_Byte);
        nd_get_index_port(port, addr, databuf, 4);
        break;
    case 0xA8F00051:
        memcpy(databuf,
               (uint8_t *)&nd_mbase_active_report_sec_limit(nd_mb_mbase(instance)),
               2);
        break;
    case 0xA8F00052:
        *databuf = nd_mbase_no_filt(nd_mb_mbase(instance));
        break;
    case 0xA8F00055:
        memcpy(databuf,
               (uint8_t *)&nd_mbase_EC_SaveDiff(nd_mb_mbase(instance)), 2);
        break;
    case 0xA601100F: {
        uint32_t sum = (uint32_t)SoftwareCHK();

        memcpy(databuf, (unsigned char *)&sum, 4);
        break;
    }
    default:
        break;
    }
    return 0;
}

static uint8_t read_location(void *instance, uint8_t *databuf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t addr1;
    uint8_t buf[10] = { 0 };

    addr1 = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16)
             + Meter_Location1);
    nd_get_index_port(port, addr1, buf, 10);
    *databuf++ = buf[9];
    *databuf++ = buf[7];
    *databuf++ = buf[5];
    *databuf++ = buf[3];

    addr1 = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16)
             + Meter_Location2);
    nd_get_index_port(port, addr1, buf, 10);
    *databuf++ = buf[9];
    *databuf++ = buf[7];
    *databuf++ = buf[5];
    *databuf++ = buf[3];

    addr1 = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16)
             + Meter_Location3);
    nd_get_index_port(port, addr1, buf, 5);
    *databuf++ = buf[4];
    *databuf++ = buf[3];
    *databuf++ = buf[2];

    return 0;
}

static uint8_t read_balance_day(void *instance, uint32_t addr, uint8_t *databuf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t addr1;
    uint8_t buf[2] = { 0 };

    addr1 = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + addr);
    nd_get_index_port(port, addr1, buf, 2);
    *databuf++ = BYTE_BCD(buf[1]);
    *databuf++ = BYTE_BCD(buf[0]);
    return 0;
}

static uint8_t read_run_byte(void *instance, uint32_t addr, uint8_t *databuf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t s_index;

    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + addr);
    nd_get_index_port(port, s_index, databuf, 1);

    if (nd_mbase_relay_ctl_mode(nd_mb_mbase(instance)) == 0) {
        *databuf |= 0x01;
    } else if (nd_mbase_relay_ctl_mode(nd_mb_mbase(instance)) == 1) {
        *databuf &= (uint8_t)~0x01;
    }

    if ((nd_mbase_metertype(nd_mb_mbase(instance)) & F_ExternRelay_En) == 0) {
        *databuf &= (uint8_t)~0x01;
    }

    if (nd_mbase_lcd_12_mean(nd_mb_mbase(instance)) == 1) {
        *databuf |= 0x02;
    } else {
        *databuf &= (uint8_t)~0x02;
    }

    return 0;
}

static uint8_t read_hex_string(void *instance, uint32_t addr, uint8_t *databuf)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t i;
    uint8_t word = 0;
    uint32_t addr1;

    switch (addr) {
    case Measure_Mode:
        word = nd_mbase_active_energy_cal_word(nd_mb_mbase(instance));
        break;
    case Weekend:
        addr1 = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + addr);
        nd_get_index_port(port, addr1, (uint8_t *)&word, 1);
        break;
    default:
        break;
    }
    *databuf = 0;
    for (i = 0; i < 8; i++) {
        if ((word & 0x80) != 0) {
            *databuf |= (uint8_t)(0x01 << i);
        }
        word = (uint8_t)(word << 1);
    }
    return 0;
}

static uint8_t read_meter_chip(void *instance, uint32_t addr, uint8_t *databuf,
                               uint8_t *length)
{
    uint8_t len;

    len = rn8209c_get(instance, (uint8_t *)&addr, databuf);
    *length = len;
    return 0;
}

static uint8_t read_report_stat(void *instance, uint8_t *databuf,
                                uint8_t *length)
{
    report_state_read_pro(instance, databuf, length);
    return 0;
}

/* One explicit format switch. A return of 0 means the encoder wrote the
 * value; 1 means the format has no encoder and the row memory type decides. */
static uint8_t read_format(void *instance, uint32_t di, uint32_t addr,
                           uint16_t format, uint8_t *pbuf, uint8_t *len)
{
    switch (format) {
    case FORMAT_01:
        return read_tm_fields(instance, pbuf, 3, 4);
    case FORMAT_02:
        return read_tm_fields(instance, pbuf, 0, 3);
    case FORMAT_03:
        return read_tm_fields(instance, pbuf, 0, 7);
    case FORMAT_04:
        return read_chgtime(instance, addr, pbuf, len);
    case FORMAT_05:
    case FORMAT_07: {
        struct mbase_control_block_t *mbase = nd_mb_mbase(instance);

        if (format == FORMAT_05) {
            return read_meter_id(pbuf, nd_mbase_tsa(mbase), 0);
        }
        return read_meter_id(pbuf, nd_mbase_meterNo(mbase), 1);
    }
    case FORMAT_06:
        return read_hex_bcd(instance, addr, pbuf, len);
    case FORMAT_08:
        return read_ram(instance, di, pbuf);
    case FORMAT_09:
        return read_location(instance, pbuf);
    case FORMAT_0A:
        return read_balance_day(instance, addr, pbuf);
    case FORMAT_0B:
        return read_run_byte(instance, addr, pbuf);
    case FORMAT_0C:
        return read_hex_string(instance, addr, pbuf);
    case FORMAT_0E:
        return read_meter_chip(instance, addr, pbuf, len);
    case FORMAT_10:
        return read_report_stat(instance, pbuf, len);
    default:
        break;
    }
    return 1;
}

static int read_param_di(void *instance, unsigned long id, uint8_t *p_rx,
                         uint8_t *p_tx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t buf[200] = { 0 };
    uint8_t len;
    uint8_t mem_type;
    uintptr_t t_addr;
    uint16_t format;
    uint32_t info;
    uintptr_t ptr_addr;
    uint32_t addr;
    uint32_t s_index;
    uint32_t idx = (uint32_t)(id & 0xFFFFFF00);

    switch (idx) {
    case 0x04040100:
    case 0x04040200:
        display_id_to_645_id(instance, id, p_tx);
        return 5;
    case 0x04010000:
    case 0x04020000:
        return seasonday_645_table(instance, id, p_tx);
    case 0x04030000:
        return holiday_645_table(instance, id, p_tx);
    default:
        break;
    }

    if (!dl645_table_get((uint32_t)id, &t_addr, &format, &info)) {
        return -1;
    }
    if ((info & CommData_R) == 0) {
        return -1;
    }

    len = (uint8_t)(info & CommDataLen);
    mem_type = (uint8_t)((info >> 6) & MEMVALUE);
    ptr_addr = t_addr;
    addr = (uint32_t)t_addr;

    if (format != FORMAT_00) {
        if (id == 0xA800020C) {
            addr = p_rx[4];
        }
        if (read_format(instance, (uint32_t)id, addr, format, p_tx,
                        &len) == 0) {
            return len;
        }
    }

    if (mem_type == Mem_E2PROM) {
        s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + addr);
        nd_get_index_port(port, s_index, buf, len);
        mem_swap_cpy(p_tx, buf, len);
    } else if (mem_type == Mem_E2PROM_BP) {
        s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + addr);
        nd_get_index_port(port, s_index, p_tx, len);
    } else {
        memcpy(p_tx, (unsigned char *)ptr_addr, len);
    }

    return len;
}

/* 0x11 DI read. The DI class switch is the legacy routing: parameter rows go
 * through the catalog and format switch above; energy, variable, record and
 * load classes keep their own encoders until their class flip lands. */
int8_t dl645_read_di(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                     uint8_t *len, struct context_645_t *ctx)
{
    unsigned char idh1 = 0;
    unsigned char idl0 = 0;
    int err_byte = 0;
    uint32_t id;

    if (!nd_mb_valid(instance)) {
        return -1;
    }

    if ((*(p_rx - 1) == 0x07) || (*(p_rx - 1) == 0x11)) {
        err_byte = ft_adj_meter(instance, p_rx);
        if (err_byte != 0) {
            *p_tx = (uint8_t)err_byte;
            return 1;
        }
        return 0;
    }

    memcpy(p_tx, p_rx, 4);
    p_tx = p_tx + 4;
    memcpy((unsigned char *)&id, p_rx, 4);
    idh1 = (unsigned char)((id & 0xFF000000) >> 24);
    idl0 = (uint8_t)(id & 0x000000FF);

    if (Search_DL645_Prepay_IDTab(instance, id, 0x11) == false) {
        *len = 1;
        return RS_ERR_ID;
    }

    if (nd645_ir_chl_check(instance, id, ctx->channel) == false) {
        *len = 1;
        return RS_ERR_PASS;
    }

    switch (idh1) {
    case 0x00:
        if (idl0 == 0) {
            err_byte = read_00(instance, id, p_rx, p_tx);
        } else {
            return read_05(instance, id, p_rx, p_tx, len);
        }
        break;
    case 0x02:
        err_byte = read_02(instance, id, p_rx, p_tx);
        break;
    case 0x04:
    case 0xA8:
    case 0xA6:
        err_byte = read_param_di(instance, id, p_rx, p_tx);
        break;
    case 0x03:
    case 0x1D:
    case 0x1E:
    case 0x19:
    case 0x05:
        return read_05(instance, id, p_rx, p_tx, len);
    case 0x06:
        return read_06(instance, id, p_rx, p_tx, len, ctx);
    default:
        *len = 1;
        return RS_ERR_ID;
    }

    if (err_byte < 0) {
        *len = 1;
        return 1;
    }

    if (id == 0xA800020C) {
        *len = 9;
    } else {
        *len = (uint8_t)(err_byte + 4);
    }

    return 0;
}
