#ifndef __GS_RECORD_H__
#define __GS_RECORD_H__

#include <stdint.h>

struct context_698_t;
struct rsd_info_t;

#include "components/profiles/stategrid_single/include/freeze_data_port.h"

struct tm;

#define _value(a) a = ((int32_t)a < 0)? (int32_t)(-a) : (int32_t)a


/* These records cross module boundaries. Pin their layout so an include-order
 * pack pragma cannot change what one translation unit writes and another
 * reads. */
#pragma pack(push, 8)

struct record_storage_id_info_t
{
    uint32_t save_index;    // 记录存储地址
    uint32_t sequence_index;// 序号存储地址
    uint32_t capture_index; // 关联对象存储地址
    uint32_t period_index;  // 周期存储地址
    uint32_t depth_index;   // 深度存储地址
    uint16_t capture_len;   // 关联对象存储长度
    uint16_t period_len;    // 周期存储长度
    uint16_t depth_len;     // 深度存储长度
    uint32_t rpt_flag;      // 上报标识
    uint32_t rpt_mode;      // 上报方式
    uint32_t *acc_time;     // 事件累计时间   使用前需判断是否位null
    const uint32_t *record_head;  // 记录头
};

enum package_type_645 //
{
    PACKAGE645_NORMAL = 0,   //事件&结算&冻结  不打包的
    PACKAGE645_FREEZE,      //冻结   //AA打包
    PACKAGE645_LOAD,        //负荷
};



struct record_storage_645_id_info_t
{
    struct record_storage_id_info_t id_info;
    uint32_t oad698;
    uint8_t package_type;// package_type:  0  表示事件;  1   冻结;  2 负荷记录
    uint8_t package_num; // package_type为1时,package_num表示AA打包个数。
                         // package_type为其他时，package_num表示是否支持块内单个数据项抄读等信息，  0，不支持，1:支持 且 子项id从1开始。  0xFF:支持,子项id从0开始
    uint8_t mark_para;  //模式字
    uint8_t mark_bit;   //类/通道 如负荷记录   0-5类
    const uint8_t *rd_645obj;  //关联对象索引 //首字节个数
    const uint8_t *rd_645obj_len;     //关联对象数据内容长度，首字节总长           
    const uint8_t *rd_645obj_package_len;   //冻结AA打包长度，   BIT15: 长度变长      BIT14:单相不支持
};


enum format_conversion_mode // record_change_format
{
    RFC_WRITE,           //存储写入转换
    RFC_READ,            //协议读出转换
    RFC_GET_ORIGINAL_LEN,//获取原协议格式len
    RFC_GET_STORE_LEN,   //获取存储格式len
};

struct format_conversion_t
{
    uint32_t oad;
    uint16_t original_len; // ffff 由format_fun处理  按照tag格式解析        或  特殊处理    
    uint16_t store_len;    // ffff 由format_fun处理     按照tag格式解析        或  特殊处理 
    int (*format_fun)(void *instance, uint32_t oad_req, uint32_t oad_src, uint8_t *des, uint8_t* src, enum format_conversion_mode mode, struct format_conversion_t *fc);
};

#ifdef __arm__
int get_record_id_info_arm(uint32_t oad, struct record_storage_id_info_t* info);
#define get_record_id_info(inst, oad, info) ((void)(inst), get_record_id_info_arm((oad), (info)))
#else
int get_record_id_info(void *instance, uint32_t oad, struct record_storage_id_info_t* info);
#endif
int16_t nd_size(void *instance, uint8_t *buf, uint32_t id);
int record_change_format(void *instance, uint8_t *des, uint8_t* src, uint32_t oad_req, uint32_t oad_src, enum format_conversion_mode mode);
int record_change_format_645(void *instance, uint8_t *des, uint8_t* src, uint32_t oad_req, uint32_t oad_src, enum format_conversion_mode mode);
int clr_record(void *instance, uint32_t oad);
int event_record_size_sectors(void *instance, uint8_t *capture_ptr,
                              uint32_t oad);
int para_init(void *instance);
int sync_data_event(void *instance, uint16_t record_id);
int period_check1(uint16_t oi, uint16_t* capture_period);
int period_check2(uint8_t scheme, uint16_t period, uint8_t* period_buf);
uint8_t capture_check(uint32_t oad, uint8_t* oad_buf);
void meteric_para_clr(void *instance, uint8_t *p_rx);
int event_clear_omd_add(void *instance, uint32_t omd, uint16_t chn);
int MeterWr_obj_list_add(void *instance, void *task, void *mesg, uint32_t oad, uint8_t tag);


struct event_duration_t
{
    uint8_t duration_para;
    uint8_t* duration;
    uint8_t state;
};


#ifndef __arm__
void record_event_no_mesg_pro(void *instance, void *task, uint16_t RecordId, uint8_t* payload, int mode);
#endif
#ifdef __arm__
void record_event_no_mesg_pro_arm(uint16_t RecordId, uint8_t* payload, int mode);
#define record_event_no_mesg_pro(inst, task, rid, pl, mode) ((void)(inst), (void)(task), record_event_no_mesg_pro_arm((rid), (pl), (mode)))
uint8_t get_activeflag_arm(uint16_t RecordId);
#define get_activeflag(inst, rid) ((void)(inst), get_activeflag_arm((rid)))
#else
uint8_t get_activeflag(void *instance, uint16_t RecordId);
#endif

void set_activeflag(void *instance, uint16_t RecordId);
void clr_activeflag(void *instance, uint16_t RecordId);

void set_recordflag(void *instance, uint16_t RecordId);

void clr_recordflag(void *instance, uint16_t RecordId);
void clr_event_duration(void *instance, uint16_t RecordId);
void send_recordflag_mesg(void *instance, void *task, uint16_t RecordId, uint8_t* payload);
void send_event_mesg_pro(void *instance, void *task, uint16_t RecordId, uint8_t* payload, int mode);
int get_struct_event_para_t(void *instance, uint32_t oad, uint8_t* buf,  uint8_t* dar);
#ifndef __arm__
void record_event_no_mesg_pro(void *instance, void *task, uint16_t RecordId, uint8_t* payload, int mode);
#endif

int event_clr(void *instance);
int freeze_clr(void *instance);
int meter_clr(void *instance);
int freez_size_sectors_init(void *instance, nd_freeze_key_t key);
int record_rollback_after_set_time(void *instance, uint8_t finish_check);
int modify_capture_clr_pro(void *instance, uint32_t oad);

int MeterWr_obj_list_clear(void *instance, void *task, void *mesg);
#ifdef __arm__
int clr_last_bill_time_arm(uint32_t ID);
#define clr_last_bill_time(inst, id) ((void)(inst), clr_last_bill_time_arm((id)))
#else
int clr_last_bill_time(void *instance, uint32_t ID);
#endif
int event_poweroff_save(void *instance, void *pipeline, void *mesg);
void write_powerdown_time(void *instance);
int trigger_MeterWr645_record(void *instance, uint32_t DI645, uint8_t tag);

//ⲿӿ
extern void rtc_format_change_from_tm(struct tm *time, uint8_t* p);
#ifdef __arm__
int recv_record_process_arm(uint16_t record_id, uint8_t* payload);
int get_capture_list_arm(uint32_t oad, uint32_t *rcsd_list, uint8_t mode);
uint8_t read_event_report_flag_mode_arm(uint32_t oad, uint8_t mode);
#define recv_record_process(inst, rid, pl) ((void)(inst), recv_record_process_arm((rid), (pl)))
#define get_capture_list(inst, oad, list, mode) ((void)(inst), get_capture_list_arm((oad), (list), (mode)))
#define read_event_report_flag_mode(inst, oad, mode) ((void)(inst), read_event_report_flag_mode_arm((oad), (mode)))
#else
extern int recv_record_process(void *instance, uint16_t record_id, uint8_t* payload);
extern int get_capture_list(void *instance, uint32_t oad, uint32_t *rcsd_list, uint8_t mode);
extern uint8_t read_event_report_flag_mode(void *instance, uint32_t oad, uint8_t mode);
#endif
extern uint8_t get_event_oad_class(uint32_t oad);
extern void report_645state_judge(void *instance, uint32_t OAD_State698);
extern uint8_t report_stat_reset_from_3320_698(void *instance, uint32_t OAD_State698);
extern uint16_t nd_log_append_rollback(void *instance, uint32_t index, uint8_t public_flash_name, uint32_t last_time,uint32_t curr_time);

extern uint32_t dt_buf_to_second(uint8_t* dt);
extern void mac_suspend_reset(void *instance);
extern void mac_suspend_sec_pro(void *instance, void *task);
extern void esam_698_power_on(void *instance);
extern int rtc_check_poweron(void *instance);
extern void esam_sec_pro(void *instance, void *pipeline);
extern void updata_powerdown_time(void *instance);
extern int check_record_item_support(void *instance, uint32_t oad);
extern int check_record_table_oad__support(void *instance, uint32_t oad);
/* 698/645 capture comparison shared by the target record packages. */
extern uint8_t check_capture_exist(uint32_t rcsd_req, uint32_t rcsd_src);
extern int MeterWr645_obj_list_clear(void *instance, void *task, void *mesg);
extern int16_t Save_EC2(void *instance, uint8_t type);
extern int after_Time_set_hook(void *instance);
int nd_sg_apply_rtc(void *instance, const uint8_t *settime, uint16_t event_id, int check_day);
extern int set_event_report_flag_mode(void *instance, uint32_t oad, uint8_t value, uint8_t mode);
extern int fr_set_event_report_flag_mode(void *instance, uint32_t oad, uint8_t *buf, uint8_t mode);
extern int save_RtcBat_work_time(void *instance);
#pragma pack(pop)
#endif //__GS_RECORD_H__