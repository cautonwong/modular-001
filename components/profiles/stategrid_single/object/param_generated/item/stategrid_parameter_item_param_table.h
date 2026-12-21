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

/* Compact range table: first id, id count, bytes per id, prefix-sum address. */
static const nd_param_compact_t k_sg_parameter_param_rows[323] = {
    { 0x000Bu, 1u, 10u, 216u }, /* ids 0x000B..0x000B */
    { 0x000Du, 1u, 10u, 228u }, /* ids 0x000D..0x000D */
    { 0x000Fu, 1u, 10u, 240u }, /* ids 0x000F..0x000F */
    { 0x0011u, 1u, 10u, 252u }, /* ids 0x0011..0x0011 */
    { 0x0012u, 1u, 10u, 264u }, /* ids 0x0012..0x0012 */
    { 0x0013u, 1u, 10u, 276u }, /* ids 0x0013..0x0013 */
    { 0x0014u, 1u, 10u, 288u }, /* ids 0x0014..0x0014 */
    { 0x0015u, 1u, 10u, 300u }, /* ids 0x0015..0x0015 */
    { 0x0016u, 1u, 10u, 312u }, /* ids 0x0016..0x0016 */
    { 0x0017u, 1u, 10u, 324u }, /* ids 0x0017..0x0017 */
    { 0x0018u, 1u, 10u, 336u }, /* ids 0x0018..0x0018 */
    { 0x001Au, 1u, 10u, 348u }, /* ids 0x001A..0x001A */
    { 0x001Bu, 1u, 10u, 360u }, /* ids 0x001B..0x001B */
    { 0x001Cu, 1u, 10u, 372u }, /* ids 0x001C..0x001C */
    { 0x001Du, 1u, 10u, 384u }, /* ids 0x001D..0x001D */
    { 0x001Eu, 1u, 10u, 396u }, /* ids 0x001E..0x001E */
    { 0x001Fu, 1u, 10u, 408u }, /* ids 0x001F..0x001F */
    { 0x0020u, 1u, 10u, 420u }, /* ids 0x0020..0x0020 */
    { 0x0021u, 1u, 10u, 432u }, /* ids 0x0021..0x0021 */
    { 0x0022u, 1u, 10u, 444u }, /* ids 0x0022..0x0022 */
    { 0x0023u, 1u, 10u, 456u }, /* ids 0x0023..0x0023 */
    { 0x0024u, 1u, 10u, 468u }, /* ids 0x0024..0x0024 */
    { 0x0026u, 1u, 10u, 480u }, /* ids 0x0026..0x0026 */
    { 0x0028u, 1u, 10u, 492u }, /* ids 0x0028..0x0028 */
    { 0x002Au, 1u, 10u, 504u }, /* ids 0x002A..0x002A */
    { 0x002Cu, 1u, 10u, 516u }, /* ids 0x002C..0x002C */
    { 0x002Du, 1u, 10u, 528u }, /* ids 0x002D..0x002D */
    { 0x002Fu, 1u, 10u, 540u }, /* ids 0x002F..0x002F */
    { 0x00AAu, 1u, 10u, 0u }, /* ids 0x00AA..0x00AA */
    { 0x00ABu, 1u, 10u, 12u }, /* ids 0x00AB..0x00AB */
    { 0x00ACu, 1u, 10u, 24u }, /* ids 0x00AC..0x00AC */
    { 0x00ADu, 1u, 10u, 36u }, /* ids 0x00AD..0x00AD */
    { 0x00AEu, 1u, 10u, 48u }, /* ids 0x00AE..0x00AE */
    { 0x00AFu, 1u, 10u, 60u }, /* ids 0x00AF..0x00AF */
    { 0x00B0u, 1u, 10u, 72u }, /* ids 0x00B0..0x00B0 */
    { 0x00B1u, 1u, 10u, 84u }, /* ids 0x00B1..0x00B1 */
    { 0x00B2u, 1u, 10u, 96u }, /* ids 0x00B2..0x00B2 */
    { 0x00B3u, 1u, 10u, 108u }, /* ids 0x00B3..0x00B3 */
    { 0x00B4u, 1u, 10u, 120u }, /* ids 0x00B4..0x00B4 */
    { 0x00B5u, 1u, 10u, 132u }, /* ids 0x00B5..0x00B5 */
    { 0x00B7u, 1u, 10u, 144u }, /* ids 0x00B7..0x00B7 */
    { 0x00B8u, 1u, 10u, 156u }, /* ids 0x00B8..0x00B8 */
    { 0x00B9u, 1u, 10u, 168u }, /* ids 0x00B9..0x00B9 */
    { 0x00BAu, 1u, 10u, 180u }, /* ids 0x00BA..0x00BA */
    { 0x00BBu, 1u, 10u, 192u }, /* ids 0x00BB..0x00BB */
    { 0x00BCu, 1u, 10u, 204u }, /* ids 0x00BC..0x00BC */
    { 0x012Cu, 1u, 61u, 2253u }, /* ids 0x012C..0x012C */
    { 0x012Du, 1u, 61u, 2316u }, /* ids 0x012D..0x012D */
    { 0x012Eu, 1u, 61u, 2379u }, /* ids 0x012E..0x012E */
    { 0x012Fu, 1u, 61u, 2442u }, /* ids 0x012F..0x012F */
    { 0x0130u, 1u, 61u, 2505u }, /* ids 0x0130..0x0130 */
    { 0x0132u, 1u, 61u, 2568u }, /* ids 0x0132..0x0132 */
    { 0x0133u, 1u, 61u, 2631u }, /* ids 0x0133..0x0133 */
    { 0x0134u, 1u, 61u, 2694u }, /* ids 0x0134..0x0134 */
    { 0x0135u, 1u, 61u, 2757u }, /* ids 0x0135..0x0135 */
    { 0x0136u, 1u, 61u, 2820u }, /* ids 0x0136..0x0136 */
    { 0x0137u, 1u, 61u, 2883u }, /* ids 0x0137..0x0137 */
    { 0x0139u, 1u, 24u, 3387u }, /* ids 0x0139..0x0139 */
    { 0x013Au, 1u, 3u, 3413u }, /* ids 0x013A..0x013A */
    { 0x013Bu, 1u, 3u, 3418u }, /* ids 0x013B..0x013B */
    { 0x013Cu, 1u, 3u, 3423u }, /* ids 0x013C..0x013C */
    { 0x013Du, 1u, 3u, 3428u }, /* ids 0x013D..0x013D */
    { 0x013Fu, 1u, 3u, 3433u }, /* ids 0x013F..0x013F */
    { 0x0140u, 1u, 3u, 3438u }, /* ids 0x0140..0x0140 */
    { 0x0141u, 1u, 3u, 3443u }, /* ids 0x0141..0x0141 */
    { 0x0142u, 1u, 3u, 3448u }, /* ids 0x0142..0x0142 */
    { 0x0143u, 1u, 3u, 3453u }, /* ids 0x0143..0x0143 */
    { 0x0144u, 1u, 3u, 3458u }, /* ids 0x0144..0x0144 */
    { 0x0146u, 1u, 30u, 3463u }, /* ids 0x0146..0x0146 */
    { 0x0147u, 1u, 2u, 3495u }, /* ids 0x0147..0x0147 */
    { 0x0148u, 1u, 2u, 3499u }, /* ids 0x0148..0x0148 */
    { 0x0149u, 1u, 2u, 3503u }, /* ids 0x0149..0x0149 */
    { 0x014Au, 1u, 2u, 3507u }, /* ids 0x014A..0x014A */
    { 0x014Cu, 1u, 2u, 3511u }, /* ids 0x014C..0x014C */
    { 0x014Du, 1u, 2u, 3515u }, /* ids 0x014D..0x014D */
    { 0x014Eu, 1u, 2u, 3519u }, /* ids 0x014E..0x014E */
    { 0x014Fu, 1u, 2u, 3523u }, /* ids 0x014F..0x014F */
    { 0x0150u, 1u, 2u, 3527u }, /* ids 0x0150..0x0150 */
    { 0x0151u, 1u, 2u, 3531u }, /* ids 0x0151..0x0151 */
    { 0x0153u, 1u, 4u, 3279u }, /* ids 0x0153..0x0153 */
    { 0x0154u, 1u, 4u, 3285u }, /* ids 0x0154..0x0154 */
    { 0x0155u, 1u, 4u, 3291u }, /* ids 0x0155..0x0155 */
    { 0x0156u, 1u, 4u, 3297u }, /* ids 0x0156..0x0156 */
    { 0x0157u, 1u, 4u, 3303u }, /* ids 0x0157..0x0157 */
    { 0x0158u, 1u, 4u, 3309u }, /* ids 0x0158..0x0158 */
    { 0x0159u, 1u, 4u, 3315u }, /* ids 0x0159..0x0159 */
    { 0x015Au, 1u, 4u, 3321u }, /* ids 0x015A..0x015A */
    { 0x015Bu, 1u, 4u, 3327u }, /* ids 0x015B..0x015B */
    { 0x015Cu, 1u, 4u, 3333u }, /* ids 0x015C..0x015C */
    { 0x015Du, 1u, 4u, 3339u }, /* ids 0x015D..0x015D */
    { 0x015Eu, 1u, 4u, 3345u }, /* ids 0x015E..0x015E */
    { 0x0160u, 1u, 4u, 3351u }, /* ids 0x0160..0x0160 */
    { 0x0161u, 1u, 4u, 3357u }, /* ids 0x0161..0x0161 */
    { 0x0162u, 1u, 4u, 3363u }, /* ids 0x0162..0x0162 */
    { 0x0163u, 1u, 4u, 3369u }, /* ids 0x0163..0x0163 */
    { 0x0164u, 1u, 4u, 3375u }, /* ids 0x0164..0x0164 */
    { 0x0165u, 1u, 4u, 3381u }, /* ids 0x0165..0x0165 */
    { 0x0166u, 1u, 61u, 552u }, /* ids 0x0166..0x0166 */
    { 0x0167u, 1u, 61u, 615u }, /* ids 0x0167..0x0167 */
    { 0x0168u, 1u, 61u, 678u }, /* ids 0x0168..0x0168 */
    { 0x0169u, 1u, 61u, 741u }, /* ids 0x0169..0x0169 */
    { 0x016Au, 1u, 61u, 804u }, /* ids 0x016A..0x016A */
    { 0x016Bu, 1u, 61u, 867u }, /* ids 0x016B..0x016B */
    { 0x016Cu, 1u, 61u, 930u }, /* ids 0x016C..0x016C */
    { 0x016Du, 1u, 61u, 993u }, /* ids 0x016D..0x016D */
    { 0x016Eu, 1u, 61u, 1056u }, /* ids 0x016E..0x016E */
    { 0x016Fu, 1u, 61u, 1119u }, /* ids 0x016F..0x016F */
    { 0x0170u, 1u, 61u, 1182u }, /* ids 0x0170..0x0170 */
    { 0x0171u, 1u, 61u, 1245u }, /* ids 0x0171..0x0171 */
    { 0x0172u, 1u, 61u, 1308u }, /* ids 0x0172..0x0172 */
    { 0x0173u, 1u, 61u, 1371u }, /* ids 0x0173..0x0173 */
    { 0x0174u, 1u, 61u, 1434u }, /* ids 0x0174..0x0174 */
    { 0x0175u, 1u, 61u, 1497u }, /* ids 0x0175..0x0175 */
    { 0x0176u, 1u, 61u, 1560u }, /* ids 0x0176..0x0176 */
    { 0x0177u, 1u, 61u, 1623u }, /* ids 0x0177..0x0177 */
    { 0x0178u, 1u, 61u, 1686u }, /* ids 0x0178..0x0178 */
    { 0x0179u, 1u, 61u, 1749u }, /* ids 0x0179..0x0179 */
    { 0x017Au, 1u, 61u, 1812u }, /* ids 0x017A..0x017A */
    { 0x017Bu, 1u, 61u, 1875u }, /* ids 0x017B..0x017B */
    { 0x017Cu, 1u, 61u, 1938u }, /* ids 0x017C..0x017C */
    { 0x017Du, 1u, 61u, 2001u }, /* ids 0x017D..0x017D */
    { 0x017Eu, 1u, 61u, 2064u }, /* ids 0x017E..0x017E */
    { 0x017Fu, 1u, 61u, 2127u }, /* ids 0x017F..0x017F */
    { 0x0180u, 1u, 61u, 2190u }, /* ids 0x0180..0x0180 */
    { 0x0181u, 1u, 1u, 2946u }, /* ids 0x0181..0x0181 */
    { 0x0182u, 1u, 1u, 2949u }, /* ids 0x0182..0x0182 */
    { 0x0183u, 1u, 1u, 2952u }, /* ids 0x0183..0x0183 */
    { 0x0184u, 1u, 1u, 2955u }, /* ids 0x0184..0x0184 */
    { 0x0185u, 1u, 1u, 2958u }, /* ids 0x0185..0x0185 */
    { 0x0186u, 1u, 1u, 2961u }, /* ids 0x0186..0x0186 */
    { 0x0187u, 1u, 1u, 2964u }, /* ids 0x0187..0x0187 */
    { 0x0188u, 1u, 1u, 2967u }, /* ids 0x0188..0x0188 */
    { 0x0189u, 1u, 1u, 2970u }, /* ids 0x0189..0x0189 */
    { 0x018Au, 1u, 1u, 2973u }, /* ids 0x018A..0x018A */
    { 0x018Bu, 1u, 1u, 2976u }, /* ids 0x018B..0x018B */
    { 0x018Cu, 1u, 1u, 2979u }, /* ids 0x018C..0x018C */
    { 0x018Du, 1u, 1u, 2982u }, /* ids 0x018D..0x018D */
    { 0x018Eu, 1u, 1u, 2985u }, /* ids 0x018E..0x018E */
    { 0x018Fu, 1u, 1u, 2988u }, /* ids 0x018F..0x018F */
    { 0x0190u, 1u, 1u, 2991u }, /* ids 0x0190..0x0190 */
    { 0x0191u, 1u, 1u, 2994u }, /* ids 0x0191..0x0191 */
    { 0x0192u, 1u, 1u, 2997u }, /* ids 0x0192..0x0192 */
    { 0x0193u, 1u, 1u, 3000u }, /* ids 0x0193..0x0193 */
    { 0x0194u, 1u, 1u, 3003u }, /* ids 0x0194..0x0194 */
    { 0x0195u, 1u, 1u, 3006u }, /* ids 0x0195..0x0195 */
    { 0x0196u, 1u, 1u, 3009u }, /* ids 0x0196..0x0196 */
    { 0x0197u, 1u, 1u, 3012u }, /* ids 0x0197..0x0197 */
    { 0x0198u, 1u, 1u, 3015u }, /* ids 0x0198..0x0198 */
    { 0x0199u, 1u, 1u, 3018u }, /* ids 0x0199..0x0199 */
    { 0x019Au, 1u, 1u, 3021u }, /* ids 0x019A..0x019A */
    { 0x019Bu, 1u, 1u, 3024u }, /* ids 0x019B..0x019B */
    { 0x019Cu, 1u, 1u, 3027u }, /* ids 0x019C..0x019C */
    { 0x019Du, 1u, 1u, 3030u }, /* ids 0x019D..0x019D */
    { 0x019Eu, 1u, 1u, 3033u }, /* ids 0x019E..0x019E */
    { 0x019Fu, 1u, 1u, 3036u }, /* ids 0x019F..0x019F */
    { 0x01A0u, 1u, 1u, 3039u }, /* ids 0x01A0..0x01A0 */
    { 0x01A1u, 1u, 1u, 3042u }, /* ids 0x01A1..0x01A1 */
    { 0x01A2u, 1u, 1u, 3045u }, /* ids 0x01A2..0x01A2 */
    { 0x01A3u, 1u, 1u, 3048u }, /* ids 0x01A3..0x01A3 */
    { 0x01A4u, 1u, 1u, 3051u }, /* ids 0x01A4..0x01A4 */
    { 0x01A5u, 1u, 1u, 3054u }, /* ids 0x01A5..0x01A5 */
    { 0x01A6u, 1u, 1u, 3057u }, /* ids 0x01A6..0x01A6 */
    { 0x01A7u, 1u, 1u, 3060u }, /* ids 0x01A7..0x01A7 */
    { 0x01A8u, 1u, 1u, 3063u }, /* ids 0x01A8..0x01A8 */
    { 0x01A9u, 1u, 1u, 3066u }, /* ids 0x01A9..0x01A9 */
    { 0x01AAu, 1u, 1u, 3069u }, /* ids 0x01AA..0x01AA */
    { 0x01ABu, 1u, 1u, 3072u }, /* ids 0x01AB..0x01AB */
    { 0x01ACu, 1u, 1u, 3075u }, /* ids 0x01AC..0x01AC */
    { 0x01ADu, 1u, 1u, 3078u }, /* ids 0x01AD..0x01AD */
    { 0x01AEu, 1u, 1u, 3081u }, /* ids 0x01AE..0x01AE */
    { 0x01AFu, 1u, 1u, 3084u }, /* ids 0x01AF..0x01AF */
    { 0x01B0u, 1u, 1u, 3087u }, /* ids 0x01B0..0x01B0 */
    { 0x01B1u, 1u, 1u, 3090u }, /* ids 0x01B1..0x01B1 */
    { 0x01B2u, 1u, 1u, 3093u }, /* ids 0x01B2..0x01B2 */
    { 0x01B3u, 1u, 1u, 3096u }, /* ids 0x01B3..0x01B3 */
    { 0x01B4u, 1u, 1u, 3099u }, /* ids 0x01B4..0x01B4 */
    { 0x01B5u, 1u, 1u, 3102u }, /* ids 0x01B5..0x01B5 */
    { 0x01B6u, 1u, 1u, 3105u }, /* ids 0x01B6..0x01B6 */
    { 0x01B7u, 1u, 1u, 3108u }, /* ids 0x01B7..0x01B7 */
    { 0x01B8u, 1u, 4u, 3111u }, /* ids 0x01B8..0x01B8 */
    { 0x01B9u, 1u, 4u, 3117u }, /* ids 0x01B9..0x01B9 */
    { 0x01BAu, 1u, 4u, 3123u }, /* ids 0x01BA..0x01BA */
    { 0x01BBu, 1u, 4u, 3129u }, /* ids 0x01BB..0x01BB */
    { 0x01BCu, 1u, 4u, 3135u }, /* ids 0x01BC..0x01BC */
    { 0x01BDu, 1u, 4u, 3141u }, /* ids 0x01BD..0x01BD */
    { 0x01BEu, 1u, 4u, 3147u }, /* ids 0x01BE..0x01BE */
    { 0x01BFu, 1u, 4u, 3153u }, /* ids 0x01BF..0x01BF */
    { 0x01C0u, 1u, 4u, 3159u }, /* ids 0x01C0..0x01C0 */
    { 0x01C1u, 1u, 4u, 3165u }, /* ids 0x01C1..0x01C1 */
    { 0x01C2u, 1u, 4u, 3171u }, /* ids 0x01C2..0x01C2 */
    { 0x01C3u, 1u, 4u, 3177u }, /* ids 0x01C3..0x01C3 */
    { 0x01C4u, 1u, 4u, 3183u }, /* ids 0x01C4..0x01C4 */
    { 0x01C5u, 1u, 4u, 3189u }, /* ids 0x01C5..0x01C5 */
    { 0x01C6u, 1u, 4u, 3195u }, /* ids 0x01C6..0x01C6 */
    { 0x01C7u, 1u, 4u, 3201u }, /* ids 0x01C7..0x01C7 */
    { 0x01C8u, 1u, 4u, 3207u }, /* ids 0x01C8..0x01C8 */
    { 0x01C9u, 1u, 4u, 3213u }, /* ids 0x01C9..0x01C9 */
    { 0x01CAu, 1u, 4u, 3219u }, /* ids 0x01CA..0x01CA */
    { 0x01CBu, 1u, 4u, 3225u }, /* ids 0x01CB..0x01CB */
    { 0x01CCu, 1u, 4u, 3231u }, /* ids 0x01CC..0x01CC */
    { 0x01CDu, 1u, 4u, 3237u }, /* ids 0x01CD..0x01CD */
    { 0x01CEu, 1u, 4u, 3243u }, /* ids 0x01CE..0x01CE */
    { 0x01CFu, 1u, 4u, 3249u }, /* ids 0x01CF..0x01CF */
    { 0x01D0u, 1u, 4u, 3255u }, /* ids 0x01D0..0x01D0 */
    { 0x01D1u, 1u, 4u, 3261u }, /* ids 0x01D1..0x01D1 */
    { 0x01D2u, 1u, 4u, 3267u }, /* ids 0x01D2..0x01D2 */
    { 0x01D3u, 1u, 4u, 3273u }, /* ids 0x01D3..0x01D3 */
    { 0x02BCu, 100u, 2u, 5237u }, /* ids 0x02BC..0x031F */
    { 0x0320u, 100u, 2u, 5439u }, /* ids 0x0320..0x0383 */
    { 0x0386u, 1u, 6u, 5641u }, /* ids 0x0386..0x0386 */
    { 0x0387u, 1u, 1u, 5649u }, /* ids 0x0387..0x0387 */
    { 0x0388u, 1u, 7u, 5652u }, /* ids 0x0388..0x0388 */
    { 0x0389u, 1u, 7u, 5661u }, /* ids 0x0389..0x0389 */
    { 0x038Au, 1u, 7u, 7006u }, /* ids 0x038A..0x038A */
    { 0x038Bu, 1u, 7u, 7015u }, /* ids 0x038B..0x038B */
    { 0x038Cu, 1u, 4u, 7024u }, /* ids 0x038C..0x038C */
    { 0x038Du, 1u, 4u, 7030u }, /* ids 0x038D..0x038D */
    { 0x0394u, 5u, 1u, 5670u }, /* ids 0x0394..0x0398 */
    { 0x0399u, 1u, 1u, 5677u }, /* ids 0x0399..0x0399 */
    { 0x039Au, 1u, 1u, 5802u }, /* ids 0x039A..0x039A */
    { 0x039Bu, 1u, 1u, 5805u }, /* ids 0x039B..0x039B */
    { 0x039Cu, 14u, 3u, 5808u }, /* ids 0x039C..0x03A9 */
    { 0x03AAu, 14u, 3u, 5852u }, /* ids 0x03AA..0x03B7 */
    { 0x03B8u, 8u, 42u, 5896u }, /* ids 0x03B8..0x03BF */
    { 0x03C0u, 8u, 42u, 6234u }, /* ids 0x03C0..0x03C7 */
    { 0x03C8u, 1u, 4u, 6572u }, /* ids 0x03C8..0x03C8 */
    { 0x03C9u, 1u, 4u, 6578u }, /* ids 0x03C9..0x03C9 */
    { 0x03CAu, 1u, 1u, 6584u }, /* ids 0x03CA..0x03CA */
    { 0x03CBu, 1u, 32u, 6587u }, /* ids 0x03CB..0x03CB */
    { 0x03CCu, 1u, 6u, 6621u }, /* ids 0x03CC..0x03CC */
    { 0x03CDu, 1u, 6u, 6629u }, /* ids 0x03CD..0x03CD */
    { 0x03CEu, 1u, 6u, 6637u }, /* ids 0x03CE..0x03CE */
    { 0x03CFu, 1u, 6u, 6645u }, /* ids 0x03CF..0x03CF */
    { 0x03D0u, 1u, 6u, 6653u }, /* ids 0x03D0..0x03D0 */
    { 0x03D1u, 1u, 4u, 6661u }, /* ids 0x03D1..0x03D1 */
    { 0x03D2u, 1u, 4u, 6667u }, /* ids 0x03D2..0x03D2 */
    { 0x03D3u, 1u, 32u, 6673u }, /* ids 0x03D3..0x03D3 */
    { 0x03D4u, 1u, 1u, 6707u }, /* ids 0x03D4..0x03D4 */
    { 0x03D5u, 1u, 16u, 6710u }, /* ids 0x03D5..0x03D5 */
    { 0x03D7u, 3u, 2u, 6728u }, /* ids 0x03D7..0x03D9 */
    { 0x03DAu, 1u, 8u, 6736u }, /* ids 0x03DA..0x03DA */
    { 0x03DBu, 1u, 10u, 6746u }, /* ids 0x03DB..0x03DB */
    { 0x03DCu, 1u, 10u, 6758u }, /* ids 0x03DC..0x03DC */
    { 0x03DDu, 1u, 5u, 6770u }, /* ids 0x03DD..0x03DD */
    { 0x03DEu, 1u, 32u, 6777u }, /* ids 0x03DE..0x03DE */
    { 0x03DFu, 1u, 4u, 6811u }, /* ids 0x03DF..0x03DF */
    { 0x03E0u, 1u, 4u, 6817u }, /* ids 0x03E0..0x03E0 */
    { 0x03E1u, 1u, 6u, 6823u }, /* ids 0x03E1..0x03E1 */
    { 0x03E2u, 1u, 4u, 6831u }, /* ids 0x03E2..0x03E2 */
    { 0x03E3u, 1u, 6u, 6837u }, /* ids 0x03E3..0x03E3 */
    { 0x03E4u, 1u, 8u, 6845u }, /* ids 0x03E4..0x03E4 */
    { 0x03E5u, 1u, 10u, 6855u }, /* ids 0x03E5..0x03E5 */
    { 0x03E6u, 1u, 1u, 6867u }, /* ids 0x03E6..0x03E6 */
    { 0x03E7u, 1u, 76u, 6870u }, /* ids 0x03E7..0x03E7 */
    { 0x03E8u, 1u, 1u, 6948u }, /* ids 0x03E8..0x03E8 */
    { 0x03E9u, 1u, 1u, 6951u }, /* ids 0x03E9..0x03E9 */
    { 0x03EAu, 1u, 1u, 6954u }, /* ids 0x03EA..0x03EA */
    { 0x03EBu, 1u, 13u, 6957u }, /* ids 0x03EB..0x03EB */
    { 0x03ECu, 1u, 4u, 6972u }, /* ids 0x03EC..0x03EC */
    { 0x03EDu, 1u, 2u, 6978u }, /* ids 0x03ED..0x03ED */
    { 0x03EEu, 1u, 4u, 6982u }, /* ids 0x03EE..0x03EE */
    { 0x03EFu, 1u, 1u, 6988u }, /* ids 0x03EF..0x03EF */
    { 0x03F0u, 20u, 6u, 5680u }, /* ids 0x03F0..0x0403 */
    { 0x0407u, 1u, 1u, 6997u }, /* ids 0x0407..0x0407 */
    { 0x0408u, 1u, 4u, 7000u }, /* ids 0x0408..0x0408 */
    { 0x0409u, 1u, 5u, 7036u }, /* ids 0x0409..0x0409 */
    { 0x040Au, 1u, 1u, 7043u }, /* ids 0x040A..0x040A */
    { 0x040Bu, 1u, 2u, 7046u }, /* ids 0x040B..0x040B */
    { 0x040Cu, 1u, 2u, 7050u }, /* ids 0x040C..0x040C */
    { 0x040Du, 1u, 1u, 7054u }, /* ids 0x040D..0x040D */
    { 0x040Eu, 1u, 1u, 7057u }, /* ids 0x040E..0x040E */
    { 0x040Fu, 1u, 16u, 7060u }, /* ids 0x040F..0x040F */
    { 0x0410u, 1u, 32u, 7112u }, /* ids 0x0410..0x0410 */
    { 0x0411u, 1u, 32u, 7078u }, /* ids 0x0411..0x0411 */
    { 0x0412u, 1u, 32u, 7146u }, /* ids 0x0412..0x0412 */
    { 0x0413u, 1u, 8u, 7180u }, /* ids 0x0413..0x0413 */
    { 0x0414u, 1u, 1u, 7190u }, /* ids 0x0414..0x0414 */
    { 0x0415u, 1u, 1u, 7193u }, /* ids 0x0415..0x0415 */
    { 0x0416u, 1u, 1u, 7196u }, /* ids 0x0416..0x0416 */
    { 0x0417u, 1u, 1u, 7199u }, /* ids 0x0417..0x0417 */
    { 0x0418u, 1u, 1u, 7202u }, /* ids 0x0418..0x0418 */
    { 0x0419u, 1u, 1u, 7205u }, /* ids 0x0419..0x0419 */
    { 0x041Au, 1u, 4u, 7208u }, /* ids 0x041A..0x041A */
    { 0x041Bu, 1u, 2u, 7214u }, /* ids 0x041B..0x041B */
    { 0x041Cu, 1u, 2u, 7218u }, /* ids 0x041C..0x041C */
    { 0x041Du, 1u, 2u, 7222u }, /* ids 0x041D..0x041D */
    { 0x041Eu, 1u, 2u, 7226u }, /* ids 0x041E..0x041E */
    { 0x0424u, 1u, 4u, 7230u }, /* ids 0x0424..0x0424 */
    { 0x0425u, 1u, 4u, 7236u }, /* ids 0x0425..0x0425 */
    { 0x0426u, 1u, 10u, 7410u }, /* ids 0x0426..0x0426 */
    { 0x0578u, 1u, 18u, 5111u }, /* ids 0x0578..0x0578 */
    { 0x0579u, 1u, 1u, 5131u }, /* ids 0x0579..0x0579 */
    { 0x057Au, 1u, 101u, 5134u }, /* ids 0x057A..0x057A */
    { 0x05DCu, 1u, 7u, 3535u }, /* ids 0x05DC..0x05DC */
    { 0x05DDu, 1u, 10u, 3544u }, /* ids 0x05DD..0x05DD */
    { 0x05DEu, 1u, 7u, 3556u }, /* ids 0x05DE..0x05DE */
    { 0x05DFu, 1u, 7u, 3565u }, /* ids 0x05DF..0x05DF */
    { 0x05E0u, 1u, 52u, 3574u }, /* ids 0x05E0..0x05E0 */
    { 0x05E1u, 1u, 114u, 3628u }, /* ids 0x05E1..0x05E1 */
    { 0x05E2u, 1u, 5u, 3744u }, /* ids 0x05E2..0x05E2 */
    { 0x05E3u, 1u, 114u, 3751u }, /* ids 0x05E3..0x05E3 */
    { 0x05E4u, 1u, 2u, 3867u }, /* ids 0x05E4..0x05E4 */
    { 0x05E5u, 1u, 5u, 3871u }, /* ids 0x05E5..0x05E5 */
    { 0x05E6u, 1u, 10u, 3878u }, /* ids 0x05E6..0x05E6 */
    { 0x05E7u, 1u, 20u, 3890u }, /* ids 0x05E7..0x05E7 */
    { 0x05E8u, 1u, 3u, 3912u }, /* ids 0x05E8..0x05E8 */
    { 0x05E9u, 1u, 6u, 3917u }, /* ids 0x05E9..0x05E9 */
    { 0x05EAu, 1u, 6u, 3925u }, /* ids 0x05EA..0x05EA */
    { 0x05EBu, 1u, 3u, 3933u }, /* ids 0x05EB..0x05EB */
    { 0x05ECu, 1u, 18u, 3938u }, /* ids 0x05EC..0x05EC */
    { 0x05EDu, 1u, 4u, 3958u }, /* ids 0x05ED..0x05ED */
    { 0x05EEu, 1u, 4u, 6991u }, /* ids 0x05EE..0x05EE */
    { 0x05EFu, 1u, 4u, 3964u }, /* ids 0x05EF..0x05EF */
    { 0x05F1u, 1u, 161u, 3970u }, /* ids 0x05F1..0x05F1 */
    { 0x05F2u, 1u, 241u, 4133u }, /* ids 0x05F2..0x05F2 */
    { 0x05F3u, 1u, 241u, 4376u }, /* ids 0x05F3..0x05F3 */
    { 0x05F4u, 1u, 241u, 4619u }, /* ids 0x05F4..0x05F4 */
    { 0x05F5u, 1u, 241u, 4862u }, /* ids 0x05F5..0x05F5 */
    { 0x05F6u, 1u, 4u, 5105u }, /* ids 0x05F6..0x05F6 */
    { 0x05F7u, 1u, 2u, 7296u }, /* ids 0x05F7..0x05F7 */
    { 0x05F8u, 1u, 108u, 7300u }, /* ids 0x05F8..0x05F8 */
    { 0x05F9u, 1u, 52u, 7242u }, /* ids 0x05F9..0x05F9 */
    { 0x07CFu, 1u, 4u, 7422u }, /* ids 0x07CF..0x07CF */
};

_Static_assert(sizeof(k_sg_parameter_param_rows) / sizeof(k_sg_parameter_param_rows[0]) == ND_SG_PARAMETER_PARAM_RANGE_COUNT, "compact parameter row count drift");

/* Default-data side table: a row index into the compact table plus
 * the init symbol. First id and size come from that row.
 */
static const nd_param_compact_default_t k_sg_parameter_param_defaults[207] = {
    { 46u, init_MinuteFreeze_oad },
    { 47u, init_HourFreeze_oad },
    { 48u, init_DayFreeze_oad },
    { 49u, init_BillFreeze_oad },
    { 50u, init_MonthFreeze_oad },
    { 51u, init_DayFreeze_oad },
    { 52u, init_DayFreeze_oad },
    { 53u, init_DayFreeze_oad },
    { 54u, init_StepCutFreeze_oad },
    { 55u, init_StepBillFreeze_oad },
    { 56u, init_DayFreeze_oad },
    { 57u, init_MinuteFreeze_period },
    { 58u, init_HourFreeze_period },
    { 59u, init_DayFreeze_period },
    { 60u, init_BillFreeze_period },
    { 61u, init_DayFreeze_period },
    { 62u, init_DayFreeze_period },
    { 63u, init_DayFreeze_period },
    { 64u, init_DayFreeze_period },
    { 65u, init_DayFreeze_period },
    { 66u, init_DayFreeze_period },
    { 67u, init_InstantFreeze_period },
    { 68u, init_MinuteFreeze_depth },
    { 69u, init_HourFreeze_depth },
    { 70u, init_DayFreeze_depth },
    { 71u, init_BillFreeze_depth },
    { 72u, init_MonthFreeze_depth },
    { 73u, init_SeasonTabCutFreeze_depth },
    { 74u, init_SeasonTabCutFreeze_depth },
    { 75u, init_SeasonTabCutFreeze_depth },
    { 76u, init_StepCutFreeze_depth },
    { 77u, init_SeasonTabCutFreeze_depth },
    { 78u, init_InstantFreeze_depth },
    { 97u, init_OverCurrentAS_oad },
    { 98u, init_PowerOffS_oad },
    { 99u, init_MeterWrS_oad },
    { 100u, init_PowerOffS_oad },
    { 101u, init_MeterWrS_oad },
    { 102u, init_PowerOffS_oad },
    { 103u, init_MeterWrS_oad },
    { 104u, init_SeasonTabWrS_oad },
    { 105u, init_WeekTabWrS_oad },
    { 106u, init_BillDayWrS_oad },
    { 107u, init_CoverOpenS_oad },
    { 108u, init_PowerOffS_oad },
    { 109u, init_PowerOffS_oad },
    { 110u, init_MeterWrS_oad },
    { 111u, init_ActCombWrS_oad },
    { 112u, init_MeterWrS_oad },
    { 113u, init_MeterWrS_oad },
    { 114u, init_SecretKeyWrS_oad },
    { 115u, init_MeterWrS_oad },
    { 116u, init_MeterWrS_oad },
    { 117u, init_MeterWrS_oad },
    { 118u, init_SwitchErrS_oad },
    { 119u, init_PowerOffS_oad },
    { 120u, init_CoverOpenS_oad },
    { 121u, init_PowerOffS_oad },
    { 122u, init_PowerOffS_oad },
    { 123u, init_ZeroLineErrS_oad },
    { 124u, init_Event_ReportMode_1 },
    { 125u, init_Event_ReportFlag_3 },
    { 126u, init_Event_ReportMode_0 },
    { 127u, init_Event_ReportMode_0 },
    { 128u, init_Event_ReportMode_0 },
    { 129u, init_Event_ReportMode_0 },
    { 130u, init_Event_ReportMode_0 },
    { 131u, init_Event_ReportMode_0 },
    { 132u, init_Event_ReportMode_0 },
    { 133u, init_Event_ReportMode_0 },
    { 134u, init_Event_ReportMode_1 },
    { 135u, init_Event_ReportMode_0 },
    { 136u, init_Event_ReportMode_0 },
    { 137u, init_Event_ReportMode_0 },
    { 138u, init_Event_ReportMode_0 },
    { 139u, init_Event_ReportMode_0 },
    { 140u, init_Event_ReportMode_0 },
    { 141u, init_Event_ReportMode_0 },
    { 142u, init_Event_ReportMode_0 },
    { 143u, init_Event_ReportMode_0 },
    { 144u, init_Event_ReportMode_0 },
    { 145u, init_Event_ReportMode_0 },
    { 146u, init_Event_ReportMode_0 },
    { 147u, init_Event_ReportMode_1 },
    { 148u, init_Event_ReportMode_0 },
    { 149u, init_Event_ReportMode_0 },
    { 150u, init_Event_ReportMode_0 },
    { 151u, init_Event_ReportMode_0 },
    { 152u, init_Event_ReportMode_0 },
    { 153u, init_Event_ReportMode_1 },
    { 154u, init_Event_ReportMode_1 },
    { 155u, init_Event_ReportMode_1 },
    { 156u, init_Event_ReportMode_1 },
    { 157u, init_Event_ReportMode_1 },
    { 158u, init_Event_ReportMode_1 },
    { 159u, init_Event_ReportMode_1 },
    { 160u, init_Event_ReportMode_1 },
    { 161u, init_Event_ReportMode_0 },
    { 162u, init_Event_ReportMode_1 },
    { 163u, init_Event_ReportMode_1 },
    { 164u, init_Event_ReportMode_1 },
    { 165u, init_Event_ReportMode_1 },
    { 166u, init_Event_ReportMode_1 },
    { 167u, init_Event_ReportMode_1 },
    { 168u, init_Event_ReportMode_1 },
    { 169u, init_Event_ReportMode_1 },
    { 170u, init_Event_ReportMode_1 },
    { 171u, init_Event_ReportMode_1 },
    { 172u, init_Event_ReportMode_1 },
    { 173u, init_Event_ReportMode_1 },
    { 174u, init_Event_ReportMode_0 },
    { 175u, init_Event_ReportMode_1 },
    { 176u, init_Event_ReportMode_1 },
    { 177u, init_Event_ReportMode_1 },
    { 178u, init_Event_ReportMode_1 },
    { 207u, init_AutoDisplayList },
    { 208u, init_KeyDisplayList },
    { 209u, init_User_Number },
    { 210u, init_Meter_Num },
    { 211u, init_SeasonTable_Changetime },
    { 212u, init_SeasonTable_Changetime },
    { 213u, init_SeasonTable_Changetime },
    { 214u, init_SeasonTable_Changetime },
    { 215u, init_Alarm_Credit1 },
    { 216u, init_Alarm_Credit2 },
    { 217u, init_SeasonDay_Para },
    { 218u, init_SecretKey_Num },
    { 219u, init_Weekend },
    { 220u, init_Meter_Num },
    { 221u, init_Season_Table0 },
    { 222u, init_Season_Table0 },
    { 223u, init_Day_Table00 },
    { 224u, init_Day_Table00 },
    { 225u, init_Meter_CT },
    { 226u, init_Meter_CT },
    { 227u, init_Pulse_Width },
    { 228u, init_ASCII_Factor },
    { 229u, init_ASCII_Un },
    { 230u, init_ASCII_Imin },
    { 231u, init_ASCII_Itr },
    { 232u, init_ASCII_Ib },
    { 233u, init_ASCII_Imax },
    { 234u, init_ASCII_AccuracyClass1 },
    { 235u, init_Meter_Const1 },
    { 236u, init_ASCII_MeterType },
    { 237u, init_MeterRunWord },
    { 238u, init_SoftWareNo },
    { 239u, init_Balance_Time },
    { 240u, init_Meter_Password },
    { 241u, init_Meter_Location1 },
    { 242u, init_Meter_Location1 },
    { 243u, init_Meter_Location3 },
    { 244u, init_ASCII_MeterType },
    { 245u, init_Factory_No },
    { 246u, init_Factory_No },
    { 247u, init_Date_SoftWare },
    { 248u, init_Factory_No },
    { 249u, init_Date_SoftWare },
    { 250u, init_Extend_Info },
    { 251u, init_Produced_Date },
    { 252u, init_MeterRunWord },
    { 253u, init_Protocol_List },
    { 254u, init_MeterRunWord },
    { 255u, init_Meter_Num },
    { 256u, init_Meter_Num },
    { 257u, init_Report_channel },
    { 258u, init_ImaxProtectValue },
    { 259u, init_ImaxProtectTime },
    { 260u, init_IrAuthenTime },
    { 262u, init_HoliDay_Table },
    { 263u, init_MeterRunWord },
    { 264u, init_Blt_Alarm_Byte },
    { 265u, init_HourFroze_StartTime },
    { 266u, init_HourFroze_Inv },
    { 267u, init_DayFroze_Time },
    { 268u, init_DayFroze_Time },
    { 269u, init_ReportRstTime },
    { 270u, init_MeterRunWord },
    { 271u, init_ASCII_ptl645_Version },
    { 272u, init_ASCII_Factor },
    { 273u, init_ASCII_Factor },
    { 274u, init_ASCII_Factor },
    { 275u, init_SoftWareNo_645 },
    { 276u, init_LoadRec_Mode },
    { 277u, init_TimeFroze_Mode },
    { 278u, init_TimeFroze_Mode },
    { 279u, init_TimeFroze_Mode },
    { 280u, init_HourFroze_Mode },
    { 281u, init_TimeFroze_Mode },
    { 282u, init_LoadRec_Time },
    { 283u, init_LoadRec_Inv1 },
    { 284u, init_LoadRec_Inv1 },
    { 285u, init_LoadRec_Inv1 },
    { 286u, init_LoadRec_Inv1 },
    { 287u, init_Meter_02Password },
    { 288u, init_Meter_04Password },
    { 289u, init_Produced_Date },
    { 291u, init_Event_ReportMode_1 },
    { 292u, init_SecurityMode_EXData },
    { 298u, init_BeforSet_SeasonT },
    { 313u, init_Report3320_empty },
    { 314u, init_Report3320_empty },
    { 315u, init_Report3320_empty },
    { 316u, init_Report3320_empty },
    { 317u, init_Report3320_empty },
    { 319u, init_AuthTime_DL645 },
    { 322u, init_ParaInitFinish_Flag },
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
        uint32_t first = (uint32_t)k_sg_parameter_param_rows[mid].first_id;
        if ((uint32_t)id < first) {
            hi = mid;
        } else if ((uint32_t)id >= first + (uint32_t)k_sg_parameter_param_rows[mid].count) {
            lo = mid + 1u;
        } else {
            return (int)mid;
        }
    }
    return -1;
}

static inline const nd_param_compact_t *nd_sg_parameter_param_range(uint16_t id) {
    int idx = nd_sg_parameter_param_find(id);
    return (idx >= 0) ? &k_sg_parameter_param_rows[(size_t)idx] : NULL;
}

static inline int nd_sg_parameter_param_lookup(uint16_t id, nd_param_info_t *out) {
    const nd_param_compact_t *row = nd_sg_parameter_param_range(id);
    if (out != NULL) {
        out->return_code = -1;
        out->addr = 0u;
        out->size = 0u;
        out->offset = 0u;
    }
    if (row == NULL) {
        return -1;
    }
    if (out != NULL) {
        out->return_code = 1;
        out->addr = (uint32_t)row->addr;
        out->size = (uint32_t)row->count * row->len + 2u;
        out->offset = (uint32_t)(id - row->first_id) * row->len;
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
        const nd_param_compact_t *row = &k_sg_parameter_param_rows[i];
        uint32_t row_bytes;
        if (row->count == 0u || row->len == 0u) {
            return -1;
        }
        row_bytes = (uint32_t)row->count * (uint32_t)row->len + 2u;
        if ((uint32_t)row->first_id + (uint32_t)row->count > 65536u) {
            return -1;
        }
        if ((uint32_t)row->addr + row_bytes > ND_SG_PARAMETER_PARAM_BLOCK_BYTES) {
            return -1;
        }
        if (i > 0u) {
            const nd_param_compact_t *prev = &k_sg_parameter_param_rows[i - 1u];
            uint32_t prev_end = (uint32_t)prev->first_id + (uint32_t)prev->count;
            if (prev_end > (uint32_t)row->first_id) {
                return -1;
            }
        }
        for (j = 0u; j < i; ++j) {
            uint32_t other = (uint32_t)k_sg_parameter_param_rows[j].addr;
            uint32_t other_end = other + (uint32_t)k_sg_parameter_param_rows[j].count * (uint32_t)k_sg_parameter_param_rows[j].len + 2u;
            if (other < (uint32_t)row->addr + row_bytes && (uint32_t)row->addr < other_end) {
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
    for (i = 0u; i < ND_SG_PARAMETER_PARAM_DEFAULT_COUNT; ++i) {
        uint16_t row = k_sg_parameter_param_defaults[i].row;
        if (row >= ND_SG_PARAMETER_PARAM_RANGE_COUNT) {
            return -1;
        }
        if (k_sg_parameter_param_defaults[i].data == NULL) {
            return -1;
        }
        if (i > 0u && k_sg_parameter_param_rows[k_sg_parameter_param_defaults[i - 1u].row].first_id >= k_sg_parameter_param_rows[row].first_id) {
            return -1;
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
