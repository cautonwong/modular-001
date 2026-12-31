#ifndef ND_TARGET_STATEGRID_LEGACY_CONTROL_BLOCK_H
#define ND_TARGET_STATEGRID_LEGACY_CONTROL_BLOCK_H

#include <stdint.h>
#include <time.h>

#include "components/profiles/stategrid_single/include/port.h"

struct energy_ctx_t
{
    uint32_t pa;
};

#pragma pack(push, 8)
struct mbase_control_block_t
{
    //运行期更改 && 掉电不保存 && 上电不需要IO请求的区域 && 初始化时直接清零
    //Hot Thumb-1 layout: u8 in [0..31], u16 in [32..62], u32 in [64..124]
    dyn_cache_start     //------------------------------------------------------
    /* Hot uint8_t fields (offsets 1..31 -> 2-byte Thumb-1 ldrb/strb [rM, #imm5]) */
    uint8_t Fee;
    uint8_t Key;
    uint8_t AutoPtr;
    uint8_t baud_chg;
    uint8_t KeyPtr;
    uint8_t Baut_plc_neg;
    uint8_t MulPortMode;
    uint8_t commdisp_ir485;
    uint8_t commdisp_plc;
    uint8_t mac_suspend_state;
    uint8_t AuthOn;
    uint8_t esam_power_status;
    uint8_t esam_power_close_dly;
    uint8_t poweron_active_report_dly;
    uint8_t report_piid;
    uint8_t flag_event_clear;
    uint8_t report_stat_already_read645;
    uint8_t disp_borrow;
    uint8_t under_un68;
    uint8_t auxiliary_power;
    uint8_t DayTableNo;
    uint8_t TOUNo;
    uint8_t STEPNo;
    uint8_t StepSeason;
    uint8_t StepNum;
    uint8_t TouBefNo;
    uint8_t PortTouCut;
    uint8_t p_pluse;
    uint8_t n_pluse;
    uint8_t power_dir;
    uint8_t power_qn;

    /* Hot uint16_t fields (offsets 32..62 -> 2-byte Thumb-1 ldrh/strh [rM, #imm5*2]) */
    uint16_t Page_ID;
    uint16_t AutoInv;
    uint16_t BackLightTmr;
    uint16_t Prot_time;
    uint16_t KeyInv;
    uint16_t plc_baut_tick;
    uint16_t lcd_checkdis_all_keep_sec;
    uint16_t metertype;
    uint16_t EC_SaveDiff;
    uint8_t meter_start_cnt;
    uint8_t avg_cal_start_flag;
    uint8_t lcd_poweron_all_dis_time_tick;
    uint8_t relay_true_sta;
    uint8_t power_abnormal_tick;
    uint8_t power_abnormal_tick1;
    uint8_t esam_chip_abnormal;
    uint8_t MeterWr_SetTime_flag;
    uint8_t first_MbillDay_flag;
    uint8_t frz_replenish_end;
    uint8_t RtcBat_UnderV_state;
    uint8_t no_filt;
    uint8_t current_connect_channel[2];

    /* Hot uint32_t / int32_t fields (offsets 64..124 -> 2-byte Thumb-1 ldr/str [rM, #imm5*4]) */
    uint32_t infrared_auth_timeout;
    uint32_t auth_timeout_645;
    uint32_t term_auth_timeout;
    int32_t current_l;
    uint32_t I_Prot;
    uint32_t voltage_ac;
    int32_t active_power;
    int32_t current_n;
    int32_t temperature;
    uint32_t voltage_battery;
    uint32_t Price;
    uint32_t TOUPrice;
    uint32_t STEPPrice;
    uint32_t volt_60;
    uint32_t report_2015state_cache;

    uint32_t _cache_align_pad;
    uint8_t _cache_align_b[3];
    dyn_cache_end  //------------------------------------------------------

    //上电需要发起IO请求的参数区  运行期不更改   //带备份校验
    static_start            //------------------------------------------------------
    uint8_t tsa[6];         //表地址
    uint8_t meterNo[6];     //表号

    uint32_t meter_const;
    uint8_t  active_energy_cal_word;

    uint8_t lcd_poweron_all_dis_time;
    uint16_t backlight_key_time;
    uint16_t lcd_checkdis_keep_sec;
    uint16_t lcd_nopower_key_keep_sec;
    uint8_t energy_point;
    uint8_t power_point;
    uint8_t lcd_12_mean;

    uint16_t lcd_keydis_keep_sec;
    uint8_t lcd_autodis_list_num;
    uint8_t lcd_autodis_list_maxnum;
    uint8_t lcd_keydis_list_num;
    uint8_t lcd_keydis_list_maxnum;
    uint16_t lcd_autodis_keep_sec;

    uint8_t Baut_rs485;
    uint8_t Baut_plc;

    uint8_t SafeEn;

    uint8_t relay_ctl_mode;

    uint16_t Limit_T_Max;
    uint16_t Limit_T_Min;

    //事件参数
    uint32_t OverCurrent_threshold;

    uint16_t ZeroLineErrS_rate_threshold;
    uint32_t ZeroLineErrS_Current_threshold;
    uint8_t OverCurrent_duration_para;
    uint8_t PowerOffS_duration_para;
    uint8_t CoverOpenS_duration_para;
    uint8_t SwitchErrS_duration_para;
    uint8_t EmuErrS_duration_para;
    uint8_t RTCErrS_duration_para;

    uint8_t ZeroLineErrS_duration_para;

    uint32_t report_2015mode;
    uint16_t active_report_sec_limit;
    uint8_t report_mode_645[8];
    uint8_t factor_mode;

    uint32_t backlight_control_word;

    uint8_t static_blank_space[4*10];

    uint32_t static_chksum;

    static_end          //------------------------------------------------------

    //运行期更改&&掉电或定时保存&&上电需要IO请求的数据分区
    dyn_persistent_start
    uint32_t active_p[MAX_FEE_NO+1];
    uint32_t active_n[MAX_FEE_NO+1];
    uint16_t active_p_dec[MAX_FEE_NO+1];
    uint16_t active_n_dec[MAX_FEE_NO+1];
    uint32_t Energy_chksum;

    uint16_t MonthEnegery_dec;
    uint32_t MonthEnegery;
    uint32_t UseEnergy_chksum;

    dyn_persistent_EC_label

    uint16_t ec_save_success;

    uint8_t  record_rollback_flag;
    struct tm powerdown_tm;

    //RELAY
    uint8_t cmd;
    uint8_t mode;
    uint8_t sta;
    uint32_t alarmmin;
    uint32_t limitmin;
    uint32_t imaxmin;
    uint16_t cmd_dostate;
    uint16_t cmd_errstate;
    uint8_t relayerr_record;
    uint8_t relay_do;

    uint8_t key_state;

    uint8_t boardadjtime;

    uint8_t switch_on_succees;
    uint8_t switch_off_succees;

    uint8_t   TouPriceTable;
    uint8_t   Disp12;

    uint16_t  trigger_insfreeze_delay_sec;

    //事件相关
    uint8_t active_flag[50];
    uint8_t record_flag[50];

    uint32_t minute_freeze_seq[8];
    uint32_t OverCurrentAS_acc_time;
    uint32_t PowerOffS_acc_time;
    uint32_t CoverOpenS_acc_time;
    uint32_t SwitchErrS_acc_time;
    uint32_t PowerAbnormalS_acc_time;
    uint32_t EmuErrS_acc_time;
    uint32_t ZeroLineErrS_acc_time;

    //上报相关
    uint16_t active_report_CMDtype;
    uint8_t active_report_retry_cnt[4];
    uint32_t power_on_sec_accum;
    uint32_t report_2015state[4];

    uint8_t mac_err_cnt;
    uint8_t mac_suspend_date[3];
    uint8_t password_err_cnt;
    uint8_t Pass02Err_Cnt;
    uint8_t Pass04Err_Cnt;
    uint8_t Pass02Lock_Tmr;
    uint8_t Pass04Lock_Tmr;

    uint8_t meterclear;

    uint16_t report_reset_sec_cnt_645;
    uint32_t frz_min_start_dlysec;

    uint8_t persistent_blank_space[4*9];

    dyn_persistent_end

    /* Cold volatile dyn_cache tail (zeroed at init, not persisted) */
    /* Remaining dyn_cache fields (contiguous groups preserved intact) */
    I_data_fields
    U_data_fields
    uint32_t frequency;
    uint32_t volt_78;
    uint32_t volt_120;
    uint32_t curt_33;
    uint32_t power_33;
    int32_t active_avg_power;
    uint32_t apparent_power;
    int32_t power_factor;
    uint32_t blt_alarm;
    uint32_t UpGrade_max_block_count;
    uint32_t UpGrade_CheckFlag;

    uint8_t clientaddr[4];
    uint8_t handler_code[4];
    uint8_t connect_status[4][2];
    uint32_t esam_connect_timeout[4][2];
    uint32_t connect_timeout[4][2];
    uint32_t connect_timeout_cnt[4][2];

    uint8_t active_report_retry_dly[4];
    uint8_t report_random_data[12];
    uint8_t rand8_645[8];
    uint8_t report_stat_read_cache645[12];
    uint16_t run_state[8];

    /* Contiguous event status group (EVENT_STS_OFF) */
    uint8_t CoverOpenS_status;
    uint8_t SwitchErrS_status;
    uint8_t SwitchErrS_Record_En;
    uint8_t PowerAbnormalS_status;
    uint8_t EmuErrS_status;
    uint8_t RTCErrS_status;

    /* Contiguous event duration group (EVENT_DUR_OFF) */
    uint8_t OverCurrentAS_duration;
    uint8_t PowerOffS_duration;
    uint8_t CoverOpenS_duration;
    uint8_t SwitchErrS_duration;
    uint8_t PowerAbnormalS_duration;
    uint8_t EmuErrS_duration;
    uint8_t RTCErrS_duration;
    uint8_t ZeroLineErrS_duration;

    /* Contiguous powerdown event flags (pd[0..1]) */
    uint8_t pd_cover_EndRecord_flag;
    uint8_t pd_active_flag_update;

    /* Contiguous low-power event counters (low[0..2]) */
    uint32_t battery_used_time_cnt;
    uint32_t PowerOffS_time_low_power_cnt;
    uint32_t CoverOpenS_time_low_power_cnt;
    uint32_t PowerAbnormalS_time_low_power_cnt;

    uint8_t report_stat_645[108];
    struct tm v_powerdown_tm;

    int id;
    os_fields

};
#pragma pack(pop)

#endif
