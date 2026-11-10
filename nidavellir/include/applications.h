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
#include "domain/events/legacy/gs_record.h"
#include "infra/kernel/resource_blocks.h"
#include "infra/kernel/key_config.h"
#include "infra/board/relay_config.h"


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


#include "kernel/legacy_control_block.h"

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

#define     MAX_VOLTAGE     4000 //400.0v
#define     MIN_VOLTAGE     500 //50.0v
#define     UN_VOLTAGE      2200 //220.0v
#define     MAX_CURRENT     120000 //120.000A
#define     MIN_CURRENT     17     //10mA

#define     AS_Un      2200
#define     AS_Ib      5000
#define     AS_P       11000


//GS----end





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

extern int fr_set_event_report_flag_mode(struct instance_t* instance, uint32_t oad, uint8_t* buf, uint8_t mode);
extern int get_event_report_flag_mode(struct instance_t* instance, uint32_t oad, uint8_t* buf, uint8_t mode);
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
