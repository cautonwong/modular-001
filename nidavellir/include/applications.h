#ifndef __APPLICATIONS_H__
#define __APPLICATIONS_H__

//当前系统中所有的application注册表容器
#include "port.h"
#ifndef WIN32
#include "cpu_surport.h"
#endif // !WIN32
#include "domain/metering/legacy/metering_applications.h"
#include "domain/tariff/legacy/tariff_applications.h"
#include "domain/load_control/legacy/load_control_applications.h"
#include "domain/freeze/legacy/freeze_applications.h"
#include "domain/events/legacy/events_applications.h"
#include "application/apps/display_applications.h"


#define _DEBUG_TEST 0

#if (_DEBUG_TEST == 1)

    #define PWD_TEST_ON 1
    #define FREEZ_TEST_OVERTURN 0
    #define RESET_INFO    0 // 记录 复位信息
    #define TEST_RELAY_LED 0
    
#else

    #define PWD_TEST_ON 0
    #define FREEZ_TEST_OVERTURN 0
#endif




//表型标准 枚举
#define  CF_M_NORMAL_698    1
#define  CF_M_FD_645        (CF_M_NORMAL_698 + 1)


//类型配置
#define CF_M_STANDARD  CF_M_NORMAL_698


#if (CF_M_STANDARD == CF_M_NORMAL_698)  //国网698双协议------------------------------------
    #define DEF_BAUT_PLC   10           // 载波默认波特率    10:115200
    #define DEF_645_FIRST_ZONE_SET_EN   0       // 645第一套时区/时段不可设
    #define DEF_645_PRIVATE_KEY_METERCLR_EN 0   //645私钥下不支持清零
 
#elif (CF_M_STANDARD == CF_M_FD_645)    //非电645------------------------------------ 
    #define DEF_BAUT_PLC   6            // 载波默认波特率  6:9600 
    #define DEF_645_FIRST_ZONE_SET_EN   1      // 645第一套时区/时段可设
    #define DEF_645_PRIVATE_KEY_METERCLR_EN 1   //645私钥下支持清零
  
#else                                   //------------------------------------
    #define DEF_BAUT_PLC   10           //载波默认波特率    10:115200
    #define DEF_645_FIRST_ZONE_SET_EN   0      // 645第一套时区/时段不可设
    #define DEF_645_PRIVATE_KEY_METERCLR_EN 0   //645私钥下不支持清零

#endif


//参数配置
#define METER_TYPE_CONFIG  (0x0801)  //表功能配置字







#define RtcBat_Low_Level_Dwn   290     //电池欠压阈值下限
#define RtcBat_Low_Level_Up    300     //电池欠压阈值上限


#include "targets/stategrid_meter/legacy_control_block.h"

enum resourenc_block_name
{
    resource_block_name = 0x01,
    control_block_cache,
    control_block_698_name,
    mbase_control_block_name,
    mbase_block_static,
    mbase_block_static_eprom,           //主区   
    mbase_block_static_eprom_bp,        //备份 需跟在主区后面 
    mbase_block_cache,
    mbase_block_persistent,
    mbase_block_persistent_eprom,
    mbase_block_event,
    mbase_block_parameter,              //不带备份 
    mbase_block_parameter_1,            //双备份-主区 
    mbase_block_parameter_1_bp,         //双备份-备区 需跟在主区后面
    mbase_block_event_flash1,           //和升级共用，必须为flash首个块
    mbase_block_event_flash2,
    public_block_flash,
};

enum resourenc_map_name
{
    res_map_698 = 0x01,
};

uint8_t scond_execute_for_demand(struct mbase_control_block_t* mbase_block);
uint8_t minute_execute_for_demand(struct mbase_control_block_t* mbase_block);
int8_t add_demand_action(struct mbase_control_block_t* mbase_block, uint32_t* import, uint32_t output, uint8_t max_slide, uint8_t mode);



int16_t supply_parameter_info(struct instance_t* instance, uint16_t id, uint32_t* addr, uint32_t* size,uint32_t *offset);
int16_t supply_parameter_1_info(struct instance_t* instance, uint16_t id, uint32_t* addr, uint32_t* size,uint32_t *offset);
int16_t supply_event_info(struct instance_t* instance, uint16_t event_flag, uint32_t* addr, uint32_t* size, uint32_t* depth);
int16_t supply_event_flash_1_info(struct instance_t* instance, uint16_t event_flag, uint32_t* addr, uint32_t* size, uint32_t* depth);
int16_t supply_event_flash_2_info(struct instance_t* instance, uint16_t event_flag, uint32_t* addr, uint32_t* size, uint32_t* depth);

int resource_map_698(struct instance_t* instance, uint32_t id, uint8_t* buf, uint16_t buf_size, void *ctx, uint16_t mode);
int app_rx_server_698_entry(struct instance_t* instance, struct pipeline_t* pipeline, struct message_t* mesg);
int app_tx_server_698_entry(struct instance_t* instance, struct pipeline_t* pipeline, struct message_t* mesg);

int app_rx_server_645_entry(struct instance_t* instance, struct pipeline_t* pipeline, struct message_t* mesg);


int app_meter_base_entry(struct instance_t* instance, struct pipeline_t* pipeline, struct message_t* mesg);
int app_meter_lowpower_wakeup_entry(struct instance_t* instance, struct pipeline_t* pipeline, struct message_t* mesg);
int sync_data(struct instance_t* instance, struct pipeline_t* pipeline, struct message_t* mesg);

void dev_init(struct instance_t* instance, uint8_t power_mode);
void irq_system_init(void);
void irq_transform_to_instance(struct instance_t* instance);
void communication_chlx_init(struct fifo_t* txfifo , struct fifo_t* rxfifo , uint8_t chl_type , struct instance_t* p_instance);
void IOStateCheck(struct instance_t* instance, struct pipeline_t* pipeline);

extern const struct dev_info_t eeprom_dev;
extern const struct dev_info_t nor_flash_dev;

enum device_id_t
{
    DEV_EEPROM        = 1,
    DEV_FLASH         ,
    DEV_EMU           ,
    DEV_RAM           ,
};





// GS-----start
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
    const uint32_t *rd_645obj;  //关联对象 //首字节个数
    const uint16_t *rd_645obj_len;     //关联对象数据内容长度，首字节总长           
    const uint16_t *rd_645obj_package_len;   //冻结AA打包长度，   BIT15: 长度变长      BIT14:单相不支持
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
    int (*format_fun)(struct instance_t* instance, uint32_t oad_req, uint32_t oad_src, uint8_t *des, uint8_t* src, enum format_conversion_mode mode, struct format_conversion_t *fc);
};


#define     MaxSeasonNum    		14
#define 	MaxTouNum     			14
#define 	MaxFeeNum     			12
#define     MaxHolidayNum   		20
#define		MaxTouTabNum			8
#define     MaxStepNum              6

//Fee
#define		F_TOUChange			0x01
#define     F_DAYTABChange      0x02
#define		F_TOUFeeChangeTm    0x04
#define		F_ChangeTmOn        0x08

//relay
#define     Relay_Ck_Time       200    //2秒

//key
#define     keydlymax           100     

#define     MAX_VOLTAGE     4000 //400.0v
#define     MIN_VOLTAGE     500 //50.0v
#define     UN_VOLTAGE      2200 //220.0v
#define     MAX_CURRENT     120000 //120.000A
#define     MIN_CURRENT     17     //10mA

#define     AS_Un      2200
#define     AS_Ib      5000
#define     AS_P       11000


extern int get_record_id_info(struct instance_t* instance, uint32_t oad, struct record_storage_id_info_t* info);
extern int record_change_format(struct instance_t* instance, uint8_t *des,  uint8_t* src, uint32_t oad_req,uint32_t oad_src, enum format_conversion_mode mode);
extern int clr_record(struct instance_t* instance, uint32_t oad);
extern int para_init(struct instance_t* instance );
extern int sync_data_record(struct instance_t* instance, struct pipeline_t* pipeline, struct message_t* mesg);
//GS----end




extern int period_check1(uint16_t oi, uint16_t* capture_period);
extern int period_check2(uint8_t scheme, uint16_t period, uint8_t* period_buf);
extern uint8_t capture_check(uint32_t oad, uint8_t* oad_buf);

extern int check_metertype_OI_valid(struct instance_t* instance, uint16_t OI);

extern int read_esam_data(struct instance_t* instance,uint32_t addr, uint8_t *buf, uint16_t len);
extern int write_esam(struct instance_t* instance, uint32_t addr, uint8_t*buf, uint16_t len);
extern int read_esam_no(struct instance_t* instance, uint8_t *esam_info);
extern int read_esam_info(struct instance_t* instance, uint8_t *esam_info, uint8_t index);
extern int esam_consult_key(struct instance_t* instance, uint8_t cmd, uint8_t *p);









extern uint8_t Magnetic_hold_relay_Init(void);

extern uint8_t lcd_init(uint8_t power_mode);


extern uint8_t get_key_status(struct instance_t* instance);

extern int general_set_4_para(struct instance_t* instance, uint32_t id, uint8_t* buf);

//extern signed char Comm_Read(struct instance_t* instance, uint8_t *p_rx, uint8_t *p_tx, uint8_t *len,struct context_645_t* ctx);
//extern signed char Comm_Write(struct instance_t* instance, uint8_t *p_rx, uint8_t *p_tx, uint8_t *len, struct context_645_t* ctx);
extern signed char Comm_Other(struct instance_t* instance, uint8_t *p_rx, uint8_t *p_tx, uint8_t *len);

extern uint16_t software_esam_check(struct instance_t* instance, uint8_t *key, uint8_t *rn, uint8_t *data, uint8_t p2, uint16_t datalen, uint8_t *outbuf);
extern int esam_key_updata(struct instance_t* instance, uint8_t *buf, uint16_t len);
extern uint32_t fr_698_current_esam_timeout_get(struct instance_t* instance, struct pipeline_t* pipeline, uint8_t client_index);

extern int modify_capture_clr_pro(struct instance_t* instance, uint32_t oad);
extern int fr_set_event_report_flag_mode(struct instance_t* instance, uint32_t oad, uint8_t* buf, uint8_t mode);
extern int meter_clr(struct instance_t* instance);
extern void meteric_para_clr(struct instance_t* instance, uint8_t *p_rx);
extern int event_clear_omd_add(struct instance_t* instance, uint32_t omd, uint16_t chn);
extern int get_event_report_flag_mode(struct instance_t* instance, uint32_t oad, uint8_t* buf, uint8_t mode);
extern int MeterWr_obj_list_add(struct instance_t* instance, struct pipeline_t* task, struct message_t* mesg, uint32_t oad, uint8_t tag);
extern void fr_dl698_power_on(struct instance_t* instance,  struct pipeline_t* pipeline);
extern void fr_dl698_sec_task(struct instance_t* instance,  struct pipeline_t* pipeline);
//extern int GET_record_sel_9(struct instance_t* instance, uint32_t oad, uint8_t* buf, struct rsd_info_t *rsd_info, uint32_t *rcsd_info,  void *ctx);
//extern int GET_record_sel_2(struct instance_t* instance, uint32_t oad, uint8_t* buf, struct rsd_info_t *rsd_info, uint32_t *rcsd_info,  void *ctx);
//extern int GET_record_sel_1(struct instance_t* instance, uint32_t oad, uint8_t* buf, struct rsd_info_t *rsd_info, uint32_t *rcsd_info,  void *ctx);
extern int security_mode_word_check(struct instance_t* instance, struct pipeline_t* pipeline, uint8_t cmd, uint32_t oad);
extern void fr_698_MeterWr_program_judge(struct instance_t* instance, struct pipeline_t* pipeline,  struct message_t* mesg);

extern int fr_handle_disconnect_all_channel(struct instance_t* instance,  struct pipeline_t* pipeline,  uint8_t cilent_index);
extern int fr_handle_disconnect2(struct instance_t* instance,  struct pipeline_t* pipeline,  uint8_t cilent_index, uint8_t channel);
extern int check_oad(uint32_t oad);


extern void ndv_timer_init(void);

extern void MComp1Init(void);
extern void esam_698_init(struct instance_t* instance, uint8_t power_mode);
extern void  v85xxp_clear_watchdog(void);
extern const uint8_t  init_Meter_Type[]; //表功能配置字


#if RESET_INFO
extern  __no_init uint32_t resetinfo_file; //复位信息 
extern  __no_init uint32_t resetinfo_line; //复位信息
#endif 
#endif
