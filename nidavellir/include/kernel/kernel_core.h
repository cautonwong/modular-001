#ifndef ND_KERNEL_CORE_H
#define ND_KERNEL_CORE_H
#include "types.h"
#include "object.h"
#include "channel.h"
#include "message.h"
#include "instance.h"
#include "pids.h"
#include "resource_ids.h"

#include <string.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdio.h>
#include <stddef.h>
#ifdef WIN32
#include <windows.h>
#ifdef WIN32_U_TEST
#include "test_utils.h"
#include "u_test.h"
#endif
#include "log.h"
#endif

#include "mlog.h"

#define  DEBUG

#include <stdlib.h>
#include "time.h"
#include "event_flag.h"

#include "utils.h"
#include "list.h"
#include "fifo.h"
#include "pipeline.h"
#include "memory.h"
#include "infra/kernel/resource_blocks.h"
#include "infra/kernel/key_config.h"
#include "infra/board/relay_config.h"
#ifndef WIN32
#include "uart_driver.h"
#include "resource_tool.h"
#endif

#ifdef __DEBUG_ASSERT__
#include <assert.h>
    #define n_assert(test) ((test) ? (void) 0 : (__CALL(test), _STEPPOINT))
#else
    #define n_assert(test)     
#endif
      
//to-be-deleted
extern struct fifo_t pipe_msta_rx_from_meter;//rx fifo
extern struct fifo_t pipe_msta_tx_to_meter;//tx fifo
extern struct pipeline_t pl_msta_rx_from_meter; 
extern struct fifo_t pipe_msta_tx_to_meter_req;
extern struct pipeline_t pl_msta_tx_to_meter; 
extern struct fifo_t pipe_msta_rx_from_bt;//rx fifo
extern struct fifo_t pipe_msta_tx_to_bt;//tx fifo
extern struct pipeline_t pl_msta_rx_from_bt; 
extern struct fifo_t pipe_msta_tx_to_bt_req;
extern struct pipeline_t pl_msta_tx_to_bt; 
extern struct fifo_t pipe_msta_rx_from_sta;//rx fifo
extern struct fifo_t pipe_msta_tx_to_sta;//tx fifo
extern struct pipeline_t pl_msta_rx_from_sta; 
extern struct fifo_t pipe_msta_tx_to_sta_req;
extern struct pipeline_t pl_msta_tx_to_sta; 
extern struct fifo_t pipe_msta_tx_to_bt_req;
extern struct pipeline_t pl_msta_tx_to_bt; 
extern struct fifo_t pipe_meter_rx_from_msta;//rx fifo
extern struct fifo_t pipe_meter_tx_to_msta;//tx fifo
extern struct context_dlms_t ctx_dlms;//rx ctx
extern struct pipeline_t pl_meter_rx_from_msta;
extern struct fifo_t pipe_meter_tx_to_msta_req;
extern struct pipeline_t pl_meter_tx_to_msta; 
extern struct fifo_t pipe_sta_rx_from_msta;//rx fifo
extern struct fifo_t pipe_sta_tx_to_msta;//tx fifo
extern struct pipeline_t pl_sta_rx_from_msta; 
extern struct fifo_t pipe_sta_tx_to_msta_req;
extern struct pipeline_t pl_sta_tx_to_msta; 
extern struct fifo_t pipe_bt_rx_from_msta;//rx fifo
extern struct fifo_t pipe_bt_tx_to_msta;//tx fifo
extern struct pipeline_t pl_bt_rx_from_msta; 
extern struct fifo_t pipe_bt_tx_to_msta_req;
extern struct pipeline_t pl_bt_tx_to_msta; 
extern struct fifo_t pipe_log;
extern struct pipeline_t pl_log;
extern struct rtc_context_t msta_context;
extern struct fifo_t pipe_msta;
extern struct pipeline_t pl_msta;
extern struct pipeline_t pl_kernel;
typedef int (*write__)(uint32_t id, uint8_t* buf, int len);
extern struct fifo_t stdin_698;
extern struct fifo_t stdout_698;
extern struct fifo_t pipe_tx_698_req;
extern struct pipeline_t pl_rx_698;
extern struct pipeline_t pl_tx_698;
extern struct pipeline_t pl_tx_to_serial;
extern struct pipeline_t pl_rx_from_serial;
extern struct pipeline_t pl_rx_dlms;
extern struct pipeline_t pl_tx_dlms;

//-3--消息头校验异常
//-2--消息头幻数异常
//-1--消息头长度异常
// 0--无消息
// 1--消息头
// 2--消息头+消息内容
// 3--消息头+消息内容(缓冲太小，外部自行获取)
#define NIDAVELLIR_EPOCH 2000


enum work_type_t 
{
    PERIOD_SEC = 0,//秒变化
    PERIOD_MIN,//分变化
    PERIOD_HOUR,//时变化
    PERIOD_MDAY,//日变化
    PERIOD_MON,//月变化
    PERIOD_WDAY,//周变化
    PERIOD_YEAR,//年变化
    //以上部分放在rtc里面去做吧
    TIMER,//定时器到期  用于超时之类的   在定时器或计数器里做
    DATA_ARRIVE,//数据到达     串口中断
    DATA_PUSH,//数据到达     主动发送请求
    //POWER_CHANGE,//电源状态发生改变
};


#ifdef WIN32
struct context_serial_t
{
    char* file_name;
    HANDLE   handle;
};
#endif

struct period_object_t
{
    uint32_t cron;
    uint32_t id;
    uint8_t len;
    uint8_t ctrl;
};

struct tasklet_t
{
    int (*deffered_work)(struct instance_t* instance, struct pipeline_t* pipeline, struct message_t* mesg);
    uint8_t interval;
    uint8_t dcount;
    pid_t pid;//自己所属的pipeline
    
    uint8_t count;
    struct tm start;
};

#define tasklet_setsize    1
#define bit_set(n, p)  ((p)[(n)>>3] |=  (1 << ((n) & 7)))
#define bit_clr(n, p)  ((p)[(n)>>3] &= ~(1 << ((n) & 7)))
#define bit_isset(n,p) ((p)[(n)>>3] &   (1 << ((n) & 7)))
#define tasklet_zero(p)    memset((void*)(p),0,sizeof(*(p)))
struct tasklet_pool_t
{
    uint8_t bits[tasklet_setsize];
    struct tasklet_t tasklets[tasklet_setsize * 8];
};
struct cron_t
{
    uint8_t h;
    uint8_t f;//分和秒的频率
    uint8_t ms;//分钟的开始
    uint8_t ss;//秒的开始
};

struct rtc_context_t
{
    struct object_t object;
    // 0 -- 正常   1--故障 仍未广播对时  2--故障 对对时中
    // todo  重发  状态迁移
    // waiting[跟基表建立通信  跟STA建立通信  跟蓝牙建立通信]
    // 5min < delta < 30min  -->  启动15分钟负荷记录
    // delta > 30min  --> 时段参数 -> 费率电量 -> 15分钟负荷和日冻结
    uint8_t tm_status;
    uint8_t addr[6];//基表的地址
    
    uint8_t CCO;//CCO已对时  过日后清掉
    struct tm meter_poweroff_tm;
    struct tm meter_poweron_tm;
    uint8_t meter_type;
    uint8_t meter_rtc_is_fault;
    uint8_t bauterate;
    uint8_t current;
    uint8_t second;
};

//日志对象
struct log_object_t
{
    uint8_t subject;
    uint8_t verb;
    uint32_t object;
    clock_t when;
};
extern int send_log(uint8_t s,uint8_t v,uint32_t o);
struct bus_ops_t
{
    size_t bus_type;
    size_t bus_index;
    int (*init)(size_t index);
    void (*tx_enable)(uint8_t en , size_t index);
    int (*tx)(uint8_t byte  , size_t index);
    void (*rx_enable)(uint8_t en , size_t index);
    int (*rx)(uint8_t* byte , size_t index );
    int (*tx_statue)(size_t index);
    int (*rx_statue)(size_t index);
    void (*ctrl)(uint8_t ctrl , size_t index); //对于SPI总线的START 表示要拉低CS， STOP表示要拉高CS。对于IIC总线START 和 STOP 分别表示起始和结束
};

struct dev_info_t;
struct driver_ops_t
{
    int (*dev_initialize)(struct instance_t* instance, const struct dev_info_t *dev);
    int (*dev_control)(struct instance_t* instance, const struct dev_info_t* dev , uint8_t ctrl , void* ctrl_parameter);
    int (*dev_read)(struct instance_t* instance, const struct dev_info_t* dev , uint32_t addr , uint16_t len , void* src);
    int (*dev_write)(struct instance_t* instance, const struct dev_info_t* dev, uint32_t addr, uint16_t len, void* src);
};


struct dev_sys_ops_t
{
    int (*dev_input_isr)();
    int (*dev_output_isr)();
    int (*dev_status)(struct dev_info_t* dev);
    int (*dev_termination)(struct dev_info_t* dev);
    int (*dev_entry)(struct dev_info_t* dev);
};

struct dev_info_t
{
    size_t dev_type;
    size_t dev_index;
    size_t data_size;
    size_t dev_timer_type;
    size_t dev_timer_id;
    const struct bus_ops_t *dev_bus_ops;
    const struct driver_ops_t *dev_driver_ops;//给资源管理器用
    const struct dev_sys_ops_t *dev_sys_ops;  //给系统用
    struct fifo_t* dev_input_fifo;
    struct fifo_t* dev_output_fifo;
    const void *cfg;
#ifdef WIN32
    char* name;
#endif
};
//EEPROM，FLASH，EMU，红外，RS4851，RS4852，PLC，RTC

struct hw_def_t
{
    uint32_t name;
    dev_id_t id;
//    struct resource_map_t *map;
    struct driver_t *driver;
    //propery;
};

struct pipe_t
{
    pipe_id_t id;
    struct object_t obj;
    void *pipe;//fifo
};

#define max_pipeline  10

struct recipe_t
{
    uint32_t name;//产品编号
    uint32_t version;
    //const struct layout_t *layout;//to be deleted
    //uint32_t layout_n;
    struct hw_def_t *hw_def;
    uint16_t hw_def_n;
    uint8_t pipeline_n;
    struct pipeline_t **pipelines;
    //哪个pipeline在什么情况(时间/周期/事件/信号等)下将什么数据打到哪个fifo中去
    //struct router_t *routes;
};

struct log_item_t
{
    pid_t pipeline_id;//正处于运行态的pipeline
    struct message_t *mesg;//正在运行的pipeline收到和发送的消息
};

struct kernel_context_t
{
    struct object_t object;
};

struct app_context_t
{
    struct object_t object;
};

struct nd_env_t
{
    size_t app_n;
    //filters symbles
    //app entry area 
};

struct nd_app_t
{
    int (*install)();
    int (*uninstall)();
    uint8_t pipeline_n;
    struct pipeline_t **pipelines;
    //todo  MF info
};
typedef uint32_t type_t;
typedef uint32_t offset_t;
//I/O request packet
struct irp_t
{
    type_t type; //请求类型
    //struct device_t *device; //请求的哪个设备
    offset_t offset;         //请求偏移(针对块设备)
    uint8_t *buf;            //responce data
    size_t size;             //request size;responce size通过返回值返回
    void *param;             //request ctrl block 指向全局数据结构  例如串口参数控制结构
};


struct nidavellir_t
{
    int (*entry)();//0x2000
    int (*before_sleep)();
    int (*after_sleep)();
    // code layout   来源于链接脚本
        /*
            1.boot
            2.rt (kernel目录下的内容)
            3.env(fd注册表+worker注册表)
            4.workers()
        */
    // memory layout 来源于链接脚本
        /*
            0.kernel space
            1.pipeline-context space
            2.ipc space
            3.power-safe-data space
            4.cache space
            5.stack space 
        */
    // device layout  来源于程波
        /*
            1.eeprom
            2.flash
        */
};

/*
组织成多个pipeline,每个pipeline由多个filter组成，
pipeline之间由pipe联接,实现ipc
*/


enum resource_map_698_e
{
    RESOURCE_MAP_GET = 0,
    RESOURCE_MAP_SET = 1,
    RESOURCE_MAP_ACTION = 2,
};



#define  MSG_SECOND         0x0001
#define  MSG_PAGE_KEY_UP    0x0002
#define  MSG_POWERON        0x0003
#define  MSG_POWEROFF       0x0004
#define  MSG_RS485_BYTE_TIMEOUT   0x0005
#define  MSG_PLC_BYTE_TIMEOUT     0x0006
#define  MSG_IR_BYTE_TIMEOUT      0x0007
#define  MSG_CARD_INSERT          0x0008
#define  MSG_CARD_PULLOUT         0x0009





//Flag.Power
//Flag.Key
//#define		F_KeyDisp0			0x01
//#define		F_KeyDisp1			0x02
#define		F_KeyDispay			0x04
#define		F_KeyAwake			0x08
//Flag.Disp
#define		F_DispStop			0x01
#define		F_DispOff			0x02
#define		F_DispUpdate		0x04
#define		F_DispFlash			0x08
#define		F_DispPause			0x10
#define		F_DispRst			0x20
#define		F_DispIr_BG			0x40
//Flag.CommDisp
#define		F_CommDisp485		0x10
#define		F_CommDispIr		0x20
#define		F_CommDispPlc		0x40
//Flag.Run
#define		F_Disp              0x01

//mbase_cb->sta //继电器命令状态
#define     F_RemoteNull            0x00    //合闸
#define		F_RemoteRelayOn  	    0x01	//保电
#define		F_RemoteRelayOff 	    0x02    //拉闸
#define		F_RemoteAlarm	  	    0x04    //告警
#define		F_RemoteGaoJing0	    0x08    //预跳闸
#define		F_RemoteGaoJing1	    0x10    //预跳闸
#define     F_RemoteRelayOnAllow    0x20    //合闸允许
#define     F_RemoteRelayOnDirect   0x40    //直接允许

//mbase_cb->metertype   多功能配置字
#define     F_Plc_En                0x0001  //带模块
#define     F_Password_En           0x0002  //645明文模式
#define     F_RelayonAuto_En        0x0004  //自动合闸
#define     F_Crad_En               0x0008  //带CPU卡
#define     F_ExternRelay_En        0x0020  //外置继电器
#define     F_Compen_En             0x0800  //送检补偿

//继电器命令状态
#define REMOTE_CMD_REALAY_OFF_STA   (F_RemoteRelayOff|F_RemoteGaoJing0|F_RemoteGaoJing1)




#define     chl_no_empty    0
#define     chl_rx_empty    1
#define     chl_tx_empty    2
#define     chl_empty       3
    

//多功能口  
enum MultiPort
{
    F_PortSec       = 0,   //秒信号
    F_PortTouCut    = 2    //时段投切
};

#endif
