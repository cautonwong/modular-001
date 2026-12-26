#include "targets/metering/stategrid_single/protocol645/645id_table.h"

#include <stddef.h>
#include <string.h>

#include "components/core/utils/utils.h"
#include "components/services/time_format/time_format.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/tariff_applications.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "domains/power_control/tariff/tariff.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"

#define PARAM_BASE ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_parameter << 16))

unsigned char Comm485Baut_Check(unsigned char Baut)
{
    if ((Baut >= 0x02) && (Baut <= 0x40) && ((Baut & (Baut - 1)) == 0)) return 0;
    return RS_ERR_BAUT;
}

unsigned int GetTotalDay645(unsigned char *Addr)
{
    uint8_t t[3];
    bcd_to_hex_array(t, Addr, 3);
    unsigned int Year = t[2];
    unsigned int Mon = t[1];
    unsigned int Day = t[0];

    Day = Day + DayTab[Mon] + Year * 365 + (Year >> 2) + 1;
    if (((Year & 0x03) == 0) && (Mon <= 2)) Day--;
    return Day;
}

unsigned char GetWeek645(unsigned char *Addr)
{
    return (unsigned char)((GetTotalDay645(Addr) + 5) % 7);
}

unsigned char GetMonMaxDay645(unsigned char *Addr)
{
    if (*Addr == 2 && ((BCD_BYTE(*(Addr + 1)) & 0x03) == 0)) return 0x29;
    return BYTE_BCD(MonTab[BCD_BYTE(*Addr)]);
}

static unsigned char date_part_check(unsigned char *p)
{
    if ((*p < 0x01) || (*p > 0x31)) return RS_ERR_OTHERS;
    if ((p[1] < 0x01) || (p[1] > 0x12)) return RS_ERR_OTHERS;
    if (*p > GetMonMaxDay645(p + 1)) return RS_ERR_OTHERS;
    return 0;
}

unsigned char Date_645Format_Check(unsigned char *Addr)
{
    if (*Addr > 0x06) return RS_ERR_OTHERS;
    return date_part_check(Addr + 1);
}

unsigned char Time_645Format_Check(unsigned char *Addr)
{
    if ((*Addr > 0x59) || (*(Addr + 1) > 0x59) || (*(Addr + 2) > 0x23))
        return RS_ERR_OTHERS;
    return 0;
}

static unsigned char tariff_table_check(void *instance, unsigned char *Addr,
                                        unsigned char *Len, uint8_t is_day)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t buf[5] = { 0 };
    nd_tariff_interval_t rows[ND_TARIFF_MAX_PERIODS];
    uint8_t num = (uint8_t)(*Len / 3);
    uint32_t base = PARAM_BASE + SeasonDay_Para;
    uint8_t slot = is_day ? 1 : 3;
    uint8_t cap = is_day ? ND_TARIFF_MAX_DAY_TABLES : ND_TARIFF_MAX_FEES;
    uint8_t max = is_day ? ND_TARIFF_MAX_SEASONS : ND_TARIFF_MAX_PERIODS;

    nd_get_index_port(port, base, buf, 5);
    if (buf[slot] > cap) buf[slot] = cap;
    if (num == 0 || num > max) return RS_ERR_OTHERS;
    for (uint8_t i = 0; i < num; i++) {
        if (!is_day && *(Addr + 3 * i) == 0) return RS_ERR_OTHERS;
        rows[i].value = *(Addr + 3 * i);
        rows[i].start = (uint16_t)(((uint16_t)BCD_BYTE(*(Addr + 3 * i + 2)) << 8)
                                   | BCD_BYTE(*(Addr + 3 * i + 1)));
    }
    nd_tariff_error_t err = is_day
        ? nd_tariff_validate_seasons(rows, num, buf[1])
        : nd_tariff_validate_periods(rows, num, buf[3]);
    if (!is_day && err == ND_TARIFF_ERR_VALUE) return RS_ERR_FEEOV;
    if (err != ND_TARIFF_VALID) return RS_ERR_OTHERS;
    for (uint8_t i = num; i < max; i++) {
        memcpy(Addr + 3 * i, Addr + 3 * num - 3, 3);
    }
    *Len = (uint8_t)(3 * max);
    return 0;
}

unsigned char SeasonTab_Format_Check(void *instance, unsigned char *Addr,
                                     unsigned char *Len)
{
    return tariff_table_check(instance, Addr, Len, 1);
}

unsigned char TouTab_Format_Check(void *instance, unsigned char *Addr,
                                  unsigned char *Len)
{
    return tariff_table_check(instance, Addr, Len, 0);
}

unsigned char ChangeTime_Format_Check(unsigned char *Addr)
{
    if (1 == BCD_Check(Addr, 5)) return RS_ERR_OTHERS;
    if ((*Addr > 0x59) || (*(Addr + 1) > 0x23)) return RS_ERR_OTHERS;
    return date_part_check(Addr + 2);
}
