/* Native C11 DL/T 645 DI table (compact SoA, sorted binary search). */

#include <stdint.h>

#include "components/protocol/dl645/nd645_types.h"
#include "components/profiles/stategrid_single/protocol698/factory_cfg.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/nd_sg_generated.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"

/* format byte: bits 0..4 format, bit5 R, bit6 W, bit7 FACTORY.
 * lenmem byte: bits 0..5 length, bits 6..7 memory code (0 none, 1 RAM,
 * 2 parameter_1, 3 E2PROM). */
#define SG645_TABLE_COUNT 110u

static const uint32_t k_sg645_block_first[7] = {
    67109121u, 67109638u, 67110145u, 67111173u, 67113475u, 2785018625u, 2818572804u,
};
static const uint16_t k_sg645_block_off[7] = {
    0u, 18u, 36u, 56u, 77u, 106u, 128u,
};
static const uint8_t k_sg645_di_stream[147] = {
    1u, 4u, 1u, 5u, 245u, 1u, 1u, 1u, 1u, 1u, 2u, 250u,
    1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 249u, 1u, 1u, 1u,
    1u, 1u, 1u, 1u, 2u, 2u, 1u, 1u, 1u, 1u, 242u, 1u,
    1u, 1u, 1u, 3u, 248u, 1u, 2u, 128u, 2u, 2u, 2u, 252u,
    1u, 1u, 255u, 1u, 1u, 1u, 1u, 1u, 1u, 251u, 1u, 1u,
    1u, 1u, 1u, 252u, 1u, 1u, 1u, 128u, 2u, 2u, 252u, 9u,
    3u, 253u, 1u, 1u, 1u, 254u, 3u, 1u, 1u, 1u, 1u, 252u,
    1u, 2u, 254u, 229u, 35u, 1u, 255u, 129u, 28u, 128u, 238u, 191u,
    3u, 1u, 1u, 1u, 252u, 133u, 128u, 140u, 10u, 1u, 2u, 2u,
    1u, 1u, 2u, 134u, 154u, 4u, 69u, 172u, 225u, 251u, 15u, 1u,
    1u, 1u, 2u, 251u, 1u, 2u, 1u, 1u, 4u, 2u, 1u, 1u,
    246u, 251u, 191u, 7u, 1u, 78u, 1u, 1u, 2u, 170u, 1u, 241u,
    253u, 63u, 1u,
};

static const uint16_t k_sg645_addr[SG645_TABLE_COUNT] = {
    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),    (uint16_t)(SeasonTable_Changetime),    (uint16_t)(DayTable_Changetime),    (uint16_t)(0xFFFF),    (uint16_t)(SeasonDay_Para),
    (uint16_t)(SeasonDay_Para+1),    (uint16_t)(SeasonDay_Para+2),    (uint16_t)(SeasonDay_Para+3),    (uint16_t)(SeasonDay_Para+4),    (uint16_t)(Step_Num),    (uint16_t)(0xFFFF),
    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),    (uint16_t)(Meter_CT),    (uint16_t)(Meter_PT),
    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),    (uint16_t)(ASCII_AssetsMan),    (uint16_t)(ASCII_Un),    (uint16_t)(ASCII_Ib),
    (uint16_t)(ASCII_Imax),    (uint16_t)(ASCII_AccuracyClass1),    (uint16_t)(Meter_Const1),    (uint16_t)(ASCII_MeterType),    (uint16_t)(Produced_Date645),    (uint16_t)(ASCII_ptl645_Version),
    (uint16_t)(User_Number),    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),
    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),    (uint16_t)(Measure_Mode),    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),
    (uint16_t)(Weekend),    (uint16_t)(WeekendFee),    (uint16_t)(LoadRec_Mode),    (uint16_t)(TimeFroze_Mode),    (uint16_t)(InsFroze_Mode),    (uint16_t)(AppointFroze_Mode),
    (uint16_t)(HourFroze_Mode),    (uint16_t)(DayFroze_Mode),    (uint16_t)(LoadRec_Time),    (uint16_t)(LoadRec_Inv1),    (uint16_t)(LoadRec_Inv2),    (uint16_t)(LoadRec_Inv3),
    (uint16_t)(LoadRec_Inv4),    (uint16_t)(Balance_Time),    (uint16_t)(Balance_Time+1),    (uint16_t)(Balance_Time+2),    (uint16_t)(Meter_02Password),    (uint16_t)(Meter_04Password),
    (uint16_t)(MeterRunWord),    (uint16_t)(0xFFFF),    (uint16_t)(HourFroze_StartTime),    (uint16_t)(HourFroze_Inv),    (uint16_t)(DayFroze_Time),    (uint16_t)(Remote_RelayOffTime),
    (uint16_t)(ImaxProtectValue),    (uint16_t)(ImaxProtectTime),    (uint16_t)(IrAuthenTime),    (uint16_t)(ReportRstTime),    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),
    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),    (uint16_t)(ASCII_SoftWareNo),    (uint16_t)(ASCII_HardWareNo),    (uint16_t)(ASCII_Factor),
    (uint16_t)(SoftWareNo_645),    (uint16_t)(ADJ_Pgain0),    (uint16_t)(ADJ_Pgain1),    (uint16_t)(ADJ_K),    (uint16_t)(ADJ_Other),    (uint16_t)(0xFFFF),
    (uint16_t)(0xFFFF),    (uint16_t)(Un_Cmp_Value),    (uint16_t)(0xFFFF),    (uint16_t)(ResetCount),    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),
    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),    (uint16_t)(ADJ_Pgain0),
    (uint16_t)(ADJ_Pgain1),    (uint16_t)(0xFFFF),    (uint16_t)(ADJ_K),    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),
    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),
    (uint16_t)(0xFFFF),    (uint16_t)(0xFFFF),
};

static const uint8_t k_sg645_fmtflags[SG645_TABLE_COUNT] = {
    0x61u,    0x62u,    0x64u,    0x64u,    0x63u,    0x66u,    0x66u,    0x66u,    0x66u,    0x66u,    0x66u,    0x68u,
    0x68u,    0x68u,    0x68u,    0x68u,    0x66u,    0x66u,    0x68u,    0x65u,    0x67u,    0x60u,    0xE0u,    0xE0u,
    0xE0u,    0xE0u,    0xE6u,    0xE0u,    0xE0u,    0xE0u,    0xE0u,    0x69u,    0x28u,    0x28u,    0x28u,    0x28u,
    0x28u,    0x28u,    0x6Cu,    0x68u,    0x68u,    0x68u,    0x6Cu,    0x60u,    0x60u,    0x60u,    0x60u,    0x60u,
    0x60u,    0x60u,    0x60u,    0x60u,    0x60u,    0x60u,    0x60u,    0x6Au,    0x6Au,    0x6Au,    0x40u,    0x40u,
    0x6Bu,    0x68u,    0x60u,    0x60u,    0x60u,    0x66u,    0x66u,    0x66u,    0x66u,    0x60u,    0x30u,    0x4Fu,
    0x68u,    0x68u,    0x68u,    0xE0u,    0xE0u,    0xE0u,    0xE0u,    0xE0u,    0xE0u,    0xE0u,    0xE0u,    0xE0u,
    0xE0u,    0xE0u,    0x68u,    0xE0u,    0x68u,    0xE0u,    0xC0u,    0x20u,    0xC0u,    0xE0u,    0xC0u,    0xE0u,
    0xE0u,    0xC0u,    0xE0u,    0xC0u,    0xEEu,    0x68u,    0x68u,    0x68u,    0x68u,    0x60u,    0x68u,    0x60u,
    0xE0u,    0xE0u,
};

static const uint8_t k_sg645_lenmem[SG645_TABLE_COUNT] = {
    0x44u,    0x43u,    0xC5u,    0xC5u,    0x47u,    0xC1u,    0xC1u,    0xC1u,    0xC1u,    0xC2u,    0xC1u,    0xC1u,
    0xC1u,    0xC1u,    0xC1u,    0xC1u,    0xC3u,    0xC3u,    0xC1u,    0xC6u,    0xC6u,    0xE0u,    0xC6u,    0xC6u,
    0xC6u,    0xC4u,    0xC3u,    0xCAu,    0xCAu,    0xD0u,    0xC6u,    0xCBu,    0x42u,    0x42u,    0x42u,    0x42u,
    0x42u,    0x4Eu,    0xC1u,    0xC1u,    0xC1u,    0xC1u,    0xC1u,    0xC1u,    0xC1u,    0xC1u,    0xC1u,    0xC1u,
    0xC1u,    0xC1u,    0xC4u,    0xC2u,    0xC2u,    0xC2u,    0xC2u,    0xC2u,    0xC2u,    0xC2u,    0xC4u,    0xC4u,
    0xC1u,    0xC8u,    0xC5u,    0xC1u,    0xC2u,    0xC2u,    0xC3u,    0xC2u,    0xC1u,    0xC1u,    0x0Cu,    0x0Cu,
    0xC2u,    0xC1u,    0xC1u,    0xE0u,    0xE0u,    0xE0u,    0xC8u,    0x88u,    0x88u,    0x98u,    0x84u,    0xC4u,
    0xD2u,    0x88u,    0x44u,    0xC4u,    0x41u,    0x41u,    0x41u,    0x46u,    0x00u,    0xC8u,    0x00u,    0x88u,
    0x88u,    0x34u,    0x94u,    0x08u,    0x05u,    0xC4u,    0x42u,    0x02u,    0xC1u,    0x06u,    0x42u,    0xFFu,
    0x04u,    0x04u,
};

int nd_sg645_lookup(uint32_t di, uintptr_t *addr, uint16_t *format,
                    uint32_t *info)
{
    uint16_t low = 0, high = SG645_TABLE_COUNT;
    if (di == 0xA8001001u) {
        *addr = (uintptr_t)(FirmWareVersion);
        *format = FORMAT_00;
        *info = (uint32_t)(SG645_INFO_R | SG645_INFO_RAM | 20u);
        return 1;
    }
    while (low < high) {
        uint16_t mid = (uint16_t)((low + high) / 2);
        uint16_t block = (uint16_t)(mid >> 4);
        uint32_t val = k_sg645_block_first[block];
        const uint8_t *p = k_sg645_di_stream + k_sg645_block_off[block];
        for (uint16_t i = (uint16_t)((block << 4) + 1u); i <= mid; i++) {
            uint32_t delta = 0;
            uint8_t shift = 0, c;
            do {
                c = *p++;
                delta |= (uint32_t)(c & 0x7Fu) << shift;
                shift = (uint8_t)(shift + 7u);
            } while (c & 0x80u);
            val += delta;
        }
        if (val < di) low = (uint16_t)(mid + 1);
        else high = mid;
    }
    if (low >= SG645_TABLE_COUNT) return 0;
    uint16_t mid = low, block = (uint16_t)(mid >> 4);
    uint32_t val = k_sg645_block_first[block];
    const uint8_t *p = k_sg645_di_stream + k_sg645_block_off[block];
    for (uint16_t i = (uint16_t)((block << 4) + 1u); i <= mid; i++) {
        uint32_t delta = 0;
        uint8_t shift = 0, c;
        do {
            c = *p++;
            delta |= (uint32_t)(c & 0x7Fu) << shift;
            shift = (uint8_t)(shift + 7u);
        } while (c & 0x80u);
        val += delta;
    }
    if (val != di) return 0;
    uint8_t ff = k_sg645_fmtflags[low];
    *addr = (uintptr_t)k_sg645_addr[low];
    *format = (uint16_t)(ff & 0x1Fu);
    uint16_t lm = k_sg645_lenmem[low];
    *info = (uint32_t)(lm | ((uint16_t)(ff & 0xE0u) << 3));
    if (di == 0xA8F000FFu) *info |= SG645_INFO_LEN_FF;
    return 1;
}
