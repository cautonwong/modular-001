/* Native C11 State Grid 698 parameter item table. */
#ifndef ND_SCHEMA_STATEGRID_PARAMETER_ITEM_PARAM_TABLE_H
#define ND_SCHEMA_STATEGRID_PARAMETER_ITEM_PARAM_TABLE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef ND_PARAM_TABLE_TYPES_DEFINED
#define ND_PARAM_TABLE_TYPES_DEFINED

typedef struct {
    uint16_t first_id;
    uint16_t last_id;
    uint32_t size;
    const uint8_t *data;
} nd_param_default_t;

typedef struct {
    uint16_t first_id;
    uint16_t last_id;
} nd_param_init_range_t;

typedef struct {
    int32_t  return_code;
    uint32_t addr;
    uint32_t size;
    uint32_t offset;
} nd_param_info_t;

#endif /* ND_PARAM_TABLE_TYPES_DEFINED */

#ifndef ND_PARAM_COMPACT_T_DEFINED
#define ND_PARAM_COMPACT_T_DEFINED
typedef struct {
    uint16_t first_id;
    uint8_t  count;   /* ids covered by this row, 1..255 */
    uint8_t  len;     /* bytes per id, 1..255 */
    uint16_t addr;    /* base offset in the parameter block */
} nd_param_compact_t;
typedef struct {
    uint16_t row;     /* index into nd_param_compact_t rows */
    const uint8_t *data;
} nd_param_compact_default_t;
_Static_assert(sizeof(nd_param_compact_t) == 6u, "compact parameter row must be 6 bytes");
#endif /* ND_PARAM_COMPACT_T_DEFINED */

_Static_assert(sizeof(nd_param_info_t) == 16u, "parameter info tuple must be 16 bytes");

#define ND_SG_PARAMETER_PARAM_RANGE_COUNT  (323u)
#define ND_SG_PARAMETER_PARAM_BLOCK_BYTES (7428u)
#define ND_SG_PARAMETER_PARAM_ID_CAPACITY  (65536u)
#define ND_SG_PARAMETER_PARAM_ID_COUNT     (586u)
#define ND_SG_PARAMETER_PARAM_DEFAULT_COUNT (207u)
#define ND_SG_PARAMETER_PARAM_INIT_COUNT    (3u)

/* Default-data side table symbols (sorted, defined by the profile). */
extern const uint8_t init_ASCII_AccuracyClass1[];
extern const uint8_t init_ASCII_Factor[];
extern const uint8_t init_ASCII_Ib[];
extern const uint8_t init_ASCII_Imax[];
extern const uint8_t init_ASCII_Imin[];
extern const uint8_t init_ASCII_Itr[];
extern const uint8_t init_ASCII_MeterType[];
extern const uint8_t init_ASCII_Un[];
extern const uint8_t init_ASCII_ptl645_Version[];
extern const uint8_t init_ActCombWrS_oad[];
extern const uint8_t init_Alarm_Credit1[];
extern const uint8_t init_Alarm_Credit2[];
extern const uint8_t init_AuthTime_DL645[];
extern const uint8_t init_AutoDisplayList[];
extern const uint8_t init_Balance_Time[];
extern const uint8_t init_BeforSet_SeasonT[];
extern const uint8_t init_BillDayWrS_oad[];
extern const uint8_t init_BillFreeze_depth[];
extern const uint8_t init_BillFreeze_oad[];
extern const uint8_t init_BillFreeze_period[];
extern const uint8_t init_Blt_Alarm_Byte[];
extern const uint8_t init_CoverOpenS_oad[];
extern const uint8_t init_Date_SoftWare[];
extern const uint8_t init_DayFreeze_depth[];
extern const uint8_t init_DayFreeze_oad[];
extern const uint8_t init_DayFreeze_period[];
extern const uint8_t init_DayFroze_Time[];
extern const uint8_t init_Day_Table00[];
extern const uint8_t init_Event_ReportFlag_3[];
extern const uint8_t init_Event_ReportMode_0[];
extern const uint8_t init_Event_ReportMode_1[];
extern const uint8_t init_Extend_Info[];
extern const uint8_t init_Factory_No[];
extern const uint8_t init_HoliDay_Table[];
extern const uint8_t init_HourFreeze_depth[];
extern const uint8_t init_HourFreeze_oad[];
extern const uint8_t init_HourFreeze_period[];
extern const uint8_t init_HourFroze_Inv[];
extern const uint8_t init_HourFroze_Mode[];
extern const uint8_t init_HourFroze_StartTime[];
extern const uint8_t init_ImaxProtectTime[];
extern const uint8_t init_ImaxProtectValue[];
extern const uint8_t init_InstantFreeze_depth[];
extern const uint8_t init_InstantFreeze_period[];
extern const uint8_t init_IrAuthenTime[];
extern const uint8_t init_KeyDisplayList[];
extern const uint8_t init_LoadRec_Inv1[];
extern const uint8_t init_LoadRec_Mode[];
extern const uint8_t init_LoadRec_Time[];
extern const uint8_t init_MeterRunWord[];
extern const uint8_t init_MeterWrS_oad[];
extern const uint8_t init_Meter_02Password[];
extern const uint8_t init_Meter_04Password[];
extern const uint8_t init_Meter_CT[];
extern const uint8_t init_Meter_Const1[];
extern const uint8_t init_Meter_Location1[];
extern const uint8_t init_Meter_Location3[];
extern const uint8_t init_Meter_Num[];
extern const uint8_t init_Meter_Password[];
extern const uint8_t init_MinuteFreeze_depth[];
extern const uint8_t init_MinuteFreeze_oad[];
extern const uint8_t init_MinuteFreeze_period[];
extern const uint8_t init_MonthFreeze_depth[];
extern const uint8_t init_MonthFreeze_oad[];
extern const uint8_t init_OverCurrentAS_oad[];
extern const uint8_t init_ParaInitFinish_Flag[];
extern const uint8_t init_PowerOffS_oad[];
extern const uint8_t init_Produced_Date[];
extern const uint8_t init_Protocol_List[];
extern const uint8_t init_Pulse_Width[];
extern const uint8_t init_Report3320_empty[];
extern const uint8_t init_ReportRstTime[];
extern const uint8_t init_Report_channel[];
extern const uint8_t init_SeasonDay_Para[];
extern const uint8_t init_SeasonTabCutFreeze_depth[];
extern const uint8_t init_SeasonTabWrS_oad[];
extern const uint8_t init_SeasonTable_Changetime[];
extern const uint8_t init_Season_Table0[];
extern const uint8_t init_SecretKeyWrS_oad[];
extern const uint8_t init_SecretKey_Num[];
extern const uint8_t init_SecurityMode_EXData[];
extern const uint8_t init_SoftWareNo[];
extern const uint8_t init_SoftWareNo_645[];
extern const uint8_t init_StepBillFreeze_oad[];
extern const uint8_t init_StepCutFreeze_depth[];
extern const uint8_t init_StepCutFreeze_oad[];
extern const uint8_t init_SwitchErrS_oad[];
extern const uint8_t init_TimeFroze_Mode[];
extern const uint8_t init_User_Number[];
extern const uint8_t init_WeekTabWrS_oad[];
extern const uint8_t init_Weekend[];
extern const uint8_t init_ZeroLineErrS_oad[];

static inline uint32_t nd_sg_parameter_param_block_bytes(void) {
    return ND_SG_PARAMETER_PARAM_BLOCK_BYTES;
}

/* Compact range table: delta streams with a 32-row block index.
 * A row holds the first id, id count, bytes per id and prefix-sum address. */
static const uint16_t k_sg_parameter_param_block_first[11] = {
    11u, 174u, 321u, 357u, 389u, 421u, 453u, 960u, 1002u, 1061u, 1528u,
};
static const uint8_t k_sg_parameter_param_block_off[11] = {
    0x00u, 0x13u, 0x28u, 0x3Bu, 0x3Eu, 0x41u, 0x44u, 0x55u, 0x5Eu, 0x66u, 0x73u,
};
static const uint8_t k_sg_parameter_param_fd_stream[118] = {
    0xFFu, 0x03u, 0x02u, 0xFFu, 0x07u, 0x01u, 0x02u, 0xFFu, 0x0Au, 0x01u, 0xFFu, 0x04u, 0x02u, 0x01u, 0x02u, 0x7Bu,
    0xFFu, 0x03u, 0x01u, 0xFFu, 0x07u, 0x01u, 0x02u, 0xFFu, 0x05u, 0x01u, 0x70u, 0xFFu, 0x04u, 0x01u, 0x02u, 0xFFu,
    0x05u, 0x01u, 0x02u, 0xFFu, 0x04u, 0x01u, 0x02u, 0x01u, 0xFFu, 0x03u, 0x01u, 0x02u, 0xFFu, 0x04u, 0x01u, 0x02u,
    0xFFu, 0x05u, 0x01u, 0x02u, 0xFFu, 0x0Bu, 0x01u, 0x02u, 0xFFu, 0x04u, 0x01u, 0xFFu, 0x1Fu, 0x01u, 0xFFu, 0x1Fu,
    0x01u, 0xFFu, 0x1Fu, 0x01u, 0xFFu, 0x0Eu, 0x01u, 0xE9u, 0x01u, 0x64u, 0x66u, 0xFFu, 0x07u, 0x01u, 0x07u, 0x05u,
    0xFFu, 0x03u, 0x01u, 0x0Eu, 0x0Eu, 0x08u, 0xFFu, 0x0Du, 0x01u, 0x02u, 0x03u, 0xFFu, 0x0Fu, 0x01u, 0xFFu, 0x06u,
    0x01u, 0x17u, 0xFFu, 0x17u, 0x01u, 0x06u, 0x01u, 0xD2u, 0x02u, 0x01u, 0x01u, 0x62u, 0xFFu, 0x13u, 0x01u, 0x02u,
    0xFFu, 0x06u, 0x01u, 0x01u, 0xD6u, 0x03u,
};
static const uint16_t k_sg_parameter_param_addr_first[11] = {
    216u, 48u, 3443u, 3381u, 2958u, 3054u, 3189u, 6234u, 6954u, 7236u, 7300u,
};
static const uint8_t k_sg_parameter_param_addr_off[11] = {
    0x00u, 0x08u, 0x16u, 0x22u, 0x2Cu, 0x2Fu, 0x35u, 0x4Fu, 0x6Eu, 0x8Cu, 0xB8u,
};
static const uint8_t k_sg_parameter_param_addr_stream[187] = {
    0xFFu, 0x1Bu, 0x18u, 0xB7u, 0x08u, 0xFFu, 0x03u, 0x18u, 0xFFu, 0x0Du, 0x18u, 0x82u, 0x20u, 0xFFu, 0x0Au, 0x7Eu,
    0xF0u, 0x07u, 0x34u, 0xFFu, 0x05u, 0x0Au, 0xFFu, 0x04u, 0x0Au, 0x40u, 0xFFu, 0x09u, 0x08u, 0xF7u, 0x03u, 0xFFu,
    0x10u, 0x0Cu, 0x99u, 0x2Cu, 0xFFu, 0x1Au, 0x7Eu, 0xE8u, 0x0Bu, 0xFFu, 0x03u, 0x06u, 0xFFu, 0x1Fu, 0x06u, 0xFFu,
    0x13u, 0x06u, 0xFFu, 0x0Cu, 0x0Cu, 0xFFu, 0x0Eu, 0x0Cu, 0xD8u, 0x1Eu, 0x94u, 0x03u, 0x94u, 0x03u, 0x10u, 0x06u,
    0x12u, 0x82u, 0x15u, 0x12u, 0x12u, 0x0Cu, 0x9Fu, 0x15u, 0x0Eu, 0xFAu, 0x01u, 0x06u, 0x06u, 0x58u, 0x58u, 0xA4u,
    0x05u, 0x0Cu, 0x0Cu, 0x06u, 0x44u, 0xFFu, 0x05u, 0x10u, 0x0Cu, 0x0Cu, 0x44u, 0x06u, 0x24u, 0x10u, 0x14u, 0x18u,
    0x18u, 0x0Eu, 0x44u, 0x0Cu, 0x0Cu, 0x10u, 0x0Cu, 0x10u, 0x14u, 0x18u, 0x06u, 0x9Cu, 0x01u, 0x06u, 0x06u, 0x1Eu,
    0x0Cu, 0x08u, 0x0Cu, 0xB7u, 0x14u, 0xCAu, 0x14u, 0x06u, 0x48u, 0x0Eu, 0x06u, 0x08u, 0x08u, 0x06u, 0x06u, 0x68u,
    0x43u, 0x88u, 0x01u, 0x44u, 0x14u, 0xFFu, 0x06u, 0x06u, 0x0Cu, 0xFFu, 0x04u, 0x08u, 0xDCu, 0x02u, 0xF5u, 0x23u,
    0x28u, 0x06u, 0xFDu, 0x18u, 0x12u, 0x18u, 0x12u, 0x12u, 0x6Cu, 0xE8u, 0x01u, 0x0Eu, 0xE8u, 0x01u, 0x08u, 0x0Eu,
    0x18u, 0x2Cu, 0x0Au, 0x10u, 0x10u, 0x0Au, 0x28u, 0xB2u, 0x2Fu, 0xA5u, 0x2Fu, 0x0Cu, 0xC6u, 0x02u, 0xE6u, 0x03u,
    0xE6u, 0x03u, 0xE6u, 0x03u, 0xE6u, 0x03u, 0x9Eu, 0x22u, 0x73u, 0xE8u, 0x02u,
};
static const uint8_t k_sg_parameter_param_len_off[11] = {
    0x00u, 0x03u, 0x0Du, 0x17u, 0x1Eu, 0x21u, 0x27u, 0x39u, 0x57u, 0x73u, 0x92u,
};
static const uint8_t k_sg_parameter_param_len_stream[149] = {
    0xFFu, 0x20u, 0x0Au, 0xFFu, 0x0Eu, 0x0Au, 0xFFu, 0x0Bu, 0x3Du, 0x18u, 0xFFu, 0x06u, 0x03u, 0xFFu, 0x04u, 0x03u,
    0x1Eu, 0xFFu, 0x0Au, 0x02u, 0xFFu, 0x11u, 0x04u, 0x04u, 0xFFu, 0x1Bu, 0x3Du, 0xFFu, 0x04u, 0x01u, 0xFFu, 0x20u,
    0x01u, 0xFFu, 0x13u, 0x01u, 0xFFu, 0x0Du, 0x04u, 0xFFu, 0x0Fu, 0x04u, 0x02u, 0x02u, 0x06u, 0x01u, 0xFFu, 0x04u,
    0x07u, 0x04u, 0x04u, 0xFFu, 0x04u, 0x01u, 0x03u, 0x03u, 0x2Au, 0x2Au, 0x04u, 0x04u, 0x01u, 0x20u, 0xFFu, 0x05u,
    0x06u, 0x04u, 0x04u, 0x20u, 0x01u, 0x10u, 0x02u, 0x08u, 0x0Au, 0x0Au, 0x05u, 0x20u, 0x04u, 0x04u, 0x06u, 0x04u,
    0x06u, 0x08u, 0x0Au, 0x01u, 0x4Cu, 0x01u, 0x01u, 0x01u, 0x0Du, 0x04u, 0x02u, 0x04u, 0x01u, 0x06u, 0x01u, 0x04u,
    0x05u, 0x01u, 0x02u, 0x02u, 0x01u, 0x01u, 0x10u, 0xFFu, 0x03u, 0x20u, 0x08u, 0xFFu, 0x06u, 0x01u, 0x04u, 0xFFu,
    0x04u, 0x02u, 0x04u, 0x04u, 0x0Au, 0x12u, 0x01u, 0x65u, 0x07u, 0x0Au, 0x07u, 0x07u, 0x34u, 0x72u, 0x05u, 0x72u,
    0x02u, 0x05u, 0x0Au, 0x14u, 0x03u, 0x06u, 0x06u, 0x03u, 0x12u, 0xFFu, 0x03u, 0x04u, 0xA1u, 0xFFu, 0x04u, 0xF1u,
    0x04u, 0x02u, 0x6Cu, 0x34u, 0x04u,
};
static const uint16_t k_sg_parameter_param_count_row[9] = {
    207u, 208u, 217u, 221u, 222u, 223u, 224u, 239u, 262u,
};
static const uint8_t k_sg_parameter_param_count_val[9] = {
    100u, 100u, 5u, 14u, 14u, 8u, 8u, 3u, 20u,
};


typedef struct {
    const uint8_t *p;
    uint8_t left;
    uint8_t value;
} nd_sg_param_rle_t;

static inline uint8_t nd_sg_parameter_param_rle_next(nd_sg_param_rle_t *it) {
    if (it->left == 0u) {
        uint8_t c = *it->p++;
        if (c == 0xFFu) {
            uint8_t n = *it->p++;
            if (n == 0u) {
                it->value = 0xFFu;
                it->left = 1u;
            } else {
                it->value = *it->p++;
                it->left = n;
            }
        } else {
            it->value = c;
            it->left = 1u;
        }
    }
    it->left--;
    return it->value;
}

static inline uint16_t nd_sg_parameter_param_rle_var(nd_sg_param_rle_t *it) {
    uint32_t v = 0u;
    uint8_t shift = 0u, c;
    do {
        c = nd_sg_parameter_param_rle_next(it);
        v |= (uint32_t)(c & 0x7Fu) << shift;
        shift = (uint8_t)(shift + 7u);
    } while ((c & 0x80u) != 0u);
    return (uint16_t)v;
}

static inline uint16_t nd_sg_parameter_param_first_at(size_t idx) {
    size_t block = idx >> 5;
    uint32_t v = k_sg_parameter_param_block_first[block];
    nd_sg_param_rle_t it = { k_sg_parameter_param_fd_stream + k_sg_parameter_param_block_off[block], 0u, 0u };
    for (size_t i = (block << 5) + 1u; i <= idx; ++i) {
        v += nd_sg_parameter_param_rle_var(&it);
    }
    return (uint16_t)v;
}

static inline uint16_t nd_sg_parameter_param_addr_at(size_t idx) {
    size_t block = idx >> 5;
    uint32_t v = k_sg_parameter_param_addr_first[block];
    nd_sg_param_rle_t it = { k_sg_parameter_param_addr_stream + k_sg_parameter_param_addr_off[block], 0u, 0u };
    for (size_t i = (block << 5) + 1u; i <= idx; ++i) {
        uint32_t z = nd_sg_parameter_param_rle_var(&it);
        int32_t d = (int32_t)(z >> 1) ^ -(int32_t)(z & 1u);
        v = (uint32_t)((int32_t)v + d);
    }
    return (uint16_t)v;
}

static inline uint8_t nd_sg_parameter_param_len_at(size_t idx) {
    size_t block = idx >> 5;
    nd_sg_param_rle_t it = { k_sg_parameter_param_len_stream + k_sg_parameter_param_len_off[block], 0u, 0u };
    size_t skip = idx & 31u;
    while (skip-- != 0u) {
        (void)nd_sg_parameter_param_rle_next(&it);
    }
    return nd_sg_parameter_param_rle_next(&it);
}

static inline uint8_t nd_sg_parameter_param_count_at(size_t idx) {
    for (size_t j = 0u; j < sizeof(k_sg_parameter_param_count_row) / sizeof(k_sg_parameter_param_count_row[0]); ++j) {
        if (k_sg_parameter_param_count_row[j] == (uint16_t)idx) {
            return k_sg_parameter_param_count_val[j];
        }
    }
    return 1u;
}

static inline int nd_sg_parameter_param_get_row(size_t idx, nd_param_compact_t *out) {
    if (idx >= ND_SG_PARAMETER_PARAM_RANGE_COUNT || out == NULL) {
        return -1;
    }
    out->first_id = nd_sg_parameter_param_first_at(idx);
    out->count = nd_sg_parameter_param_count_at(idx);
    out->len = nd_sg_parameter_param_len_at(idx);
    out->addr = nd_sg_parameter_param_addr_at(idx);
    return 0;
}

/* Default-data side table: a row index into the compact table plus
 * the init symbol. First id and size come from that row.
 */
static const uint8_t k_sg_parameter_param_default_delta_idx[8] = {
    32u, 114u, 168u, 196u, 198u, 199u, 204u, 205u,
};
static const uint8_t k_sg_parameter_param_default_delta_val[8] = {
    19u, 29u, 2u, 2u, 6u, 15u, 2u, 3u,
};

static inline uint8_t nd_sg_parameter_param_default_delta_at(uint8_t idx) {
    for (size_t j = 0u; j < sizeof(k_sg_parameter_param_default_delta_idx); ++j) {
        if (k_sg_parameter_param_default_delta_idx[j] == idx) {
            return k_sg_parameter_param_default_delta_val[j];
        }
    }
    return 1u;
}

static const uint8_t *const k_sg_parameter_param_default_unique[92] = {
    init_MinuteFreeze_oad, init_HourFreeze_oad, init_DayFreeze_oad, init_BillFreeze_oad,
    init_MonthFreeze_oad, init_StepCutFreeze_oad, init_StepBillFreeze_oad, init_MinuteFreeze_period,
    init_HourFreeze_period, init_DayFreeze_period, init_BillFreeze_period, init_InstantFreeze_period,
    init_MinuteFreeze_depth, init_HourFreeze_depth, init_DayFreeze_depth, init_BillFreeze_depth,
    init_MonthFreeze_depth, init_SeasonTabCutFreeze_depth, init_StepCutFreeze_depth, init_InstantFreeze_depth,
    init_OverCurrentAS_oad, init_PowerOffS_oad, init_MeterWrS_oad, init_SeasonTabWrS_oad,
    init_WeekTabWrS_oad, init_BillDayWrS_oad, init_CoverOpenS_oad, init_ActCombWrS_oad,
    init_SecretKeyWrS_oad, init_SwitchErrS_oad, init_ZeroLineErrS_oad, init_Event_ReportMode_1,
    init_Event_ReportFlag_3, init_Event_ReportMode_0, init_AutoDisplayList, init_KeyDisplayList,
    init_User_Number, init_Meter_Num, init_SeasonTable_Changetime, init_Alarm_Credit1,
    init_Alarm_Credit2, init_SeasonDay_Para, init_SecretKey_Num, init_Weekend,
    init_Season_Table0, init_Day_Table00, init_Meter_CT, init_Pulse_Width,
    init_ASCII_Factor, init_ASCII_Un, init_ASCII_Imin, init_ASCII_Itr,
    init_ASCII_Ib, init_ASCII_Imax, init_ASCII_AccuracyClass1, init_Meter_Const1,
    init_ASCII_MeterType, init_MeterRunWord, init_SoftWareNo, init_Balance_Time,
    init_Meter_Password, init_Meter_Location1, init_Meter_Location3, init_Factory_No,
    init_Date_SoftWare, init_Extend_Info, init_Produced_Date, init_Protocol_List,
    init_Report_channel, init_ImaxProtectValue, init_ImaxProtectTime, init_IrAuthenTime,
    init_HoliDay_Table, init_Blt_Alarm_Byte, init_HourFroze_StartTime, init_HourFroze_Inv,
    init_DayFroze_Time, init_ReportRstTime, init_ASCII_ptl645_Version, init_SoftWareNo_645,
    init_LoadRec_Mode, init_TimeFroze_Mode, init_HourFroze_Mode, init_LoadRec_Time,
    init_LoadRec_Inv1, init_Meter_02Password, init_Meter_04Password, init_SecurityMode_EXData,
    init_BeforSet_SeasonT, init_Report3320_empty, init_AuthTime_DL645, init_ParaInitFinish_Flag,
};
static const uint8_t k_sg_parameter_param_default_data[207] = {
    0u, 1u, 2u, 3u, 4u, 2u, 2u, 2u, 5u, 6u, 2u, 7u, 8u, 9u, 10u, 9u, 9u, 9u, 9u, 9u,
    9u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 17u, 17u, 18u, 17u, 19u, 20u, 21u, 22u, 21u, 22u, 21u, 22u,
    23u, 24u, 25u, 26u, 21u, 21u, 22u, 27u, 22u, 22u, 28u, 22u, 22u, 22u, 29u, 21u, 26u, 21u, 21u, 30u,
    31u, 32u, 33u, 33u, 33u, 33u, 33u, 33u, 33u, 33u, 31u, 33u, 33u, 33u, 33u, 33u, 33u, 33u, 33u, 33u,
    33u, 33u, 33u, 31u, 33u, 33u, 33u, 33u, 33u, 31u, 31u, 31u, 31u, 31u, 31u, 31u, 31u, 33u, 31u, 31u,
    31u, 31u, 31u, 31u, 31u, 31u, 31u, 31u, 31u, 31u, 33u, 31u, 31u, 31u, 31u, 34u, 35u, 36u, 37u, 38u,
    38u, 38u, 38u, 39u, 40u, 41u, 42u, 43u, 37u, 44u, 44u, 45u, 45u, 46u, 46u, 47u, 48u, 49u, 50u, 51u,
    52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u, 61u, 62u, 56u, 63u, 63u, 64u, 63u, 64u, 65u, 66u,
    57u, 67u, 57u, 37u, 37u, 68u, 69u, 70u, 71u, 72u, 57u, 73u, 74u, 75u, 76u, 76u, 77u, 57u, 78u, 48u,
    48u, 48u, 79u, 80u, 81u, 81u, 81u, 82u, 81u, 83u, 84u, 84u, 84u, 84u, 85u, 86u, 66u, 31u, 87u, 88u,
    89u, 89u, 89u, 89u, 89u, 90u, 91u,
};

/* Direct-copy init ranges; every other default follows the prefix/repeat rule. */
static const nd_param_init_range_t k_sg_parameter_param_init_ranges[3] = {
    { 0x012Cu, 0x01D2u },
    { 0x0578u, 0x05F0u },
    { 0x05F6u, 0x07CFu },
};

static inline int nd_sg_parameter_param_find(uint16_t id) {
    size_t lo = 0u, hi = ND_SG_PARAMETER_PARAM_RANGE_COUNT;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2u;
        nd_param_compact_t row;
        (void)nd_sg_parameter_param_get_row(mid, &row);
        uint32_t first = (uint32_t)row.first_id;
        if ((uint32_t)id < first) {
            hi = mid;
        } else if ((uint32_t)id >= first + (uint32_t)row.count) {
            lo = mid + 1u;
        } else {
            return (int)mid;
        }
    }
    return -1;
}

static inline int nd_sg_parameter_param_range(uint16_t id, nd_param_compact_t *out) {
    int idx = nd_sg_parameter_param_find(id);
    if (idx < 0) {
        return -1;
    }
    return nd_sg_parameter_param_get_row((size_t)idx, out);
}

static inline int nd_sg_parameter_param_lookup(uint16_t id, nd_param_info_t *out) {
    nd_param_compact_t row;
    if (out != NULL) {
        out->return_code = -1;
        out->addr = 0u;
        out->size = 0u;
        out->offset = 0u;
    }
    if (nd_sg_parameter_param_range(id, &row) != 0) {
        return -1;
    }
    if (out != NULL) {
        out->return_code = 1;
        out->addr = (uint32_t)row.addr;
        out->size = (uint32_t)row.count * row.len + 2u;
        out->offset = (uint32_t)(id - row.first_id) * row.len;
    }
    return 0;
}

static inline int nd_sg_parameter_param_check(void) {
    size_t i, j;
    uint32_t total = 0u;
    if (ND_SG_PARAMETER_PARAM_RANGE_COUNT == 0u) {
        return -1;
    }
    for (i = 0u; i < ND_SG_PARAMETER_PARAM_RANGE_COUNT; ++i) {
        nd_param_compact_t row;
        (void)nd_sg_parameter_param_get_row(i, &row);
        uint32_t row_bytes;
        if (row.count == 0u || row.len == 0u) {
            return -1;
        }
        row_bytes = (uint32_t)row.count * (uint32_t)row.len + 2u;
        if ((uint32_t)row.first_id + (uint32_t)row.count > 65536u) {
            return -1;
        }
        if ((uint32_t)row.addr + row_bytes > ND_SG_PARAMETER_PARAM_BLOCK_BYTES) {
            return -1;
        }
        if (i > 0u) {
            nd_param_compact_t prev;
            (void)nd_sg_parameter_param_get_row(i - 1u, &prev);
            uint32_t prev_end = (uint32_t)prev.first_id + (uint32_t)prev.count;
            if (prev_end > (uint32_t)row.first_id) {
                return -1;
            }
        }
        for (j = 0u; j < i; ++j) {
            nd_param_compact_t other_row;
            (void)nd_sg_parameter_param_get_row(j, &other_row);
            uint32_t other = (uint32_t)other_row.addr;
            uint32_t other_end = other + (uint32_t)other_row.count * (uint32_t)other_row.len + 2u;
            if (other < (uint32_t)row.addr + row_bytes && (uint32_t)row.addr < other_end) {
                return -1;
            }
        }
        total += row_bytes;
        if (total > 65535u) {
            return -1;
        }
    }
    if (total != ND_SG_PARAMETER_PARAM_BLOCK_BYTES) {
        return -1;
    }
    {
        uint16_t row = 46u, prev_row = 46u;
        for (i = 0u; i < ND_SG_PARAMETER_PARAM_DEFAULT_COUNT; ++i) {
            if (i > 0u) row = (uint16_t)(row + nd_sg_parameter_param_default_delta_at((uint8_t)(i - 1u)));
            if (row >= ND_SG_PARAMETER_PARAM_RANGE_COUNT) {
                return -1;
            }
            if (k_sg_parameter_param_default_unique[k_sg_parameter_param_default_data[i]] == NULL) {
                return -1;
            }
            if (i > 0u && nd_sg_parameter_param_first_at(prev_row) >= nd_sg_parameter_param_first_at(row)) {
                return -1;
            }
            prev_row = row;
        }
    }
    for (i = 0u; i < ND_SG_PARAMETER_PARAM_INIT_COUNT; ++i) {
        if (k_sg_parameter_param_init_ranges[i].first_id > k_sg_parameter_param_init_ranges[i].last_id) {
            return -1;
        }
        if (i > 0u && k_sg_parameter_param_init_ranges[i - 1u].last_id >= k_sg_parameter_param_init_ranges[i].first_id) {
            return -1;
        }
    }
    return 0;
}

#ifdef __cplusplus
}
#endif

#endif /* ND_SCHEMA_STATEGRID_PARAMETER_ITEM_PARAM_TABLE_H */
