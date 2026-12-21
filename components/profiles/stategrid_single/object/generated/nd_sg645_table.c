/* Native C11 DL/T 645 DI table (sorted binary search). */

#include <stdint.h>

#include "components/protocol/dl645/nd645_types.h"
#include "components/profiles/stategrid_single/protocol698/factory_cfg.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/nd_sg_generated.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"

typedef struct {
    uint32_t di;
    uint32_t info;
    uint16_t address;
    uint8_t format;
} nd_sg645_di_t;
_Static_assert(sizeof(nd_sg645_di_t) == 12u, "645 DI row must stay 12 bytes");

static const nd_sg645_di_t k_sg645_table[] = {
    { 0x04000101u, (uint32_t)(CommData_WR + CommData_RAM + CommData_SECONDLY + 4), (uint16_t)(0xFFFF), FORMAT_01 },
    { 0x04000102u, (uint32_t)(CommData_WR + CommData_RAM + CommData_SECONDLY + 3), (uint16_t)(0xFFFF), FORMAT_02 },
    { 0x04000106u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 5), (uint16_t)(SeasonTable_Changetime), FORMAT_04 },
    { 0x04000107u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 5), (uint16_t)(DayTable_Changetime), FORMAT_04 },
    { 0x0400010Cu, (uint32_t)(CommData_WR + CommData_RAM + CommData_SECONDLY + 7), (uint16_t)(0xFFFF), FORMAT_03 },
    { 0x04000201u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(SeasonDay_Para), FORMAT_06 },
    { 0x04000202u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(SeasonDay_Para+1), FORMAT_06 },
    { 0x04000203u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(SeasonDay_Para+2), FORMAT_06 },
    { 0x04000204u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(SeasonDay_Para+3), FORMAT_06 },
    { 0x04000205u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 2), (uint16_t)(SeasonDay_Para+4), FORMAT_06 },
    { 0x04000207u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(Step_Num), FORMAT_06 },
    { 0x04000301u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(0xFFFF), FORMAT_08 },
    { 0x04000302u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(0xFFFF), FORMAT_08 },
    { 0x04000303u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(0xFFFF), FORMAT_08 },
    { 0x04000304u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(0xFFFF), FORMAT_08 },
    { 0x04000305u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(0xFFFF), FORMAT_08 },
    { 0x04000306u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 3), (uint16_t)(Meter_CT), FORMAT_06 },
    { 0x04000307u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 3), (uint16_t)(Meter_PT), FORMAT_06 },
    { 0x04000308u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(0xFFFF), FORMAT_08 },
    { 0x04000401u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 6), (uint16_t)(0xFFFF), FORMAT_05 },
    { 0x04000402u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_PROGRAM + 6), (uint16_t)(0xFFFF), FORMAT_07 },
    { 0x04000403u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 32), (uint16_t)(ASCII_AssetsMan), FORMAT_00 },
    { 0x04000404u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_FACTORY + 6), (uint16_t)(ASCII_Un), FORMAT_00 },
    { 0x04000405u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_FACTORY + 6), (uint16_t)(ASCII_Ib), FORMAT_00 },
    { 0x04000406u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_FACTORY + 6), (uint16_t)(ASCII_Imax), FORMAT_00 },
    { 0x04000407u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_FACTORY + 4), (uint16_t)(ASCII_AccuracyClass1), FORMAT_00 },
    { 0x04000409u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_FACTORY + 3), (uint16_t)(Meter_Const1), FORMAT_06 },
    { 0x0400040Bu, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_FACTORY + 10), (uint16_t)(ASCII_MeterType), FORMAT_00 },
    { 0x0400040Cu, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_FACTORY + 10), (uint16_t)(Produced_Date645), FORMAT_00 },
    { 0x0400040Du, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_FACTORY + 16), (uint16_t)(ASCII_ptl645_Version), FORMAT_00 },
    { 0x0400040Eu, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_FACTORY + 6), (uint16_t)(User_Number), FORMAT_00 },
    { 0x0400040Fu, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 11), (uint16_t)(0xFFFF), FORMAT_09 },
    { 0x04000501u, (uint32_t)(CommData_R + CommData_RAM + 2), (uint16_t)(0xFFFF), FORMAT_08 },
    { 0x04000502u, (uint32_t)(CommData_R + CommData_RAM + 2), (uint16_t)(0xFFFF), FORMAT_08 },
    { 0x04000503u, (uint32_t)(CommData_R + CommData_RAM + 2), (uint16_t)(0xFFFF), FORMAT_08 },
    { 0x04000504u, (uint32_t)(CommData_R + CommData_RAM + 2), (uint16_t)(0xFFFF), FORMAT_08 },
    { 0x04000507u, (uint32_t)(CommData_R + CommData_RAM + 2), (uint16_t)(0xFFFF), FORMAT_08 },
    { 0x040005FFu, (uint32_t)(CommData_R + CommData_RAM + 14), (uint16_t)(0xFFFF), FORMAT_08 },
    { 0x04000601u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(Measure_Mode), FORMAT_0C },
    { 0x04000701u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(0xFFFF), FORMAT_08 },
    { 0x04000703u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(0xFFFF), FORMAT_08 },
    { 0x04000705u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(0xFFFF), FORMAT_08 },
    { 0x04000801u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(Weekend), FORMAT_0C },
    { 0x04000802u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(WeekendFee), FORMAT_00 },
    { 0x04000901u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(LoadRec_Mode), FORMAT_00 },
    { 0x04000902u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(TimeFroze_Mode), FORMAT_00 },
    { 0x04000903u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(InsFroze_Mode), FORMAT_00 },
    { 0x04000904u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(AppointFroze_Mode), FORMAT_00 },
    { 0x04000905u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(HourFroze_Mode), FORMAT_00 },
    { 0x04000906u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(DayFroze_Mode), FORMAT_00 },
    { 0x04000A01u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 4), (uint16_t)(LoadRec_Time), FORMAT_00 },
    { 0x04000A02u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 2), (uint16_t)(LoadRec_Inv1), FORMAT_00 },
    { 0x04000A03u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 2), (uint16_t)(LoadRec_Inv2), FORMAT_00 },
    { 0x04000A04u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 2), (uint16_t)(LoadRec_Inv3), FORMAT_00 },
    { 0x04000A05u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 2), (uint16_t)(LoadRec_Inv4), FORMAT_00 },
    { 0x04000B01u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 2), (uint16_t)(Balance_Time), FORMAT_0A },
    { 0x04000B02u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 2), (uint16_t)(Balance_Time+1), FORMAT_0A },
    { 0x04000B03u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 2), (uint16_t)(Balance_Time+2), FORMAT_0A },
    { 0x04000C03u, (uint32_t)(CommData_W + CommData_E2PROM + CommData_SECONDLY + 4), (uint16_t)(Meter_02Password), FORMAT_00 },
    { 0x04000C05u, (uint32_t)(CommData_W + CommData_E2PROM + CommData_SECONDLY + 4), (uint16_t)(Meter_04Password), FORMAT_00 },
    { 0x04001101u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(MeterRunWord), FORMAT_0B },
    { 0x04001104u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 8), (uint16_t)(0xFFFF), FORMAT_08 },
    { 0x04001201u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 5), (uint16_t)(HourFroze_StartTime), FORMAT_00 },
    { 0x04001202u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(HourFroze_Inv), FORMAT_00 },
    { 0x04001203u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 2), (uint16_t)(DayFroze_Time), FORMAT_00 },
    { 0x04001401u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 2), (uint16_t)(Remote_RelayOffTime), FORMAT_06 },
    { 0x04001402u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 3), (uint16_t)(ImaxProtectValue), FORMAT_06 },
    { 0x04001403u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 2), (uint16_t)(ImaxProtectTime), FORMAT_06 },
    { 0x04001404u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(IrAuthenTime), FORMAT_06 },
    { 0x04001405u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(ReportRstTime), FORMAT_00 },
    { 0x04001501u, (uint32_t)(CommData_R + 12), (uint16_t)(0xFFFF), FORMAT_10 },
    { 0x04001503u, (uint32_t)(CommData_W + 12), (uint16_t)(0xFFFF), FORMAT_0F },
    { 0x04090801u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 2), (uint16_t)(0xFFFF), FORMAT_08 },
    { 0x04090802u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(0xFFFF), FORMAT_08 },
    { 0x04100901u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_SECONDLY + 1), (uint16_t)(0xFFFF), FORMAT_08 },
    { 0x04800001u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_FACTORY + 32), (uint16_t)(ASCII_SoftWareNo), FORMAT_00 },
    { 0x04800002u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_FACTORY + 32), (uint16_t)(ASCII_HardWareNo), FORMAT_00 },
    { 0x04800003u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_FACTORY + 32), (uint16_t)(ASCII_Factor), FORMAT_00 },
    { 0x04800004u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_FACTORY + 8), (uint16_t)(SoftWareNo_645), FORMAT_00 },
    { 0xA6000300u, (uint32_t)(CommData_WR + CommData_E2PROM_BP + CommData_FACTORY + 8), (uint16_t)(ADJ_Pgain0), FORMAT_00 },
    { 0xA6000301u, (uint32_t)(CommData_WR + CommData_E2PROM_BP + CommData_FACTORY + 8), (uint16_t)(ADJ_Pgain1), FORMAT_00 },
    { 0xA6000303u, (uint32_t)(CommData_WR + CommData_E2PROM_BP + CommData_FACTORY + 24), (uint16_t)(ADJ_K), FORMAT_00 },
    { 0xA6000305u, (uint32_t)(CommData_WR + CommData_E2PROM_BP + CommData_FACTORY + 4), (uint16_t)(ADJ_Other), FORMAT_00 },
    { 0xA6000306u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_FACTORY + 4), (uint16_t)(0xFFFF), FORMAT_00 },
    { 0xA6000307u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_FACTORY + 18), (uint16_t)(0xFFFF), FORMAT_00 },
    { 0xA6000309u, (uint32_t)(CommData_WR + CommData_E2PROM_BP + CommData_FACTORY + 8), (uint16_t)(Un_Cmp_Value), FORMAT_00 },
    { 0xA601100Fu, (uint32_t)(CommData_WR + CommData_RAM + 4), (uint16_t)(0xFFFF), FORMAT_08 },
    { 0xA6011054u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_FACTORY + 4), (uint16_t)(ResetCount), FORMAT_00 },
    { 0xA8000100u, (uint32_t)(CommData_WR + CommData_RAM + 1), (uint16_t)(0xFFFF), FORMAT_08 },
    { 0xA8000101u, (uint32_t)(CommData_WR + CommData_RAM + CommData_FACTORY + 1), (uint16_t)(0xFFFF), FORMAT_00 },
    { 0xA8000102u, (uint32_t)(CommData_W + CommData_RAM + CommData_FACTORY + 1), (uint16_t)(0xFFFF), FORMAT_00 },
    { 0xA8000103u, (uint32_t)(CommData_R + CommData_RAM + 6), (uint16_t)(0xFFFF), FORMAT_00 },
    { 0xA8000105u, (uint32_t)(CommData_W + CommData_FACTORY + 0), (uint16_t)(0xFFFF), FORMAT_00 },
    { 0xA8000200u, (uint32_t)(CommData_WR + CommData_E2PROM + CommData_FACTORY + 8), (uint16_t)(0xFFFF), FORMAT_00 },
    { 0xA8000202u, (uint32_t)(CommData_W + CommData_FACTORY+ 0), (uint16_t)(0xFFFF), FORMAT_00 },
    { 0xA8000203u, (uint32_t)(CommData_WR + CommData_E2PROM_BP + CommData_FACTORY + 8), (uint16_t)(ADJ_Pgain0), FORMAT_00 },
    { 0xA8000204u, (uint32_t)(CommData_WR + CommData_E2PROM_BP + CommData_FACTORY + 8), (uint16_t)(ADJ_Pgain1), FORMAT_00 },
    { 0xA8000208u, (uint32_t)(CommData_W + CommData_FACTORY + 52), (uint16_t)(0xFFFF), FORMAT_00 },
    { 0xA800020Au, (uint32_t)(CommData_WR + CommData_E2PROM_BP + CommData_FACTORY + 20), (uint16_t)(ADJ_K), FORMAT_00 },
    { 0xA800020Bu, (uint32_t)(CommData_W + CommData_FACTORY + 8), (uint16_t)(0xFFFF), FORMAT_00 },
    { 0xA800020Cu, (uint32_t)(CommData_WR + CommData_FACTORY + 5), (uint16_t)(0xFFFF), FORMAT_0E },
    { 0xA8001001u, 0u, (uint32_t)(CommData_R + CommData_RAM + 20), FORMAT_00 },
    { 0xA8F00002u, (uint32_t)(CommData_WR + CommData_E2PROM + 4), (uint16_t)(0xFFFF), FORMAT_08 },
    { 0xA8F00003u, (uint32_t)(CommData_WR + CommData_RAM + 2), (uint16_t)(0xFFFF), FORMAT_08 },
    { 0xA8F00051u, (uint32_t)(CommData_WR + 2), (uint16_t)(0xFFFF), FORMAT_08 },
    { 0xA8F00052u, (uint32_t)(CommData_WR + CommData_E2PROM + 1), (uint16_t)(0xFFFF), FORMAT_08 },
    { 0xA8F00053u, (uint32_t)(CommData_WR + 6), (uint16_t)(0xFFFF), FORMAT_00 },
    { 0xA8F00055u, (uint32_t)(CommData_WR + CommData_RAM + 2), (uint16_t)(0xFFFF), FORMAT_08 },
    { 0xA8F000FFu, (uint32_t)(CommData_WR + CommData_E2PROM + 0xFF), (uint16_t)(0xFFFF), FORMAT_00 },
    { 0xA8FFFFF0u, (uint32_t)(CommData_WR + CommData_FACTORY + 4), (uint16_t)(0xFFFF), FORMAT_00 },
    { 0xA8FFFFF1u, (uint32_t)(CommData_WR + CommData_FACTORY + 4), (uint16_t)(0xFFFF), FORMAT_00 },
};

#define ND_SG645_TABLE_COUNT (sizeof(k_sg645_table) / sizeof(k_sg645_table[0]))

/* Same contract as the retired DI switch: 1 when the DI is
 * writable/readable through the table, 0 otherwise. */
int nd_sg645_lookup(uint32_t di, uintptr_t *addr, uint16_t *format,
                    uint32_t *info)
{
    uint16_t low = 0;
    uint16_t high = (uint16_t)ND_SG645_TABLE_COUNT;
    uint32_t slot;

    if (di == 0xA8001001u) {
        *addr = (uintptr_t)(FirmWareVersion);
        *format = FORMAT_00;
        *info = (uint32_t)(CommData_R + CommData_RAM + 20);
        return 1;
    }
    while (low < high) {
        uint16_t mid = (uint16_t)((low + high) / 2);
        if (k_sg645_table[mid].di < di) {
            low = (uint16_t)(mid + 1);
        } else {
            high = mid;
        }
    }
    if (low >= ND_SG645_TABLE_COUNT || k_sg645_table[low].di != di) {
        return 0;
    }
    slot = low;
    *addr = (uintptr_t)k_sg645_table[slot].address;
    *format = k_sg645_table[slot].format;
    *info = k_sg645_table[slot].info;
    return 1;
}
