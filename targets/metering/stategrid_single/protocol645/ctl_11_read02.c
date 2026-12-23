#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include <stddef.h>
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "645id_table.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"

enum {
    R02_VOLT, R02_SIGN2, R02_TEMP, R02_HEX, R02_PF,
    R02_BATTT, R02_ZERO, R02_AUTH, R02_IR
};

#define R02_ROW(id, kind, rep, f3) \
    ((uint32_t)(id) | ((uint32_t)(kind) << 26) | ((uint32_t)(rep) << 29) \
     | ((uint32_t)(f3) << 31))
#define R02_OFF(field) ((uint16_t)nd_mbase_offset_##field())

static const uint32_t read02_map[] = {
    R02_ROW(0x02010100, R02_VOLT, 0, 0),  R02_ROW(0x0201FF00, R02_VOLT, 1, 0),
    R02_ROW(0x02020100, R02_SIGN2, 0, 0), R02_ROW(0x0202FF00, R02_SIGN2, 1, 0),
    R02_ROW(0x02030000, R02_SIGN2, 0, 0), R02_ROW(0x02030100, R02_SIGN2, 0, 0),
    R02_ROW(0x0203FF00, R02_SIGN2, 2, 0), R02_ROW(0x02050000, R02_HEX, 0, 1),
    R02_ROW(0x02050100, R02_HEX, 0, 1),   R02_ROW(0x0205FF00, R02_HEX, 2, 1),
    R02_ROW(0x02060000, R02_PF, 0, 0),    R02_ROW(0x02060100, R02_PF, 0, 0),
    R02_ROW(0x0206FF00, R02_PF, 2, 0),    R02_ROW(0x02800001, R02_SIGN2, 0, 0),
    R02_ROW(0x02800002, R02_HEX, 0, 0),   R02_ROW(0x02800007, R02_TEMP, 0, 0),
    R02_ROW(0x02800008, R02_HEX, 0, 0),   R02_ROW(0x0280000A, R02_BATTT, 0, 0),
    R02_ROW(0x0280000B, R02_ZERO, 0, 0),  R02_ROW(0x02800020, R02_ZERO, 0, 0),
    R02_ROW(0x02800021, R02_ZERO, 0, 0),  R02_ROW(0x02800022, R02_AUTH, 0, 0),
    R02_ROW(0x02800023, R02_IR, 0, 0),
};

static const uint16_t read02_off[] = {
    R02_OFF(voltage_ac), R02_OFF(voltage_ac), R02_OFF(current_l),
    R02_OFF(current_l), R02_OFF(active_power), R02_OFF(active_power),
    R02_OFF(active_power), R02_OFF(apparent_power), R02_OFF(apparent_power),
    R02_OFF(apparent_power), R02_OFF(power_factor), R02_OFF(power_factor),
    R02_OFF(power_factor), R02_OFF(current_n), R02_OFF(frequency),
    R02_OFF(temperature), R02_OFF(voltage_battery), 0, 0, 0, 0,
    R02_OFF(auth_timeout_645), R02_OFF(infrared_auth_timeout),
};

static void encode_signed_word(uint8_t *p, int32_t value, uint8_t sign_at)
{
    if (value < 0) {
        WORD_BCD2(p, (uint32_t)(~value + 1));
        p[sign_at] |= 0x80;
    } else {
        WORD_BCD2(p, (uint32_t)value);
    }
}

int read_02( void *instance, unsigned long ID , uint8_t *p_rx, uint8_t* p_tx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    const uint8_t *mb = (const uint8_t *)nd_mb_mbase(instance);
    uint32_t temp = 0;

    (void)p_rx;
    for (uint8_t i = 0; i < sizeof(read02_map) / sizeof(read02_map[0]); i++) {
        uint32_t e = read02_map[i];
        if ((e & 0x03FFFFFFu) != (uint32_t)ID) continue;
        uint8_t kind = (uint8_t)((e >> 26) & 7u);
        int32_t v = *(const int32_t *)(const void *)(mb + read02_off[i]);
        uint8_t len;
        if (kind <= R02_PF) {
            uint32_t mag = v < 0 ? (uint32_t)(~v + 1) : (uint32_t)v;
            if (kind == R02_VOLT) WORD_BCD2(p_tx, (uint16_t)v);
            else if (kind == R02_HEX) HEX_BCD(p_tx, (uint32_t)v);
            else if (kind == R02_PF) {
                WORD_BCD2(p_tx, mag);
                if (v < 0) p_tx[1] |= 0x80;
            } else {
                HEX_BCD(p_tx, mag);
                if (v < 0) p_tx[kind == R02_SIGN2 ? 2 : 1] |= 0x80;
            }
            len = (kind == R02_SIGN2) ? 3 : (kind == R02_HEX ? ((e >> 31) ? 3 : 2) : 2);
            uint8_t rep = (uint8_t)((e >> 29) & 3u);
            if (rep == 1) {
                memset(p_tx + len, 0xFF, (uint16_t)(2 * len));
                len = (uint8_t)(3 * len);
            } else if (rep == 2) {
                memcpy(p_tx + len, p_tx, len);
                memset(p_tx + 2 * len, 0xFF, (uint16_t)(2 * len));
                len = (uint8_t)(4 * len);
            }
            return (int)len;
        }
        if (kind == R02_BATTT) {
            uint32_t addr = (DEV_EEPROM << 24) + (mbase_block_parameter << 16)
                            + Bat_UseTime;
            nd_get_index_port(port, addr, (uint8_t *)&temp, 4);
            HEX_BCD(p_tx, temp / 60);
            len = 4;
        } else if (kind == R02_ZERO) {
            len = 4;
        } else if (kind == R02_AUTH) {
            temp = ((uint32_t)v + 59) / 60;
            if (temp > 9999) temp = 9999;
            temp = shorthex_to_bcd((uint16_t)temp);
            p_tx[0] = (uint8_t)temp; p_tx[1] = (uint8_t)(temp >> 8);
            len = 2;
        } else {
            temp = ((uint32_t)v + 59) / 60;
            if (temp > 99) temp = 99;
            p_tx[0] = bytehex_to_bcd((uint8_t)temp);
            len = 1;
        }
        return (int)len;
    }
    *(p_tx - 4) = RS_ERR_ID;
    return -1;
}
