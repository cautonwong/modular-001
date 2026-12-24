/* Host check for the generated W6-06 compact parameter tables.
 *
 * The generated nd_*_param_check() has no firmware callers: it is a host-only
 * consistency guard over the compact rows, the default side table and the
 * init_direct ranges. The default-data symbols are defined by firmware-only
 * translation units, so this test provides one-byte stand-ins; the check only
 * proves those pointers are non-NULL.
 */
#include "unity.h"

#include <stddef.h>
#include <stdint.h>

#include "components/profiles/stategrid_single/object/param_generated/item/stategrid_parameter_item_param_table.h"
#include "components/profiles/stategrid_single/object/param_generated/item_1/stategrid_parameter_item_1_param_table.h"

const uint8_t init_ASCII_AccuracyClass1[1] = { 0u };
const uint8_t init_ASCII_Factor[1] = { 0u };
const uint8_t init_ASCII_Ib[1] = { 0u };
const uint8_t init_ASCII_Imax[1] = { 0u };
const uint8_t init_ASCII_Imin[1] = { 0u };
const uint8_t init_ASCII_Itr[1] = { 0u };
const uint8_t init_ASCII_MeterType[1] = { 0u };
const uint8_t init_ASCII_Un[1] = { 0u };
const uint8_t init_ASCII_ptl645_Version[1] = { 0u };
const uint8_t init_ActCombWrS_oad[1] = { 0u };
const uint8_t init_Alarm_Credit1[1] = { 0u };
const uint8_t init_Alarm_Credit2[1] = { 0u };
const uint8_t init_AuthTime_DL645[1] = { 0u };
const uint8_t init_AutoDisplayList[1] = { 0u };
const uint8_t init_Balance_Time[1] = { 0u };
const uint8_t init_BeforSet_SeasonT[1] = { 0u };
const uint8_t init_BillDayWrS_oad[1] = { 0u };
const uint8_t init_BillFreeze_depth[1] = { 0u };
const uint8_t init_BillFreeze_oad[1] = { 0u };
const uint8_t init_BillFreeze_period[1] = { 0u };
const uint8_t init_Blt_Alarm_Byte[1] = { 0u };
const uint8_t init_CoverOpenS_oad[1] = { 0u };
const uint8_t init_Date_SoftWare[1] = { 0u };
const uint8_t init_DayFreeze_depth[1] = { 0u };
const uint8_t init_DayFreeze_oad[1] = { 0u };
const uint8_t init_DayFreeze_period[1] = { 0u };
const uint8_t init_DayFroze_Time[1] = { 0u };
const uint8_t init_Day_Table00[1] = { 0u };
const uint8_t init_Event_ReportFlag_3[1] = { 0u };
const uint8_t init_Event_ReportMode_0[1] = { 0u };
const uint8_t init_Event_ReportMode_1[1] = { 0u };
const uint8_t init_Extend_Info[1] = { 0u };
const uint8_t init_Factory_No[1] = { 0u };
const uint8_t init_HoliDay_Table[1] = { 0u };
const uint8_t init_HourFreeze_depth[1] = { 0u };
const uint8_t init_HourFreeze_oad[1] = { 0u };
const uint8_t init_HourFreeze_period[1] = { 0u };
const uint8_t init_HourFroze_Inv[1] = { 0u };
const uint8_t init_HourFroze_Mode[1] = { 0u };
const uint8_t init_HourFroze_StartTime[1] = { 0u };
const uint8_t init_ImaxProtectTime[1] = { 0u };
const uint8_t init_ImaxProtectValue[1] = { 0u };
const uint8_t init_InstantFreeze_depth[1] = { 0u };
const uint8_t init_InstantFreeze_period[1] = { 0u };
const uint8_t init_IrAuthenTime[1] = { 0u };
const uint8_t init_KeyDisplayList[1] = { 0u };
const uint8_t init_LoadRec_Inv1[1] = { 0u };
const uint8_t init_LoadRec_Mode[1] = { 0u };
const uint8_t init_LoadRec_Time[1] = { 0u };
const uint8_t init_MeterRunWord[1] = { 0u };
const uint8_t init_MeterWrS_oad[1] = { 0u };
const uint8_t init_Meter_02Password[1] = { 0u };
const uint8_t init_Meter_04Password[1] = { 0u };
const uint8_t init_Meter_CT[1] = { 0u };
const uint8_t init_Meter_Const1[1] = { 0u };
const uint8_t init_Meter_Location1[1] = { 0u };
const uint8_t init_Meter_Location3[1] = { 0u };
const uint8_t init_Meter_Num[1] = { 0u };
const uint8_t init_Meter_Password[1] = { 0u };
const uint8_t init_MinuteFreeze_depth[1] = { 0u };
const uint8_t init_MinuteFreeze_oad[1] = { 0u };
const uint8_t init_MinuteFreeze_period[1] = { 0u };
const uint8_t init_MonthFreeze_depth[1] = { 0u };
const uint8_t init_MonthFreeze_oad[1] = { 0u };
const uint8_t init_OverCurrentAS_oad[1] = { 0u };
const uint8_t init_ParaInitFinish_Flag[1] = { 0u };
const uint8_t init_PowerOffS_oad[1] = { 0u };
const uint8_t init_Produced_Date[1] = { 0u };
const uint8_t init_Protocol_List[1] = { 0u };
const uint8_t init_Pulse_Width[1] = { 0u };
const uint8_t init_Report3320_empty[1] = { 0u };
const uint8_t init_ReportRstTime[1] = { 0u };
const uint8_t init_Report_channel[1] = { 0u };
const uint8_t init_SeasonDay_Para[1] = { 0u };
const uint8_t init_SeasonTabCutFreeze_depth[1] = { 0u };
const uint8_t init_SeasonTabWrS_oad[1] = { 0u };
const uint8_t init_SeasonTable_Changetime[1] = { 0u };
const uint8_t init_Season_Table0[1] = { 0u };
const uint8_t init_SecretKeyWrS_oad[1] = { 0u };
const uint8_t init_SecretKey_Num[1] = { 0u };
const uint8_t init_SecurityMode_EXData[1] = { 0u };
const uint8_t init_SoftWareNo[1] = { 0u };
const uint8_t init_SoftWareNo_645[1] = { 0u };
const uint8_t init_StepBillFreeze_oad[1] = { 0u };
const uint8_t init_StepCutFreeze_depth[1] = { 0u };
const uint8_t init_StepCutFreeze_oad[1] = { 0u };
const uint8_t init_SwitchErrS_oad[1] = { 0u };
const uint8_t init_TimeFroze_Mode[1] = { 0u };
const uint8_t init_User_Number[1] = { 0u };
const uint8_t init_WeekTabWrS_oad[1] = { 0u };
const uint8_t init_Weekend[1] = { 0u };
const uint8_t init_ZeroLineErrS_oad[1] = { 0u };
const uint8_t init_EC_SaveDiff_E[1] = { 0u };
const uint8_t init_zero_pool[1] = { 0u };

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_generated_parameter_tables_self_check(void)
{
    TEST_ASSERT_EQUAL_INT(0, nd_sg_parameter_param_check());
    TEST_ASSERT_EQUAL_INT(0, nd_sg_parameter_1_param_check());
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_generated_parameter_tables_self_check);
    return UNITY_END();
}
