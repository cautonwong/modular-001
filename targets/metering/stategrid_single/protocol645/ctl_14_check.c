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
    static const uint8_t bauds[6] = { 0x02, 0x04, 0x08, 0x10, 0x20, 0x40 };
    for (uint8_t i = 0; i < 6; i++) {
        if (Baut == bauds[i]) return 0;
    }
    return RS_ERR_BAUT;
}

unsigned int GetTotalDay645(unsigned char *Addr)
{
    unsigned int Year = BCD_BYTE(*(Addr + 2));
    unsigned int Mon = BCD_BYTE(*(Addr + 1));
    unsigned int Day = BCD_BYTE(*Addr);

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

unsigned char Date_645Format_Check(unsigned char *Addr)
{
    if ((*Addr > 0x06) || (*(Addr + 1) < 0x01) || (*(Addr + 1) > 0x31)
        || (*(Addr + 2) < 0x01) || (*(Addr + 2) > 0x12)) {
        return RS_ERR_OTHERS;
    }
    if (*(Addr + 1) > GetMonMaxDay645(Addr + 2)) return RS_ERR_OTHERS;
    return 0;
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

    nd_get_index_port(port, base, buf, 5);
    if (is_day) {
        if (buf[1] > ND_TARIFF_MAX_DAY_TABLES) buf[1] = ND_TARIFF_MAX_DAY_TABLES;
        if (num > ND_TARIFF_MAX_SEASONS) return RS_ERR_OTHERS;
    } else {
        if (buf[3] > ND_TARIFF_MAX_FEES) buf[3] = ND_TARIFF_MAX_FEES;
        if (num > ND_TARIFF_MAX_PERIODS) return RS_ERR_OTHERS;
    }
    for (uint8_t i = 0; i < num; i++) {
        if (!is_day && *(Addr + 3 * i) == 0) return RS_ERR_OTHERS;
        rows[i].value = *(Addr + 3 * i);
        rows[i].start = (uint16_t)(((uint16_t)BCD_BYTE(*(Addr + 3 * i + 2)) << 8)
                                   | BCD_BYTE(*(Addr + 3 * i + 1)));
    }
    if (is_day) {
        if (nd_tariff_validate_seasons(rows, num, buf[1]) != ND_TARIFF_VALID)
            return RS_ERR_OTHERS;
    } else {
        nd_tariff_error_t err = nd_tariff_validate_periods(rows, num, buf[3]);
        if (err == ND_TARIFF_ERR_VALUE) return RS_ERR_FEEOV;
        if (err != ND_TARIFF_VALID) return RS_ERR_OTHERS;
    }
    uint8_t max = is_day ? ND_TARIFF_MAX_SEASONS : ND_TARIFF_MAX_PERIODS;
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
    if ((*(Addr + 2) < 0x01) || (*(Addr + 2) > 0x31)
        || (*(Addr + 3) < 0x01) || (*(Addr + 3) > 0x12)) return RS_ERR_OTHERS;
    if (*(Addr + 2) > GetMonMaxDay645(Addr + 3)) return RS_ERR_OTHERS;
    return 0;
}
