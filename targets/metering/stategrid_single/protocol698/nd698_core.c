#include "targets/metering/stategrid_single/app/metering/metering_applications.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/profiles/stategrid_single/object/nd_obj_record.h"
#include "components/profiles/stategrid_single/object/nd_obj_freeze.h"
#include "targets/metering/stategrid_single/tools/app_resource_tool/resource_tool.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "components/profiles/stategrid_single/include/dl698_report_adapter.h"
#include "components/core/ports/pipeline_view.h"
#include "components/core/utils/utils.h"

#define eleof(a) (sizeof(a) / sizeof((a)[0]))

int check_oad(uint32_t oad)
{
    uint16_t val = 0xF000 & (oad >> 16);

    if ((val >= 0x8000) && (0xF000 != val)) {
        return -DAR_OTHERS_ERROR;
    }
    return 0;
}

#include "components/profiles/stategrid_single/include/fr_645_report.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "targets/metering/stategrid_single/app/events/gs_record_tables.h"
#include "components/profiles/stategrid_single/protocol698/factory_cfg.h"
#include "targets/metering/stategrid_single/protocol698/nd698_core.h"
#include "targets/metering/stategrid_single/board/board_io.h"
#include "components/profiles/stategrid_single/include/app_config.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/freeze_applications.h"
#include "components/storage/engine/freeze_layout.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "infra/soc/v85xxp/v8500/v85xxp_system.h"
#include "targets/metering/stategrid_single/app/driver_entry.h"
#include "targets/metering/stategrid_single/protocol698/resource_map.h"
//参数初始化  







//extern const uint8_t   init_Meter_Number[];//表号

#define POINTER_EMPTY(a)  if(a == NULL) { return -1; }
struct record_item_t
{
    uint16_t  event_flag_id_start;  // 事件代码
    uint16_t  event_flag_id_end;    // 事件代码2   若无填0
    uint32_t len;                   // 申请e2p时 为字节长度，申请flash时为扇区数
    uint32_t max_depth;             // 默认最大深度
};

typedef struct 
{
    uint16_t paramerer_index;
    uint16_t same;
    uint16_t len;
    const uint8_t  *data;  //默认参数常亮数组地址
}parameter_item_t;

//一个表格只能放在一个存储器上，注册的时候绑定设备
const struct record_item_t  record_item[] =
{
    { OverCurrentAS     ,   OverCurrentAE   ,               630 ,       10   },//  0x3005  电能表过流事件
    { PowerOffS         ,   PowerOffE       ,               3560,       100  },//  0x3011  电能表掉电事件             
    { MeterWrS          ,   0               ,               910 ,       10   },//  0x3012  电能表编程事件             
    { MeterClrS         ,   0               ,               360 ,       10   },//  0x3013  电能表清零事件             
    { EventClrS         ,   0               ,               320 ,       10   },//  0x3015  电能表事件清零事件         
    { SetTimeS          ,   0               ,               360 ,       10   },//  0x3016  电能表校时事件             
    { DayTabWrS         ,   0               ,               1780,       10   },//  0x3017  电能表时段表编程事件       
    { SeasonTabWrS      ,   0               ,               1710,       10   },//  0x3018  电能表时区表编程事件       
    { WeekTabWrS        ,   0               ,               260 ,       10   },//  0x3019  电能表周休日编程事件       
    { BillDayWrS        ,   0               ,               490 ,       10   },//  0x301A  电能表结算日编程事件  
    { CoverOpenS        ,   CoverOpenE      ,               490 ,       10   },//  0x301B  电能表开盖事件             
    { SwitchOffS        ,   0               ,               400 ,       10   },//  0x301F  电能表跳闸事件 （需要预留比1.3倍多）            
    { SwitchOnS         ,   0               ,               400 ,       10   },//  0x3020  电能表合闸事件 （需要预留比1.3倍多）          
    { HolidayWrS        ,   0               ,               430 ,       10   },//  0x3021  电能表节假日编程事件       
    { ActCombWrS        ,   0               ,               270 ,       10   },//  0x3022  电能表有功组合方式编程事件 
//  { FeeTabWrS         ,   0               ,               0   ,       0    },//  0x3024  电能表费率参数表编程事件   
//  { StepTabWrS        ,   0               ,               0   ,       0    },//  0x3025  电能表阶梯表编程事件       
    { SecretKeyWrS      ,   0               ,               100 ,       2    },//  0x3026  电能表密钥更新事件 
//  { ErrPlugCardS      ,   0               ,               0   ,       0    },//  0x3027  电能表异常插卡事件         
//  { RechargeS         ,   0               ,               0   ,       0    },//  0x3028  电能表购电记录             
//  { RefundS           ,   0               ,               0   ,       0    },//  0x3029  电能表退费记录  
    { SwitchErrS        ,   SwitchErrE      ,               710 ,       10   },//  0x302B  电能表负荷开关误动作事件   
    { PowerAbnormalS    ,   PowerAbnormalE  ,               360 ,       10   },//  0x302C  电能表电源异常事件 
    { RTCErrS           ,   RTCErrE         ,               490 ,       10   },//  0x302E  电能表时钟故障事件 
    { EmuErrS           ,   EmuErrE         ,               360 ,       10   },//  0x302F  电能表计量芯片故障事件
    { BroadcastTimeS    ,   0               ,               3560,       100  },//  0x303C  广播校时事件 
    { ZeroLineErrS      ,   ZeroLineErrE    ,               330 ,       10   },//  0x3040  零线电流异常事件 
    { BillFreeze        ,   0               ,               3380,       12   },//  0x5005  结算日冻结 
    { SeasonTabCutFreeze,   0               ,               480 ,       2    },//  0x5008  时区表切换冻结 
    { DayTabCutFreeze   ,   0               ,               480 ,       2    },//  0x5009  日时段表切换冻结    
//  { FeePriceCutFreeze ,   0               ,               480 ,       2    },//  0x500A  费率电价切换冻结  
//  { StepCutFreeze     ,   0               ,               480 ,       2    },//  0x500B  阶梯切换冻结
//  { StepBillFreeze    ,   0               ,               0   ,       2    },//  0x5011  阶梯结算冻结
    { InstantFreeze     ,   0               ,               670 ,       3    },//  0x5000  瞬时冻结
#if RESET_INFO                         
    { StepCutFreeze     ,   0               ,               200 ,       5    },//  0x500B   复位次数 阶梯切换冻结
#endif
    { MeterWr645S       ,   0               ,               910 ,       10   },//  0x3012  电能表编程事件     

};



//一个表格只能放在一个存储器上，注册的时候绑定设备   FLASH  分钟冻结
// 计算冻结空间大小处同步修改
const struct record_item_t  record_item_1[] =
{
    { MinuteFreeze1, 0,    MinuteFreeze_SECTION_SIZE * 4096,    35040 },// 分钟冻结1
    { MinuteFreeze2, 0,    MinuteFreeze_SECTION_SIZE * 4096,    35040 },// 分钟冻结2
    { MinuteFreeze3, 0,    MinuteFreeze_SECTION_SIZE * 4096,    35040 },// 分钟冻结3
    { MinuteFreeze4, 0,    MinuteFreeze_SECTION_SIZE * 4096,    35040 },// 分钟冻结4
    { MinuteFreeze5, 0,    MinuteFreeze_SECTION_SIZE * 4096,    35040 },// 分钟冻结5
    { MinuteFreeze6, 0,    MinuteFreeze_SECTION_SIZE * 4096,    35040 },// 分钟冻结6
    { MinuteFreeze7, 0,    MinuteFreeze_SECTION_SIZE * 4096,    35040 },// 分钟冻结7
    { MinuteFreeze8, 0,    MinuteFreeze_SECTION_SIZE * 4096,    35040 },// 分钟冻结8
};

//一个表格只能放在一个存储器上，注册的时候绑定设备   FLASH  其他
// 计算冻结空间大小处同步修改
const struct record_item_t  record_item_2[] =
{
    { HourFreeze ,          0,                          HourFreeze_SECTION_SIZE * 4096,         254 },//小时冻结
    { DayFreeze  ,          0,                          DayFreeze_SECTION_SIZE * 4096,          365 },//日冻结
    { MonthFreeze,          0,                          MonthFreeze_SECTION_SIZE * 4096,         24 },//月冻结
};

const  parameter_item_t  parameter_item[] =
{
    // 管理区
#ifndef WIN32
    //冻结管理区
    { MinuteFreeze1                 , 0x01,   sizeof(struct log_manager_t),0},  //管理区 分冻结1 
    { MinuteFreeze2                 , 0x01,   sizeof(struct log_manager_t),0},  //管理区 分冻结2 
    { MinuteFreeze3                 , 0x01,   sizeof(struct log_manager_t),0},  //管理区 分冻结3 
    { MinuteFreeze4                 , 0x01,   sizeof(struct log_manager_t),0},  //管理区 分冻结4 
    { MinuteFreeze5                 , 0x01,   sizeof(struct log_manager_t),0},  //管理区 分冻结5 
    { MinuteFreeze6                 , 0x01,   sizeof(struct log_manager_t),0},  //管理区 分冻结6 
    { MinuteFreeze7                 , 0x01,   sizeof(struct log_manager_t),0},  //管理区 分冻结7 
    { MinuteFreeze8                 , 0x01,   sizeof(struct log_manager_t),0},  //管理区 分冻结8 
    { HourFreeze                    , 0x01,   sizeof(struct log_manager_t),0},  //管理区 小时冻结  
    { DayFreeze                     , 0x01,   sizeof(struct log_manager_t),0},  //管理区 日冻结    
    { BillFreeze                    , 0x01,   sizeof(struct log_manager_t),0},  //管理区 结算日冻结 
    { MonthFreeze                   , 0x01,   sizeof(struct log_manager_t),0},  //管理区 月冻结 
    { SeasonTabCutFreeze            , 0x01,   sizeof(struct log_manager_t),0},  //管理区 时区表切换冻结 
    { DayTabCutFreeze               , 0x01,   sizeof(struct log_manager_t),0},  //管理区 日时段表切换冻结 
    { FeePriceCutFreeze             , 0x01,   sizeof(struct log_manager_t),0},  //管理区 费率电价切换冻结 
    { StepCutFreeze                 , 0x01,   sizeof(struct log_manager_t),0},  //管理区 阶梯切换冻结 
    { StepBillFreeze                , 0x01,   sizeof(struct log_manager_t),0},  //管理区 阶梯结算冻结 
    { InstantFreeze                 , 0x01,   sizeof(struct log_manager_t),0},  //管理区 瞬时冻结                                                      
    //事件管理区
    { OverCurrentAS                 , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x3005  电能表过流事件
    { PowerOffS                     , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x3011  电能表掉电事件             
    { MeterWrS                      , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x3012  电能表编程事件             
    { MeterClrS                     , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x3013  电能表清零事件             
    { EventClrS                     , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x3015  电能表事件清零事件         
    { SetTimeS                      , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x3016  电能表校时事件             
    { DayTabWrS                     , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x3017  电能表时段表编程事件       
    { SeasonTabWrS                  , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x3018  电能表时区表编程事件       
    { WeekTabWrS                    , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x3019  电能表周休日编程事件       
    { BillDayWrS                    , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x301A  电能表结算日编程事件  
    { CoverOpenS                    , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x301B  电能表开盖事件             
    { SwitchOffS                    , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x301F  电能表跳闸事件 （需要预留比1.3倍多）
    { SwitchOnS                     , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x3020  电能表合闸事件 （需要预留比1.3倍多）
    { HolidayWrS                    , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x3021  电能表节假日编程事件       
    { ActCombWrS                    , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x3022  电能表有功组合方式编程事件 
    { FeeTabWrS                     , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x3024  电能表费率参数表编程事件   
    { StepTabWrS                    , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x3025  电能表阶梯表编程事件       
    { SecretKeyWrS                  , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x3026  电能表密钥更新事件 
    { ErrPlugCardS                  , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x3027  电能表异常插卡事件         
    { RechargeS                     , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x3028  电能表购电记录             
    { RefundS                       , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x3029  电能表退费记录  
    { SwitchErrS                    , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x302B  电能表负荷开关误动作事件   
    { PowerAbnormalS                , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x302C  电能表电源异常事件 
    { RTCErrS                       , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x302E  电能表时钟故障事件 
    { EmuErrS                       , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x302F  电能表计量芯片故障事件
    { BroadcastTimeS                , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x303C  广播校时事件 
    { ZeroLineErrS                  , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0x3040  零线电流异常事件 
    { MeterWr645S                   , 0x01,   sizeof(struct log_manager_t),0},// 管理区 0xFF31  电能表编程事件  645           


    
    //事件关联对象
    { OverCurrentAS_oad             , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_OverCurrentAS_oad   }, //oad列表 1+ 4*15     默认8个   电能表A相过流事件
    { PowerOffS_oad                 , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_PowerOffS_oad       }, //oad列表 1+ 4*15     默认8个   电能表掉电事件
    { MeterWrS_oad                  , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_MeterWrS_oad        }, //oad列表 1+ 4*15     默认8个   电能表编程事件
    { MeterClrS_oad                 , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_MeterClrS_oad       }, //oad列表 1+ 4*15     默认8个   电能表清零事件
    { EventClrS_oad                 , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_EventClrS_oad       }, //oad列表 1+ 4*15     默认8个   电能表事件清零事件
    { SetTimeS_oad                  , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_SetTimeS_oad        }, //oad列表 1+ 4*15     默认8个   电能表校时事件
    { DayTabWrS_oad                 , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_DayTabWrS_oad       }, //oad列表 1+ 4*15     默认8个   电能表时段表编程事件
    { SeasonTabWrS_oad              , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_SeasonTabWrS_oad    }, //oad列表 1+ 4*15     默认8个   电能表时区表编程事件
    { WeekTabWrS_oad                , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_WeekTabWrS_oad      }, //oad列表 1+ 4*15     默认8个   电能表周休日编程事件
    { BillDayWrS_oad                , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_BillDayWrS_oad      }, //oad列表 1+ 4*15     默认8个   电能表结算日编程事件
    { CoverOpenS_oad                , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_CoverOpenS_oad      }, //oad列表 1+ 4*15     默认8个   电能表开盖事件
    { SwitchOffS_oad                , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_SwitchOffS_oad      }, //oad列表 1+ 4*15     默认8个   电能表跳闸事件
    { SwitchOnS_oad                 , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_SwitchOnS_oad       }, //oad列表 1+ 4*15     默认8个   电能表合闸事件
    { HolidayWrS_oad                , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_HolidayWrS_oad      }, //oad列表 1+ 4*15     默认8个   电能表节假日编程事件
    { ActCombWrS_oad                , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_ActCombWrS_oad      }, //oad列表 1+ 4*15     默认8个   电能表有功组合方式编程事件
    { FeeTabWrS_oad                 , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_FeeTabWrS_oad       }, //oad列表 1+ 4*15     默认8个   电能表费率参数表编程事件
    { StepTabWrS_oad                , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_StepTabWrS_oad      }, //oad列表 1+ 4*15     默认8个   电能表阶梯表编程事件
    { SecretKeyWrS_oad              , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_SecretKeyWrS_oad    }, //oad列表 1+ 4*15     默认8个   电能表密钥更新事件
    { ErrPlugCardS_oad              , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_ErrPlugCardS_oad    }, //oad列表 1+ 4*15     默认8个   电能表异常插卡事件
    { RechargeS_oad                 , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_RechargeS_oad       }, //oad列表 1+ 4*15     默认8个   电能表购电记录
    { RefundS_oad                   , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_RefundS_oad         }, //oad列表 1+ 4*15     默认8个   电能表退费记录
    { SwitchErrS_oad                , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_SwitchErrS_oad      }, //oad列表 1+ 4*15     默认8个   电能表负荷开关误动作事件
    { PowerAbnormalS_oad            , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_PowerAbnormalS_oad  }, //oad列表 1+ 4*15     默认8个   电能表电源异常事件
    { RTCErrS_oad                   , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_RTCErrS_oad         }, //oad列表 1+ 4*15     默认8个   电能表时钟故障事件
    { EmuErrS_oad                   , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_EmuErrS_oad         }, //oad列表 1+ 4*15     默认8个   电能表计量芯片故障事件
    { BroadcastTimeS_oad            , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_BroadcastTimeS_oad  }, //oad列表 1+ 4*15     默认8个   广播校时事件
    { ZeroLineErrS_oad              , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_ZeroLineErrS_oad    }, //oad列表 1+ 4*15     默认8个   零线电流异常事件
    //冻结关联对象
    { MinuteFreeze_oad              , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_MinuteFreeze_oad       }, //oad列表 1+ 4*15     默认7个
    { HourFreeze_oad                , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_HourFreeze_oad         }, //oad列表 1+ 4*15
    { DayFreeze_oad                 , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_DayFreeze_oad          }, //oad列表 1+ 4*15
    { BillFreeze_oad                , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_BillFreeze_oad         }, //oad列表 1+ 4*15
    { MonthFreeze_oad               , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_MonthFreeze_oad        }, //oad列表 1+ 4*15
    { SeasonTabCutFreeze_oad        , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_SeasonTabCutFreeze_oad }, //oad列表 1+ 4*15
    { DayTabCutFreeze_oad           , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_DayTabCutFreeze_oad    }, //oad列表 1+ 4*15
    { FeePriceCutFreeze_oad         , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_FeePriceCutFreeze_oad  }, //oad列表 1+ 4*15
    { StepCutFreeze_oad             , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_StepCutFreeze_oad      }, //oad列表 1+ 4*15
    { StepBillFreeze_oad            , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_StepBillFreeze_oad     }, //oad列表 1+ 4*15
    { InstantFreeze_oad             , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_InstantFreeze_oad      }, //oad列表 1+ 4*15
    //上报标识
    { OverCurrentAS_RptFlag         , 0x01,   0x01,  init_Event_ReportFlag_1 },// 上报标识   电能表A相过流事件
    { PowerOffS_RptFlag             , 0x01,   0x01,  init_Event_ReportFlag_3 },// 上报标识   电能表掉电事件            
    { MeterWrS_RptFlag              , 0x01,   0x01,  init_Event_ReportFlag_0 },// 上报标识   电能表编程事件            
    { MeterClrS_RptFlag             , 0x01,   0x01,  init_Event_ReportFlag_0 },// 上报标识   电能表清零事件            
    { EventClrS_RptFlag             , 0x01,   0x01,  init_Event_ReportFlag_0 },// 上报标识   电能表事件清零事件        
    { SetTimeS_RptFlag              , 0x01,   0x01,  init_Event_ReportFlag_0 },// 上报标识   电能表校时事件            
    { DayTabWrS_RptFlag             , 0x01,   0x01,  init_Event_ReportFlag_0 },// 上报标识   电能表时段表编程事件      
    { SeasonTabWrS_RptFlag          , 0x01,   0x01,  init_Event_ReportFlag_0 },// 上报标识   电能表时区表编程事件      
    { WeekTabWrS_RptFlag            , 0x01,   0x01,  init_Event_ReportFlag_0 },// 上报标识   电能表周休日编程事件      
    { BillDayWrS_RptFlag            , 0x01,   0x01,  init_Event_ReportFlag_0 },// 上报标识   电能表结算日编程事件  
    { CoverOpenS_RptFlag            , 0x01,   0x01,  init_Event_ReportFlag_1 },// 上报标识   电能表开盖事件            
    { SwitchOffS_RptFlag            , 0x01,   0x01,  init_Event_ReportFlag_0 },// 上报标识   电能表跳闸事件            
    { SwitchOnS_RptFlag             , 0x01,   0x01,  init_Event_ReportFlag_0 },// 上报标识   电能表合闸事件            
    { HolidayWrS_RptFlag            , 0x01,   0x01,  init_Event_ReportFlag_0 },// 上报标识   电能表节假日编程事件      
    { ActCombWrS_RptFlag            , 0x01,   0x01,  init_Event_ReportFlag_0 },// 上报标识   电能表有功组合方式编程事件
    { FeeTabWrS_RptFlag             , 0x01,   0x01,  init_Event_ReportFlag_0 },// 上报标识   电能表费率参数表编程事件  
    { StepTabWrS_RptFlag            , 0x01,   0x01,  init_Event_ReportFlag_0 },// 上报标识   电能表阶梯表编程事件      
    { SecretKeyWrS_RptFlag          , 0x01,   0x01,  init_Event_ReportFlag_0 },// 上报标识   电能表密钥更新事件 
    { ErrPlugCardS_RptFlag          , 0x01,   0x01,  init_Event_ReportFlag_0 },// 上报标识   电能表异常插卡事件        
    { RechargeS_RptFlag             , 0x01,   0x01,  init_Event_ReportFlag_0 },// 上报标识   电能表购电记录            
    { RefundS_RptFlag               , 0x01,   0x01,  init_Event_ReportFlag_0 },// 上报标识   电能表退费记录  
    { SwitchErrS_RptFlag            , 0x01,   0x01,  init_Event_ReportFlag_0 },// 上报标识   电能表负荷开关误动作事件  
    { PowerAbnormalS_RptFlag        , 0x01,   0x01,  init_Event_ReportFlag_0 },// 上报标识   电能表电源异常事件 
    { RTCErrS_RptFlag               , 0x01,   0x01,  init_Event_ReportFlag_1 },// 上报标识   电能表时钟故障事件 
    { EmuErrS_RptFlag               , 0x01,   0x01,  init_Event_ReportFlag_0 },// 上报标识   电能表计量芯片故障事件
    { BroadcastTimeS_RptFlag        , 0x01,   0x01,  init_Event_ReportFlag_0 },// 上报标识   广播校时事件 
    { ZeroLineErrS_RptFlag          , 0x01,   0x01,  init_Event_ReportFlag_0 },// 上报标识   零线电流异常事件 
     //上报方式
    { OverCurrentAS_RptMode         , 0x01,   0x01,  init_Event_ReportMode_0 },// 上报方式   电能表A相过流事件
    { PowerOffS_RptMode             , 0x01,   0x01,  init_Event_ReportMode_0 },// 上报方式   电能表掉电事件            
    { MeterWrS_RptMode              , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表编程事件            
    { MeterClrS_RptMode             , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表清零事件            
    { EventClrS_RptMode             , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表事件清零事件        
    { SetTimeS_RptMode              , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表校时事件            
    { DayTabWrS_RptMode             , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表时段表编程事件      
    { SeasonTabWrS_RptMode          , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表时区表编程事件      
    { WeekTabWrS_RptMode            , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表周休日编程事件      
    { BillDayWrS_RptMode            , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表结算日编程事件  
    { CoverOpenS_RptMode            , 0x01,   0x01,  init_Event_ReportMode_0 },// 上报方式   电能表开盖事件            
    { SwitchOffS_RptMode            , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表跳闸事件            
    { SwitchOnS_RptMode             , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表合闸事件            
    { HolidayWrS_RptMode            , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表节假日编程事件      
    { ActCombWrS_RptMode            , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表有功组合方式编程事件
    { FeeTabWrS_RptMode             , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表费率参数表编程事件  
    { StepTabWrS_RptMode            , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表阶梯表编程事件      
    { SecretKeyWrS_RptMode          , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表密钥更新事件 
    { ErrPlugCardS_RptMode          , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表异常插卡事件        
    { RechargeS_RptMode             , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表购电记录            
    { RefundS_RptMode               , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表退费记录  
    { SwitchErrS_RptMode            , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表负荷开关误动作事件  
    { PowerAbnormalS_RptMode        , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表电源异常事件 
    { RTCErrS_RptMode               , 0x01,   0x01,  init_Event_ReportMode_0 },// 上报方式   电能表时钟故障事件 
    { EmuErrS_RptMode               , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表计量芯片故障事件
    { BroadcastTimeS_RptMode        , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   广播校时事件 
    { ZeroLineErrS_RptMode          , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   零线电流异常事件 
    { Follow2015_RptMode            , 0x01,   0x01,  init_Event_ReportMode_1 }, //上报方式   2015跟随上报状态字        
    //事件记录序号
    { OverCurrentAS_seq             , 0x01,  4,     0  },//记录序号  电能表A相过流
    { PowerOffS_seq                 , 0x01,  4,     0  },//记录序号  电能表掉电事件            
    { MeterWrS_seq                  , 0x01,  4,     0  },//记录序号  电能表编程事件            
    { MeterClrS_seq                 , 0x01,  4,     0  },//记录序号  电能表清零事件            
    { EventClrS_seq                 , 0x01,  4,     0  },//记录序号  电能表事件清零事件        
    { SetTimeS_seq                  , 0x01,  4,     0  },//记录序号  电能表校时事件            
    { DayTabWrS_seq                 , 0x01,  4,     0  },//记录序号  电能表时段表编程事件      
    { SeasonTabWrS_seq              , 0x01,  4,     0  },//记录序号  电能表时区表编程事件      
    { WeekTabWrS_seq                , 0x01,  4,     0  },//记录序号  电能表周休日编程事件      
    { BillDayWrS_seq                , 0x01,  4,     0  },//记录序号  电能表结算日编程事件  
    { CoverOpenS_seq                , 0x01,  4,     0  },//记录序号  电能表开盖事件            
    { SwitchOffS_seq                , 0x01,  4,     0  },//记录序号  电能表跳闸事件            
    { SwitchOnS_seq                 , 0x01,  4,     0  },//记录序号  电能表合闸事件            
    { HolidayWrS_seq                , 0x01,  4,     0  },//记录序号  电能表节假日编程事件      
    { ActCombWrS_seq                , 0x01,  4,     0  },//记录序号  电能表有功组合方式编程事件
    { FeeTabWrS_seq                 , 0x01,  4,     0  },//记录序号  电能表费率参数表编程事件  
    { StepTabWrS_seq                , 0x01,  4,     0  },//记录序号  电能表阶梯表编程事件      
    { SecretKeyWrS_seq              , 0x01,  4,     0  },//记录序号  电能表密钥更新事件 
    { ErrPlugCardS_seq              , 0x01,  4,     0  },//记录序号  电能表异常插卡事件        
    { RechargeS_seq                 , 0x01,  4,     0  },//记录序号  电能表购电记录            
    { RefundS_seq                   , 0x01,  4,     0  },//记录序号  电能表退费记录  
    { SwitchErrS_seq                , 0x01,  4,     0  },//记录序号  电能表负荷开关误动作事件  
    { PowerAbnormalS_seq            , 0x01,  4,     0  },//记录序号  电能表电源异常事件 
    { RTCErrS_seq                   , 0x01,  4,     0  },//记录序号  电能表时钟故障事件 
    { EmuErrS_seq                   , 0x01,  4,     0  },//记录序号  电能表计量芯片故障事件
    { BroadcastTimeS_seq            , 0x01,  4,     0  },//记录序号  广播校时事件 
    { ZeroLineErrS_seq              , 0x01,  4,     0  },//记录序号  零线电流异常事件  
    { MeterWr645S_seq               , 0x01,  4,     0  },//记录序号  电能表编程事件645            

    
     //冻结记录序号                                                                 
    { MinuteFreeze1_seq             , 0x01,  4,0   },//分钟冻结记录方案1 记录序号
    { MinuteFreeze2_seq             , 0x01,  4,0   },//分钟冻结记录方案2 记录序号
    { MinuteFreeze3_seq             , 0x01,  4,0   },//分钟冻结记录方案3 记录序号
    { MinuteFreeze4_seq             , 0x01,  4,0   },//分钟冻结记录方案4 记录序号
    { MinuteFreeze5_seq             , 0x01,  4,0   },//分钟冻结记录方案5 记录序号
    { MinuteFreeze6_seq             , 0x01,  4,0   },//分钟冻结记录方案6 记录序号
    { MinuteFreeze7_seq             , 0x01,  4,0   },//分钟冻结记录方案7 记录序号
    { MinuteFreeze8_seq             , 0x01,  4,0   },//分钟冻结记录方案8 记录序号
    { HourFreeze_seq                , 0x01,  4,0   },//小时冻结  记录序号
    { DayFreeze_seq                 , 0x01,  4,0   },//日冻结    记录序号
    { BillFreeze_seq                , 0x01,  4,0   },//结算日冻结      记录序号
    { MonthFreeze_seq               , 0x01,  4,0   },//月冻结    记录序号
    { SeasonTabCutFreeze_seq        , 0x01,  4,0   },//时区表切换冻结冻结    记录序号
    { DayTabCutFreeze_seq           , 0x01,  4,0   },//日时段表切换冻结冻结    记录序号
    { FeePriceCutFreeze_seq         , 0x01,  4,0   },//费率电价切换冻结冻结    记录序号
    { StepCutFreeze_seq             , 0x01,  4,0   },//阶梯切换冻结冻结    记录序号
    { StepBillFreeze_seq            , 0x01,  4,0   },//阶梯结算冻结冻结    记录序号
    { InstantFreeze_seq             , 0x01,  4,0   },//瞬时冻结冻结    记录序号                                            
    //冻结周期                       
    { MinuteFreeze_period           , 0x01, 24, init_MinuteFreeze_period       }, //分钟冻结 周期   3*8  
    { HourFreeze_period             , 0x01,  3, init_HourFreeze_period         }, //小时冻结冻结 周期   3 
    { DayFreeze_period              , 0x01,  3, init_DayFreeze_period          }, //日冻结冻结 周期   3 
    { BillFreeze_period             , 0x01,  3, init_BillFreeze_period         }, //结算日冻结冻结 周期   3 
    { MonthFreeze_period            , 0x01,  3, init_MonthFreeze_period        }, //月冻结冻结 周期   3 
    { SeasonTabCutFreeze_period     , 0x01,  3, init_SeasonTabCutFreeze_period }, //时区表切换冻结冻结 周期   3 
    { DayTabCutFreeze_period        , 0x01,  3, init_DayTabCutFreeze_period    }, //日时段表切换冻结冻结 周期   3 
    { FeePriceCutFreeze_period      , 0x01,  3, init_FeePriceCutFreeze_period  }, //费率电价切换冻结冻结 周期   3 
    { StepCutFreeze_period          , 0x01,  3, init_StepCutFreeze_period      }, //阶梯切换冻结冻结 周期   3 
    { StepBillFreeze_period         , 0x01,  3, init_StepBillFreeze_period     }, //阶梯结算冻结冻结 周期   3 
    { InstantFreeze_period          , 0x01,  3, init_InstantFreeze_period      }, //瞬时冻结冻结 周期   3                                      
    //冻结深度                    
    { MinuteFreeze_depth            , 0x01, ND_MINUTE_FREEZE_DEPTH_BYTES, init_MinuteFreeze_depth       }, //分钟冻结 深度     2*15
    { HourFreeze_depth              , 0x01,  2, init_HourFreeze_depth         }, //分钟冻结 深度     2   
    { DayFreeze_depth               , 0x01,  2, init_DayFreeze_depth          }, //分钟冻结 深度     2   
    { BillFreeze_depth              , 0x01,  2, init_BillFreeze_depth         }, //分钟冻结 深度     2   
    { MonthFreeze_depth             , 0x01,  2, init_MonthFreeze_depth        }, //分钟冻结 深度     2   
    { SeasonTabCutFreeze_depth      , 0x01,  2, init_SeasonTabCutFreeze_depth }, //分钟冻结 深度     2   
    { DayTabCutFreeze_depth         , 0x01,  2, init_DayTabCutFreeze_depth    }, //分钟冻结 深度     2   
    { FeePriceCutFreeze_depth       , 0x01,  2, init_FeePriceCutFreeze_depth  }, //分钟冻结 深度     2   
    { StepCutFreeze_depth           , 0x01,  2, init_StepCutFreeze_depth      }, //分钟冻结 深度     2   
    { StepBillFreeze_depth          , 0x01,  2, init_StepBillFreeze_depth     }, //分钟冻结 深度     2   
    { InstantFreeze_depth           , 0x01,  2, init_InstantFreeze_depth      }, //分钟冻结 深度     2   
    //记录数据中间缓存
    { EventClr_List                 , 0x01,  7, 0 }, //事件清零列表  array OMD   事件清零事件记录用 
    { SwitchErr_State               , 0x01, 10, 0 }, //负荷开关误动作状态040A0130160?16001600 
    { BeforSetT_Time                , 0x01,  7, 0 }, //校时前时间 秒 分 时 日 月 年(2字节)
    { AfterSetT_Time                , 0x01,  7, 0 }, //校时后时间 秒 分 时 日 月 年(2字节)
    { MeterWr_List                  , 0x01, 52, 0 }, //编程对象列表  array OAD    
    { BeforSet_SeasonT              , 0x01, ND_BEFOR_SET_SEASON_T_BYTES, init_BeforSet_SeasonT }, //编程前备用套时区  array num 14*8
    { Set_DayTab_Oad                , 0x01,  5, 0 }, //编程时段表对象          
    { BeforSet_DayTab               , 0x01,114, 0 }, //编程前备用套时段表  array num 14*8  
    { BeforSet_WeekTab              , 0x01,  2, 0 }, //编程前周休日时段表号   
    { Set_Holiday_Oad               , 0x01,  5, 0 }, //编程时节假日对象         
    { BeforSet_Holiday              , 0x01, 10, 0 }, //编程前节假日
    { BeforSet_Balance              , 0x01, 20, 0 }, //编程前结算日
    { BeforSet_ActCom               , 0x01,  3, 0 }, //编程前有功组合特征字
    { LastBillingTime               , 0x01,  6, 0 }, //最近一次结算时间 YYMMDDhhmmss   
    { LastDayFreezTime              , 0x01,  6, 0 }, //最近一次日冻结时间 YYMMDDhhmmss           
    { LastBroadcastTimeERR          , 0x01,  3, 0 }, //最近一次广播校时引起时钟故障 年月日       
    { BeforSet_KeyVer               , 0x01, 18, 0 }, //最近一次广播校时引起时钟故障 年月日       
    { ResetCount                    , 0x01,  4, 0 }, //复位次数   
    { PDTime_Frez                   , 0x01,  4, 0 }, //最近一次未补冻结的停电时间             
    
    { Report3320_EnableList         , 0x01 ,     161  , 0                           }, // 3320 上报使能列表  1 + 2*80         
    { Report3320_OADList1           , 0x01 ,     241  , 0                           }, // 3320 oad上报列表   1 + 4*60     //红外
    { Report3320_OADList2           , 0x01 ,     241  , 0                           }, // 3320 oad上报列表   1 + 4*60     //rs485-1
    { Report3320_OADList3           , 0x01 ,     241  , 0                           }, // 3320 oad上报列表   1 + 4*60     //PLC  
    { Report3320_OADList4           , 0x01 ,     241  , 0                           }, // 3320 oad上报列表   1 + 4*60     //rs485-2
    { ActReport_Info                , 0x01 ,     4    , 0                           }, // ----未使用 主动上报 停电下缓存信息  2 + 1 + 1   主动上报标志（2） + 3320上报次数（1）+2015上报次数（1）                                                                                      
    { MinFrez_Sectors               , 0x01 ,     18   , 0                           }, //分钟冻结各方案的扇区偏移 9*2     ram也存一份                                              
    { SecurityMode_En               , 0x01 ,     1    , init_SecurityMode_En        }, //安全模式参数使能0-dis   1-en
    { SecurityMode_EXData           , 0x01 ,     ND_SECURITY_MODE_EXDATA_BYTES  , init_SecurityMode_EXData    }, //显式安全模式参数缓存
    { AutoDisplayList               , 0x64 ,     2    , init_AutoDisplayList        }, //100屏*2字节
    { KeyDisplayList                , 0x64 ,     2    , init_KeyDisplayList         }, //100屏*2字节

    //4XXX                                  
//  { Comm_Number                   , 0x01 ,     6,     init_Comm_Number            }, //表地址
//  { Meter_Number                  , 0x01 ,     6,     init_Meter_Number           }, //表号
    { User_Number                   , 0x01 ,     6    , init_User_Number            }, //客户编号
    { Meter_Num                     , 0x01 ,     1    , init_Meter_Num              }, //计量元件数
    { SeasonTable_Changetime        , 0x01 ,     7    , init_SeasonTable_Changetime }, //两套时区切换时间
    { DayTable_Changetime           , 0x01 ,     7    , init_SeasonTable_Changetime }, //两套时段切换时间
    { SeasonDay_Para                , 0x05 ,     1    , init_SeasonDay_Para         }, //时区时段参数（年时区数、日时段表数、日时段数、费率数、公共假日数）
    { SecretKey_Num                 , 0x01 ,     1    , init_SecretKey_Num          }, //秘钥总条数
    { HoliDay_Table                 , 0x14 ,     6    , init_HoliDay_Table          }, //公共假日表，20张，每张6字节
    { Weekend                       , 0x01 ,     1    , init_Weekend                }, //周休日特征字
    { WeekendFee                    , 0x01 ,     1    , init_WeekendFee             }, //周休日采用费率号
    { Season_Table0                 , 0x0E ,     3    , init_Season_Table0          }, //当前套时区表，≤14
    { Season_Table1                 , 0x0E ,     3    , init_Season_Table0          }, //备用套时区表，≤14
    { Day_Table00                   , 0x08 ,     42   , init_Day_Table00            }, //当前套日时段表数据
    { Day_Table10                   , 0x08 ,     42   , init_Day_Table00            }, //备用套日时段表数据
    { Meter_CT                      , 0x01 ,     4    , init_Meter_CT               }, //CT
    { Meter_PT                      , 0x01 ,     4    , init_Meter_PT               }, //PT
    { Pulse_Width                   , 0x01 ,     1    , init_Pulse_Width            }, //脉冲宽度
    { ASCII_AssetsMan               , 0x01 ,     32   , init_ASCII_AssetsMan        }, //资产管理编码
    { ASCII_Un                      , 0x01 ,     6    , init_ASCII_Un               }, //额定电压
    { ASCII_Imin                    , 0x01 ,     6    , init_ASCII_Imin             }, //最小电流
    { ASCII_Itr                     , 0x01 ,     6    , init_ASCII_Itr              }, //转折电流
    { ASCII_Ib                      , 0x01 ,     6    , init_ASCII_Ib               }, //额定电流
    { ASCII_Imax                    , 0x01 ,     6    , init_ASCII_Imax             }, //最大电流
    { ASCII_AccuracyClass1          , 0x01 ,     4    , init_ASCII_AccuracyClass1   }, //有功准确度等级
    { Meter_Const1                  , 0x01 ,     4    , init_Meter_Const1           }, //有功脉冲常数
    { ASCII_MeterType               , 0x01 ,     32   , init_ASCII_MeterType        }, //电能表型号
    { MeterRunWord                  , 0x01 ,     1    , init_MeterRunWord           }, //电能表运行特征字
    { SoftWareNo                    , 0x01 ,     16   , init_SoftWareNo             }, //软件备案号
//    { Measure_Mode                  , 0x01 ,     1    , init_Measure_Mode           }, //有功组合特征字
    { Balance_Time                  , 0x03 ,     2    , init_Balance_Time           }, //结算日
    { Meter_Password                , 0x01 ,     8    , init_Meter_Password         }, //应用连接密码
    { Meter_Location1               , 0x01 ,     10   , init_Meter_Location1        }, //设备地理位置经度
    { Meter_Location2               , 0x01 ,     10   , init_Meter_Location2        }, //设备地理位置纬度
    { Meter_Location3               , 0x01 ,     5    , init_Meter_Location3        }, //设备地理位置高度
	
    { Device_descriptor             , 0x01 ,     32   , init_Device_descriptor      }, //设备描述符
                                                
    { Factory_No                    , 0x01 ,     4    , init_Factory_No             }, //厂家代码
    { Version_SoftWare              , 0x01 ,     4    , init_Version_SoftWare       }, //软件版本
    { Date_SoftWare                 , 0x01 ,     6    , init_Date_SoftWare          }, //软件版本日期
    { Version_HardWare              , 0x01 ,     4    , init_Version_HardWare       }, //硬件版本
    { Date_HardWare                 , 0x01 ,     6    , init_Date_HardWare          }, //硬件版本日期
    { Extend_Info                   , 0x01 ,     8    , init_Extend_Info            }, //扩展信息
                                                
    { Produced_Date                 , 0x01 ,     10   , init_Produced_Date          }, //生产日期
    { Subset_List                   , 0x01 ,     1    , init_Subset_List            }, //子设备列表(num+2*oi)
    { Protocol_List                 , 0x01 ,   	 ND_PROTOCOL_LIST_BYTES   , init_Protocol_List          }, //协议列表
    { FollowReport_en               , 0x01 ,     1    , init_FollowReport_en        }, //允许跟随上报
    { ActiveReport_en               , 0x01 ,     1    , init_ActiveReport_en        }, //允许主动上报
    { Comm_Master_en                , 0x01 ,     1    , init_Comm_Master_en         }, //允许与主站通讯
    { Report_channel                , 0x01 ,     ND_REPORT_CHANNEL_BYTES   , init_Report_channel         }, //上报通道
                                                
    { ImaxProtectValue              , 0x01 ,     4    , init_ImaxProtectValue       }, //继电器拉闸电流门限值
    { ImaxProtectTime               , 0x01 ,     2    , init_ImaxProtectTime        }, //超电流门限保护延时时间
    { IrAuthenTime                  , 0x01 ,     4    , init_IrAuthenTime           }, //红外认证时效
    { AuthMeth                      , 0x01 ,     1    , 0                           }, //连接认证机制
    { Bat_UseTime                   , 0x01 ,     4    , 0                           }, //电池使用时间
    { Pstart_En                     , 0x01 ,     1    , init_Pstart_En              }, //防潜功能开关，AA关闭防潜功能，其他值打开防潜功能
    { Blt_Alarm_Byte                , 0x01 ,     4    , init_Blt_Alarm_Byte         }, //背光报警配置字

    { ToupriceTable_Changetime      , 0x01 ,     7    , init_SeasonTable_Changetime }, //两套分时费率切换时间
    { StepZone_Changetime           , 0x01 ,     7    , init_SeasonTable_Changetime }, //两套阶梯切换时间
    { Alarm_Credit1                 , 0x01 ,     4    , init_Alarm_Credit1          }, //报警金额1
    { Alarm_Credit2                 , 0x01 ,     4    , init_Alarm_Credit2          }, //报警金额2
    { HourFroze_StartTime           , 0x01 ,     5    , init_HourFroze_StartTime    }, //整点冻结起始时间
    { HourFroze_Inv                 , 0x01 ,     1    , init_HourFroze_Inv          }, //整点冻结间隔时间
    { DayFroze_Time                 , 0x01 ,     2    , init_DayFroze_Time          }, //日冻结时间
    { Remote_RelayOffTime           , 0x01 ,     2    , init_Remote_RelayOffTime    }, //跳闸延时时间
    { ReportRstTime                 , 0x01 ,     1    , init_ReportRstTime          }, //主动上报状态字自动复位延时时间
    { Step_Num                      , 0x01 ,     1    , init_Step_Num               }, //阶梯数
    { ASCII_ptl645_Version          , 0x01 ,     16   , init_ASCII_ptl645_Version   }, //645协议版本号
    { ASCII_SoftWareNo              , 0x01 ,     32   , init_ASCII_SoftWareNo       }, //软件版本号
    { ASCII_HardWareNo              , 0x01 ,     32   , init_ASCII_HardWareNo       }, //硬件版本号
    { ASCII_Factor                  , 0x01 ,     32   , init_ASCII_Factor           }, //
    { SoftWareNo_645                , 0x01 ,     8    , init_SoftWareNo_645         }, //软件备案号
    { LoadRec_Mode                  , 0x01 ,     1    , init_LoadRec_Mode           }, //负荷记录模式字
    { TimeFroze_Mode                , 0x01 ,     1    , init_TimeFroze_Mode         }, //定时冻结模式字
    { InsFroze_Mode                 , 0x01 ,     1    , init_InsFroze_Mode          }, //瞬时冻结模式字
    { AppointFroze_Mode             , 0x01 ,     1    , init_AppointFroze_Mode      }, //约定冻结模式字
    { HourFroze_Mode                , 0x01 ,     1    , init_HourFroze_Mode         }, //整点冻结模式字
    { DayFroze_Mode                 , 0x01 ,     1    , init_DayFroze_Mode          }, //日冻结模式字
    { LoadRec_Time                  , 0x01 ,     4    , init_LoadRec_Time           }, //负荷记录起始时间
    { LoadRec_Inv1                  , 0x01 ,     2    , init_LoadRec_Inv1           }, //第1类负荷记录间隔时间
    { LoadRec_Inv2                  , 0x01 ,     2    , init_LoadRec_Inv2           }, //第2类负荷记录间隔时间
    { LoadRec_Inv3                  , 0x01 ,     2    , init_LoadRec_Inv3           }, //第3类负荷记录间隔时间
    { LoadRec_Inv4                  , 0x01 ,     2    , init_LoadRec_Inv4           }, //第4类负荷记录间隔时间
	
    { Meter_02Password              , 0x01 ,     4    , init_Meter_02Password       }, //02级密码
    { Meter_04Password              , 0x01 ,     4    , init_Meter_04Password       }, //04级密码

    { MeterWr645_List               , 0x01,      52   , 0                           }, //编程对象列表  645  (格式同698array OAD)  

    { AuthTime_DL645                , 0x01 ,     2    , init_AuthTime_DL645         }, // 身份认证时效
    { report_stat_645_E             , 0x01 ,   108    , 0                           }, // 645上报状态字E2p地址
    { Produced_Date645              , 0x01 ,     10   , init_Produced_Date645       }, // 645生产日期

    { ParaInitFinish_Flag           , 0x01 ,     4    , init_ParaInitFinish_Flag    }, // 参数初始化完成标志 5555AAAA
    

     
#else
    {0}
#endif
};

//带备份区   mbase_block_parameter_1
const  parameter_item_t  parameter_item_1[] =
{
    //升级  //绝对地址 0 //待调整
    { UPGRADE_PARA_INFO ,       1  ,        60  ,   0 },   //升级参数信息  60字节
    { UPGRADE_RESET_FLAG,       1  ,        4   ,   0 },   //升级复位标志4字节
    
    /***************** 计量相关 *****************/
    { Heat_Value_10L    ,       1  ,        30   ,   0 },   //1.0L自热补偿
    { Heat_Value_05L    ,       1  ,        30   ,   0 },   //0.5L自热补偿

    { Un_Cmp_Value      ,       1   ,       8   ,   0 },    //80%Un 90%Un 110%Un 115%Un补偿
    { ADJ_Pgain0        ,       1   ,       8   ,   0 },    //火线校表参数（功率增益、功率偏移、电流偏移、相位补偿）4*2=8
    { ADJ_Pgain1        ,       1   ,       8   ,   0 },    //零线校表参数（功率增益、功率偏移、电流偏移、相位补偿）4*2=8
    { ADJ_Other         ,       1   ,       4   ,   0 },    //计量其他参数（启动阀值、HFconst）1 + 2 = 3
    { ADJ_K             ,       1   ,       16  ,   0 },    //Kp Ku Ki 零线K系数 4*4 = 16 
    { Heat_Cmp_Value    ,       1   ,       2   ,   0 },    //自热补偿（硬件）
    { Meter_Type        ,       1   ,       2   ,   0 },    //电表型号
    { EC_SaveDiff_E     ,       1   ,       2   ,   init_EC_SaveDiff_E },    //电能定量保存阈值hex       --0.01kwh  

    { Energy_block      ,       1   ,       160 ,   0 },    //电能块 保存区 (含ram中的校验)
    { UseEnergy_block   ,       1   ,       12  ,   0 },    //电能块 保存区 (含ram中的校验)







};


int16_t supply_parameter_info(void *instance, uint16_t id, uint32_t* addr, uint32_t* size,uint32_t *offset)
{
    uint16_t i;

    POINTER_EMPTY(addr);
    *addr = 0x00;

    for (i = 0; i < sizeof(parameter_item) / sizeof(parameter_item[0]); i++)
    {        
        if ((parameter_item[i].paramerer_index + (parameter_item[i].same - 0x01) >= id) && 
            (parameter_item[i].paramerer_index <= id))
        {
            POINTER_EMPTY(size);
            *size = parameter_item[i].same * parameter_item[i].len + 0x02;
            
            POINTER_EMPTY(offset);
            *offset = (id - parameter_item[i].paramerer_index) * parameter_item[i].len;

            return 1;
        }
        *addr += parameter_item[i].len * parameter_item[i].same + 0x02;  //加两个字节的校验码；
    }
    *addr = 0x00;
    return -1;
}

int16_t supply_parameter_1_info(void *instance, uint16_t id, uint32_t* addr, uint32_t* size,uint32_t *offset)
{
    uint16_t i;

    POINTER_EMPTY(addr);
    *addr = 0x00;

    for (i = 0; i < sizeof(parameter_item_1) / sizeof(parameter_item_1[0]); i++)
    {        
        if ((parameter_item_1[i].paramerer_index + (parameter_item_1[i].same - 0x01) >= id) && 
            (parameter_item_1[i].paramerer_index <= id))
        {
            POINTER_EMPTY(size);
            *size = parameter_item_1[i].same * parameter_item_1[i].len + 0x02;
            
            POINTER_EMPTY(offset);
            *offset = (id - parameter_item_1[i].paramerer_index) * parameter_item_1[i].len;

            return 1;
        }
        *addr += parameter_item_1[i].len * parameter_item_1[i].same + 0x02;  //加两个字节的校验码；
    }
    *addr = 0x00;
    return -1;
}

int16_t supply_event_info(void *instance, uint16_t event_flag, uint32_t* addr, uint32_t* size, uint32_t* depth)
{
    uint16_t i;

    POINTER_EMPTY(addr);
    *addr = 0x00;
    for (i = 0; i < sizeof(record_item) / sizeof(record_item[0]); i++)
    {
        
        if ((event_flag == record_item[i].event_flag_id_start) || 
            (event_flag == record_item[i].event_flag_id_end))
        {
            POINTER_EMPTY(size);
            *size = record_item[i].len;

            POINTER_EMPTY(depth); 
            *depth = record_item[i].max_depth;

            return 1;
        }
        *addr += record_item[i].len;
    }
    *addr = 0x00;
    return -1;
}

int16_t supply_event_flash_1_info(void *instance, uint16_t event_flag, uint32_t* addr, uint32_t* size, uint32_t* depth)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint16_t i;
    uint32_t addr_index;
    uint16_t sector_size[9] = { 0 };
    uint8_t tempbuf[2*8] = { 0 };
    int ret;
    addr_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + MinFrez_Sectors); //待调整  可优化到ram
    ret = nd_get_index_port(port, addr_index, (uint8_t*)&sector_size[0], 18);
    if (ret < 0)
    {
        memset(&sector_size[0], 0, sizeof(sector_size));
    }

    addr_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + MinuteFreeze_depth);//待调整  可优化到ram
    ret = nd_get_index_port(port, addr_index, (uint8_t*)&tempbuf[0], 16);
    if (ret < 0)
    {
        memset(&tempbuf[0], 0, sizeof(tempbuf));
    }

    POINTER_EMPTY(addr);
    *addr = 0x00;
    for (i = 0; i < sizeof(record_item_1) / sizeof(record_item_1[0]); i++)
    {
        *addr = sector_size[i] * 4096;//record_item_1[i].len;
        if ((event_flag == record_item_1[i].event_flag_id_start) ||
            (event_flag == record_item_1[i].event_flag_id_end))
        {
            POINTER_EMPTY(addr);

            //*size = record_item_1[i].len;
            if (sector_size[i + 1] > sector_size[i])
            {
                *size = (sector_size[i + 1] - sector_size[i]) * 4096;
            }
            else
            {
                *size = 0x00;
            }
            
            POINTER_EMPTY(depth);
            //*depth = record_item_1[i].max_depth;
            *depth = buf_to_uint16_msb(&tempbuf[2 * i]);

            return 1;
        }
        
    }
    *addr = 0x00;
    return -1;
}

int16_t supply_event_flash_2_info(void *instance, uint16_t event_flag, uint32_t* addr, uint32_t* size, uint32_t* depth)
{
    uint16_t i;

    POINTER_EMPTY(addr);
    *addr = 0x00;
    for (i = 0; i < sizeof(record_item_2) / sizeof(record_item_2[0]); i++)
    {
        
        if ((event_flag == record_item_2[i].event_flag_id_start) ||
            (event_flag == record_item_2[i].event_flag_id_end))
        {
            POINTER_EMPTY(addr);
            *size = record_item_2[i].len;

            POINTER_EMPTY(depth);
            *depth = record_item_2[i].max_depth;

            return 1;
        }
        *addr += record_item_2[i].len;
    }
    *addr = 0x00;
    return -1;
}
//快照记录头类型
// 冻结记录头
const uint32_t record_head_freez[] = {2, 0x20230200, 0x20210200 };

// 标准事件记录头   事件记录序号、事件发生时间、事件结束时间、时间发生源、事件上报状态
const uint32_t record_head_t0[] = {5, 0x20220200, 0x201E0200, 0x20200200, 0x20240200, 0x33000200};

// 分项事件记录头    事件记录序号、事件发生时间、事件结束时间、事件上报状态
const uint32_t record_head_t1[] = {4, 0x20220200, 0x201E0200, 0x20200200, 0x33000200};
// 其他事件记录头种类 待添加

//
//const uint32_t record_head_t2[] = {  };

// 事件清零事件记录头   事件记录序号、事件发生时间、事件结束时间、时间发生源、事件上报状态 、事件清零列表
const uint32_t record_head_t3[] = { 6, 0x20220200, 0x201E0200, 0x20200200, 0x20240200, 0x33000200, 0x330C0206 };

// 编程记录事件记录头  事件记录序号、事件发生时间、事件结束时间、时间发生源、事件上报状态 、编程对象列表
const uint32_t record_head_t4[] = { 6, 0x20220200, 0x201E0200, 0x20200200, 0x20240200, 0x33000200, 0x33020206 };

// 时段表编程事件记录头  事件记录序号、事件发生时间、事件结束时间、时间发生源、事件上报状态 、编程时段表对象、编程前时段表
const uint32_t record_head_t5[] = { 7, 0x20220200, 0x201E0200, 0x20200200, 0x20240200, 0x33000200, 0x33140206, 0x33140207 };

// 节假日编程事件记录头  事件记录序号、事件发生时间、事件结束时间、时间发生源、事件上报状态 、编程节假日对象、编程前节假日内容
const uint32_t record_head_t6[] = { 7, 0x20220200, 0x201E0200, 0x20200200, 0x20240200, 0x33000200, 0x33150206, 0x33150207 };

// 异常插卡事件记录单元    事件记录序号、事件发生时间、事件结束时间、时间发生源、事件上报状态 、卡序列号	octet-string、插卡错误信息字	unsigned、插卡操作命令头	octet-string、插卡错误响应状态  long-unsigned
const uint32_t record_head_t7[] = { 9, 0x20220200, 0x201E0200, 0x20200200, 0x20240200, 0x33000200,    0x33100206, 0x33100207, 0x33100208, 0x33100209 };

// 退费事件记录记录头  事件记录序号、事件发生时间、事件结束时间、时间发生源、事件上报状态 、退费金额
const uint32_t record_head_t8[] = { 6, 0x20220200, 0x201E0200, 0x20200200, 0x20240200, 0x33000200, 0x33110206 };


// 645编程记录事件记录头  事件记录序号、事件发生时间、事件结束时间、时间发生源、事件上报状态 、编程对象列表645、 操作者代码
const uint32_t record_head_t9[] = { 7, 0x20220200, 0x201E0200, 0x20200200, 0x20240200, 0x33000200, 0xFFFE0000, 0xFFFE0001 };




//远程OI 
const uint16_t fr698_remote_oi[] = 
{
    0x301F,	
    0x3020,	
    0x302B,	
    0x8000,	
    0x8001,	
    0x8002,	
    0xF205,	
};

//本地OI




//1 有效，-DAR_OBJECT_UNDEF 无效        //此函数内部 不能调  resource map
// 通过oad 获取 事件相关的存储地址信息


/* The record catalog is generated (object/generated/nd_obj_record_table.inc)
 * and resolved by nd_obj_record; this is the app/645-facing compatibility
 * shape of the same data. */
int get_record_id_info(void *instance, uint32_t oad,
                       struct record_storage_id_info_t *info)
{
    const nd_obj_record_t *record;
    nd_obj_record_addr_t addr;

    if (!nd_mb_valid(instance)) {
        return -1;
    }
    memset((uint8_t *)info, 0, sizeof(*info));
    record = nd_obj_record_find(oad);
    if (record == NULL || nd_obj_record_resolve(oad, &addr) < 0) {
        return -1;
    }
    info->save_index = addr.save;
    info->sequence_index = addr.seq;
    info->capture_index = addr.capture;
    info->period_index = addr.period;
    info->depth_index = addr.depth;
    info->capture_len = record->capture_len;
    info->period_len = record->period_len;
    info->depth_len = record->depth_len;
    info->rpt_flag = addr.report_flag;
    info->rpt_mode = addr.report_mode;
    info->acc_time = nd_obj_record_acc_time(instance, record);
    info->record_head = record->record_head;
    return 1;
}

// 通过oad 获取 事件rcsd
// mode = 1，获取记录头；   mode=2，获取配置关联对象， mode = 3，获取所有关联对象
int get_capture_list(void *instance, uint32_t oad, uint32_t *rcsd_list, uint8_t mode)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t i, num;
    uint32_t *p = (rcsd_list + 1);
    uint32_t rcsd_num = 0;
    uint8_t tempbuf[(REQ_RCSD_MAXNUM + 10)*4];//  读取e2p关联对象缓存
    uint8_t schemNo = get_OAD_Schem(oad);
    struct record_storage_id_info_t info;
    int ret = get_record_id_info(instance, (oad&0xFFFF1FFF), &info);
    
    if (ret < 0)
    {
        return -DAR_OBJECT_NOT_EXIST;
    }
   
    if(mode & 0x01)
    {
        if (info.record_head != NULL)
        {
            num = info.record_head[0];
            
            if (info.record_head[0] > REQ_RCSD_MAXNUM)
            {
                return -1;
            }
            
            for(i = 0; i < num; i++)
            {
                memcpy(p, (info.record_head+1+i), 4);
                if((oad&0xFFFF0000) == 0x50020000) 
                {
                    *p = ((*p)|(oad&0x0000E000)); // 分钟冻结 记录头 先加方案号
                }
                p++;
                rcsd_num += 1;
            }
        }
    }

    if(mode & 0x02)
    {
        nd_get_index_port(port, info.capture_index, &tempbuf[0], sizeof(tempbuf));
        num = tempbuf[0];
        if (num > REQ_RCSD_MAXNUM)
        {
            *rcsd_list =  rcsd_num; // 记录头
            return -1;
        }

        for(i = 0; i < num; i++)
        {
            if (((oad&0xFFFF0000) == 0x50020000) && (schemNo != get_OAD_Schem( buf_to_uint32_msb(tempbuf+1+4*i)))) //分钟冻结特殊处理
            {
                continue;
            }
            mem_swap_cpy(p, (tempbuf+1+4*i), 4);
            p++;
            rcsd_num += 1;
        }
     }  
    *rcsd_list =  rcsd_num;
    
    return 1;
}



// data_time_s 转4字节
int fc_fun_01(void *instance, uint32_t oad_req, uint32_t oad_src, uint8_t *des, uint8_t* src, enum format_conversion_mode mode, struct format_conversion_t *fc)
{
    uint32_t temp;
    uint8_t *p = des;

    //tag 处理
    *p++ = *src++;
    if (mode == RFC_WRITE)
    {
        temp = dt_buf_to_second(src);
        p += uint32_to_buf_msb(temp, p);
    }
    else if (mode == RFC_READ)
    {
        temp = buf_to_uint32_msb(src);
        p += second_to_dt_buf(temp, p);  
    }
    return (p - des);
}

// 编程列表  按解析取数据长度
int fc_fun_02(void *instance, uint32_t oad_req, uint32_t oad_src, uint8_t *des, uint8_t* src, enum format_conversion_mode mode, struct format_conversion_t *fc)
{
    uint16_t decode_len = 0;
    uint8_t *p = des;
    uint8_t num = 0;
    
    if (mode == RFC_WRITE)
    {
        ndv_memcopy(des, src, 52);
        p += 52;
    }
    else if (mode == RFC_READ)
    {
        num = *(src+1);
        decode_len = 5*num + 2;
        
        if (decode_len > 52)
        {
            decode_len = 0;
        }
        ndv_memcopy(des, src, decode_len);
        p += decode_len;
    }
    return (p - des);
}

// 按解析取数据长度
int fc_fun_03(void *instance, uint32_t oad_req, uint32_t oad_src, uint8_t *des, uint8_t* src, enum format_conversion_mode mode, struct format_conversion_t *fc)
{
    uint16_t decode_len = 0;
    uint8_t *p = des;
    //uint8_t num = 0;


    if (mode == RFC_GET_ORIGINAL_LEN)
    {
        return axdr_get_len(src, fc->store_len);
    }
    /*    
        else if (mode == RFC_GET_STORE_LEN) 
        {
            
        }
    */
    if (mode == RFC_WRITE)
    {
        if (fc->store_len != 0xFFFF)
        {
            ndv_memcopy(des, src, fc->store_len);
            p += fc->store_len;
        }
    }
    else if (mode == RFC_READ)
    {
        decode_len = axdr_get_len(src, fc->store_len);

        if (decode_len > fc->store_len)
        {
            decode_len = 0;
        }
        ndv_memcopy(des, src, decode_len);
        p += decode_len;
    }
    return (p - des);
}

//电压块 支持单个电压读取
int fc_fun_04(void *instance, uint32_t oad_req, uint32_t oad_src, uint8_t *des, uint8_t* src, enum format_conversion_mode mode, struct format_conversion_t *fc)
{
    uint16_t decode_len = 0, len = 0;
    uint8_t *p = des;
    //uint8_t num = 0;
    uint8_t index;
    
    index = get_OAD_Index(oad_req);

    if (mode == RFC_GET_ORIGINAL_LEN) 
    {
        if (index == 0)
        {
            len = 5;
        }
        else
        {
            len = 3;
        }
        return len;
    }
    /*    
        else if (mode == RFC_GET_STORE_LEN) //单相
        {
            
        }
    */

    else if (mode == RFC_WRITE)
    {
        if (index == 0)
        {
            src++;//array
            src++;
            src++;
            ndv_memcopy(des, src, 2);
            p += 2;

        }
        else if (index == 1)
        {
            src++;
            ndv_memcopy(des, src, 2);
            p += 2;

        }
        else
        {
        
        }

    }
    else if (mode == RFC_READ)
    {
        if (index == 0)
        {
            *p++ = TYPE_array;
            *p++ = 1;
            *p++ = TYPE_long_unsigned;
            ndv_memcopy(p, src, 2);
            p += 2;
            src += 2;
        }
        else if (index == 1)
        {
            *p++ = TYPE_long_unsigned;
            ndv_memcopy(p, src, 2);
            p += 2;
            src += 2;
        }
        else
        {
        
        }
    }
    return (p - des);
}

//电流块 支持单个读取
int fc_fun_05(void *instance, uint32_t oad_req, uint32_t oad_src, uint8_t *des, uint8_t* src, enum format_conversion_mode mode, struct format_conversion_t *fc)
{
    uint16_t decode_len = 0, len;
    uint8_t *p = des;
    //uint8_t num = 0;
    uint8_t index;
    
    index = get_OAD_Index(oad_req);

    
    if (mode == RFC_GET_ORIGINAL_LEN) 
    {
        if (index == 0)
        {
            len = 7;
        }
        else
        {
            len = 5;
        }
        return len;
    }
    /*    
        else if (mode == RFC_GET_STORE_LEN) //单相
        {
            
        }
    */

    if (mode == RFC_WRITE)
    {
        if (index == 0)
        {
            src++;//array
            src++;
            src++;
            ndv_memcopy(des, src, 4);
            p += 4;
        }
        else if (index == 1)
        {
            src++;
            ndv_memcopy(des, src, 4);
            p += 4;
        }
        else//三相 
        {
        
        }
    }
    else if (mode == RFC_READ)
    {
        if (index == 0)
        {
            *p++ = TYPE_array;
            *p++ = 1;
            *p++ = TYPE_double_long;
            ndv_memcopy(p, src, 4);
            p += 4;
            src += 4;
        }
        else if (index == 1)
        {
            *p++ = TYPE_double_long;
            ndv_memcopy(p, src, 4);
            p += 4;
            src += 4;
        }
        else//三相 
        {
        
        }
    }
    return (p - des);
}

//功率块 支持单个读取
int fc_fun_06(void *instance, uint32_t oad_req, uint32_t oad_src, uint8_t *des, uint8_t* src, enum format_conversion_mode mode, struct format_conversion_t *fc)
{
    uint16_t decode_len = 0, len;
    uint8_t *p = des;
    //uint8_t num = 0;
    uint8_t index;
    
    index = get_OAD_Index(oad_req);


    if (mode == RFC_GET_ORIGINAL_LEN) 
    {
        if (index == 0)
        {
            len = 12;
        }
        else if ((index == 1)|| (index == 2))
        {
            len = 5;
        }
        else //三相
        {
            len = 5;
        }
        return len;
    }
    /*    
        else if (mode == RFC_GET_STORE_LEN) //单相
        {
            
        }
    */

    if (mode == RFC_WRITE)
    {
        if (index == 0)
        {
            src++;//array
            src++;
            src++;
            ndv_memcopy(des, src, 4);
            p += 4;
        }
        else if ((index == 1)||(index == 2))
        {
            src++;
            ndv_memcopy(des, src, 4);
            p += 4;
        }
    }
    else if (mode == RFC_READ)
    {
        if (index == 0)
        {
            *p++ = TYPE_array;
            *p++ = 2;
            *p++ = TYPE_double_long;
            ndv_memcopy(p, src, 4);
            p += 4;
            *p++ = TYPE_double_long;
            ndv_memcopy(p, src, 4);
            p += 4;
            src += 4;
        }
        else if ((index == 1)|| (index == 2))
        {
            *p++ = TYPE_double_long;
            ndv_memcopy(p, src, 4);
            p += 4;
            src += 4;
        }
        else//三相 
        {
        
        }
    }
    return (p - des);
}
//功率因数块 支持单个读取
int fc_fun_07(void *instance, uint32_t oad_req, uint32_t oad_src, uint8_t *des, uint8_t* src, enum format_conversion_mode mode, struct format_conversion_t *fc)
{
    uint16_t decode_len = 0, len;
    uint8_t *p = des;
    //uint8_t num = 0;
    uint8_t index;
    
    index = get_OAD_Index(oad_req);
    
    if (mode == RFC_GET_ORIGINAL_LEN) 
    {
        if (index == 0)
        {
            len = 8;
        }
        else
        {
            len = 3;
        }
        return len;
    }
    /*    
        else if (mode == RFC_GET_STORE_LEN) //单相
        {
            
        }
    */

    if (mode == RFC_WRITE)
    {
        if (index == 0)
        {
            src++;//array
            src++;
            src++;
            ndv_memcopy(des, src, 2);
            p += 2;
        }
        else if ((index == 1)|| (index == 2))
        {
            src++;
            ndv_memcopy(des, src, 2);
            p += 2;
        }
        else//三相 
        {
        
        }
    }
    else if (mode == RFC_READ)
    {
        if (index == 0)
        {
            *p++ = TYPE_array;
            *p++ = 2;
            *p++ = TYPE_long;
            ndv_memcopy(p, src, 2);
            p += 2;
            *p++ = TYPE_long;
            ndv_memcopy(p, src, 2);
            p += 2;
            src += 2;
        }
        else if ((index == 1)|| (index == 2))
        {
            *p++ = TYPE_long;
            ndv_memcopy(p, src, 2);
            p += 2;
            src += 2;
        }
        else//三相 
        {
        
        }
    }
    return (p - des);
}
// 电能数据 存储和协议转换  
int fc_fun_Energy(void *instance, uint32_t oad_req, uint32_t oad_src,uint8_t *des, uint8_t* src, enum format_conversion_mode mode)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    uint8_t i, /*type,*/ attr, index, index_src,  /*len, */block_num = (4+1);
    uint16_t oi;
    uint8_t *p = des;
    uint8_t energy_tag = 0,sign_flag = 0;;
    uint32_t addr;
    int64_t tmp_64 = 0;
    
    //type = get_OAD_Class(oad_req);
    attr = get_OAD_Attribute(oad_req);
    index = get_OAD_Index(oad_req);
    oi = get_OAD_OI(oad_req);


    index_src = get_OAD_Index(oad_src);

    addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + SeasonDay_Para + 3); //读取费率数
    nd_get_index_port(port, addr, &block_num, 1); 
    
    block_num += 1;   // 总加 费率个数
    if(block_num > 13)  block_num = 13;

    if (mode == RFC_WRITE)
    {
        if(attr == 2)//普通
        {
            if(index)
            {
                src++;
                ndv_memcopy(p, src, 4);
                p += 4;
            }
            else
            {
                src += 2;
                for (i = 0; i < 13; i++)
                {
                    src++;
                    if (i < block_num)
                    {
                        ndv_memcopy(p, src, 4);
                    }
                    else
                    {
                        memset(p, 0, 4);
                    }
                    src += 4;
                    p += 4;
                }
            } 
        }
        else if(attr == 4) // 高精度
        {
            if(index)
            {
                src++;//tag
                src += 3;
                ndv_memcopy(p, src, 5);
                p += 5;
            }
            else
            {
                src += 2;
                for (i = 0; i < 13; i++)
                {
                    src++;//tag
                    src += 3;
                    if (i < block_num)
                    {
                        ndv_memcopy(p, src, 5);
                    }
                    else
                    {
                        memset(p, 0, 5);
                    }
                    src += 5;
                    p += 5;
                }
            }
        }
        else  //不支持
        {
            
        }


    }
    else if (mode == RFC_READ)
    {
        if (((oi&0x0FF0) == 0x0000) || ((oi&0x0FF0) == 0x0030) || ((oi&0x0FF0) == 0x0040))
        {
            sign_flag = 1;
            energy_tag = TYPE_double_long;
            if(attr == 4) //
            {
               energy_tag = TYPE_long64;
            }
        }
        else
        {
            sign_flag = 0;
            energy_tag = TYPE_double_long_unsigned;
            if(attr == 4) //
            {
               energy_tag = TYPE_long64_unsigned;
            }
        }
  
        if(attr == 2)//普通
        {
            if(index)
            {
                if (index_src == 0) //取索引偏移
                {
                    src += (index-1)*5;
                }
                
                *p++ = energy_tag;

                tmp_64 = (int64_t)((int64_t)src[0]<<32)+ ((int64_t)src[1]<<24) + (src[2]<<16) + (src[3]<<8) + (src[4]);
                if((sign_flag)&&(src[0] & 0x80))
                {
                    tmp_64 += 0xFFFFFF0000000000;
                }
                tmp_64 /= 100;

                p[0] = (uint8_t)(tmp_64 >> (3*8));
                p[1] = (uint8_t)(tmp_64 >> (2*8));
                p[2] = (uint8_t)(tmp_64 >> (1*8));
                p[3] = (uint8_t)(tmp_64 >> (0*8));

                //mem_swap_cpy(p, src, 4);
                p += 4;
                src += 5;
            }
            else
            {
                *p++ = TYPE_array;
                *p++ = block_num;
                for (i = 0; i < block_num; i++)
                {
                    *p++ = energy_tag;

                    tmp_64 = (int64_t)((int64_t)src[0]<<32)+ ((int64_t)src[1]<<24) + (src[2]<<16) + (src[3]<<8) + (src[4]);
                    if((sign_flag)&&(src[0] & 0x80))
                    {
                        tmp_64 += 0xFFFFFF0000000000;
                    }
                    tmp_64 /= 100;
                    
                    p[0] = (uint8_t)(tmp_64 >> (3*8));
                    p[1] = (uint8_t)(tmp_64 >> (2*8));
                    p[2] = (uint8_t)(tmp_64 >> (1*8));
                    p[3] = (uint8_t)(tmp_64 >> (0*8));

                    src += 5;
                    p += 4;
                }
            }
        }
        else if(attr == 4) // 高精度
        {
            if(index)
            {
                if (index_src == 0) //取索引偏移
                {
                    src += (index-1)*5;
                }
                
                *p++ = energy_tag;
                tmp_64 = (int64_t)((int64_t)src[0]<<32)+ ((int64_t)src[1]<<24) + (src[2]<<16) + (src[3]<<8) + (src[4]);
                
                if((sign_flag)&&(src[0] & 0x80))
                {
                    tmp_64 += 0xFFFFFF0000000000;
                }

                p[0] = (uint8_t)(tmp_64 >> (7*8));
                p[1] = (uint8_t)(tmp_64 >> (6*8));
                p[2] = (uint8_t)(tmp_64 >> (5*8));
                p[3] = (uint8_t)(tmp_64 >> (4*8));
                p[4] = (uint8_t)(tmp_64 >> (3*8));
                p[5] = (uint8_t)(tmp_64 >> (2*8));
                p[6] = (uint8_t)(tmp_64 >> (1*8));
                p[7] = (uint8_t)(tmp_64 >> (0*8));

                src += 5;
                p += 8;
            }
            else
            {
                *p++ = TYPE_array;
                *p++ = block_num;
                for (i = 0; i < block_num; i++)
                {
                    *p++ = energy_tag;
                    tmp_64 = (int64_t)((int64_t)src[0]<<32)+ ((int64_t)src[1]<<24) + (src[2]<<16) + (src[3]<<8) + (src[4]);
                    
                    if((sign_flag)&&(src[0] & 0x80))
                    {
                        tmp_64 += 0xFFFFFF0000000000;
                    }
                    
                    p[0] = (uint8_t)(tmp_64 >> (7*8));
                    p[1] = (uint8_t)(tmp_64 >> (6*8));
                    p[2] = (uint8_t)(tmp_64 >> (5*8));
                    p[3] = (uint8_t)(tmp_64 >> (4*8));
                    p[4] = (uint8_t)(tmp_64 >> (3*8));
                    p[5] = (uint8_t)(tmp_64 >> (2*8));
                    p[6] = (uint8_t)(tmp_64 >> (1*8));
                    p[7] = (uint8_t)(tmp_64 >> (0*8));

                    src += 5;
                    p += 8;
                }
            }
        }
        else  //不支持
        {
            
        }

    }
    return (p - des);
}



// record存储格式特殊处理的 oad
const struct format_conversion_t format_conversion_tab[] =
{
    {   0x201E0200,     8,      5,      fc_fun_01   },
    {   0x20200200,     8,      5,      fc_fun_01   },
    {   0x20210200,     8,      5,      fc_fun_01   },
    {   0x40000200,     8,      5,      fc_fun_01   },
    
    {   0x200002FF,     0xFFFF/*5*/,      2,      fc_fun_04   },//电压
    {   0x200102FF,     0xFFFF/*7*/,      4,      fc_fun_05   },//电流
    {   0x200402FF,     0xFFFF/*12*/,     4,      fc_fun_06   },//功率  
    {   0x200A02FF,     0xFFFF/*8*/,      2,      fc_fun_07   },//功率因数
   
    {   0x33020206,   0xFFFF,  52,      fc_fun_02   },  
    {   0x33140207,   0xFFFF,  114,     fc_fun_03   },  
    {   0x40152200,   0xFFFF,  114,     fc_fun_03   },  
    {   0x41162200,   0xFFFF,  20,      fc_fun_03   },  
    
};

// record存储格式特殊处理的 oad 电能



//enum format_conversion_mode // record_change_format
//
//    RFC_WRITE,           //存储写入转换
//    RFC_READ,            //协议读出转换
//    RFC_GET_ORIGINAL_LEN,//获取原协议格式len
//    RFC_GET_STORE_LEN,   //获取存储格式len
//
int record_change_format(void *instance, uint8_t *des,  uint8_t* src, uint32_t oad_req, uint32_t oad_src, enum format_conversion_mode mode)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint16_t i, OI;
    uint8_t type, attr, index, len, block_num = (4+1);
    uint32_t addr, cmp_oad = 0;

    type = get_OAD_Class(oad_req);
    attr = get_OAD_Attribute(oad_req);
    index = get_OAD_Index(oad_req);
    OI = get_OAD_OI(oad_req);
    switch(type)
    {
        case 0: //电能
        {

            if((OI != 0x0000) && (OI != 0x0010) && (OI != 0x0020))  // 单相
            {
                return -1;
            }

            addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + SeasonDay_Para + 3); //读取费率数
            nd_get_index_port(port, addr, &block_num, 1); 
            
            block_num += 1;   // 总加 费率个数


            if (mode == RFC_GET_ORIGINAL_LEN) 
            {
                if(attr == 2)//普通
                {
                    if(index)
                    {
                        len = (4+1); 
                    }
                    else
                    {
                        len = (4+1)*block_num + 2; 
                    }
                }
                else if(attr == 4) // 高精度
                {
                    if(index)
                    {
                        len = (8+1);
                    }
                    else
                    {
                        len = (8+1)*block_num + 2;
                    }
                }
                else  //不支持
                {
                    len = 0;
                }
                return len;
            }
            else if (mode == RFC_GET_STORE_LEN)
            {
                if(attr == 2)//普通
                {
                    if(index)
                    {
                        len = (5);
                    }
                    else
                    {
                        len = (5)*13;
                    }
                }
                else if(attr == 4) // 高精度
                {
                    if(index)
                    {
                        len = (5);
                    }
                    else
                    {
                        len = (5)*13;
                    }
                }
                else  //不支持
                {
                    len = 0;
                }
                return len;
            }
            else
            {
                return fc_fun_Energy(instance, oad_req, oad_src, des, src, mode);
            }
        }
            break;

        
        default:
        {
            for (i = 0; i < (sizeof(format_conversion_tab) / sizeof(format_conversion_tab[0])); i++)
            {
                cmp_oad = oad_req;
                if (0xFF == (uint8_t)(format_conversion_tab[i].oad)) //支持块/索引
                {
                    cmp_oad |= (uint32_t)0x000000FF;
                }
                if (0xFF == (uint8_t)(format_conversion_tab[i].oad >> 8))
                {
                    cmp_oad |= (uint32_t)0x000000FF<<8;
                }
                if (0xFF == (uint8_t)(format_conversion_tab[i].oad >> 16)) 
                {
                    cmp_oad |= (uint32_t)0x000000FF<<16;
                }
                if (0xFF == (uint8_t)(format_conversion_tab[i].oad >> 24)) 
                {
                    cmp_oad |= (uint32_t)0x000000FF<<24;
                }

                if ((format_conversion_tab[i].oad & (0x0000F000)) != 0 ) //指定方案  全字比对
                {
                    if ((cmp_oad ) == format_conversion_tab[i].oad)
                    {
                        break;
                    }
                }
                else
                {
                    if ((cmp_oad & (0xFFFF1FFF)) == format_conversion_tab[i].oad)
                    {
                        break;
                    }
                }

            }
            
            if (i >= (sizeof(format_conversion_tab) / sizeof(format_conversion_tab[0])))
            {
                return -1;
            }
            
            if (mode == RFC_GET_ORIGINAL_LEN)
            {
                if(format_conversion_tab[i].original_len == 0xFFFF) 
                {
                    return format_conversion_tab[i].format_fun(instance, oad_req, oad_src, des, src, mode, (struct format_conversion_t *)&format_conversion_tab[i]);

                }
                else
                {
                    return format_conversion_tab[i].original_len;
                }
                
            }
            else if (mode == RFC_GET_STORE_LEN)
            {
                if(format_conversion_tab[i].store_len == 0xFFFF) 
                {
                    return format_conversion_tab[i].format_fun(instance, oad_req, oad_src, des, src, mode, (struct format_conversion_t *)&format_conversion_tab[i]);

                }
                else
                {
                    return format_conversion_tab[i].store_len;
                }
            }
            else
            {
                if(format_conversion_tab[i].format_fun)
                {
                    return format_conversion_tab[i].format_fun(instance, oad_req, oad_src, des, src, mode, (struct format_conversion_t *)&format_conversion_tab[i]);
                }
            }

        }
        break;
    }
    return 1;
}


/* The migrated handler contract takes the port request. Build one from the
 * legacy caller's context. A NULL context means the caller passed none, as
 * the 645 mapper does; ca 0xFF keeps CA_TYPE_TER() false, which is what the
 * old NULL guard produced. */

int para_init(void *instance )
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint16_t i,num=0,s_len,j,sm=0;
    uint32_t s_index=0;
    int ret;
    int16_t err=0;
    const uint8_t *p_data;
    
    
    num = sizeof(parameter_item)/sizeof(parameter_item_t);
    
    v85xxp_clear_watchdog();
    
    err = Check_para_Pro(instance);
    
    //RAM部分更新

    //if (nd_mbase_metertype(nd_mb_mbase(instance)) & F_Password_En)
    //{
        //memset((nd_mbase_meterNo(nd_mb_mbase(instance))), 0x00, 6);//表号 //由esam恢复
    //}

    
    nd_mbase_meter_const(nd_mb_mbase(instance)) = 2000;
    nd_mbase_active_energy_cal_word(nd_mb_mbase(instance)) = 0xA0;
    
    nd_mbase_lcd_poweron_all_dis_time(nd_mb_mbase(instance)) = 5;            //上电全显时间
    nd_mbase_backlight_key_time(nd_mb_mbase(instance)) = 60;                  //背光点亮时间
    nd_mbase_lcd_checkdis_keep_sec(nd_mb_mbase(instance)) = 10;               //显示查看背光点亮时间
    nd_mbase_lcd_nopower_key_keep_sec(nd_mb_mbase(instance)) = 30;            //无电按键驻留时间
    nd_mbase_energy_point(nd_mb_mbase(instance)) = 2;                        //电能小数显示位
    nd_mbase_power_point(nd_mb_mbase(instance)) = 4;                         //功率小数显示位
    nd_mbase_lcd_12_mean(nd_mb_mbase(instance)) = 0;                         //液晶12字样意义
    nd_mbase_lcd_autodis_list_num(nd_mb_mbase(instance)) = 5;                           //轮显屏数
    nd_mbase_lcd_autodis_list_maxnum(nd_mb_mbase(instance)) = 99;                       //最大轮显屏数
    nd_mbase_lcd_keydis_list_num(nd_mb_mbase(instance)) = 23;                           //键显屏数
    nd_mbase_lcd_keydis_list_maxnum(nd_mb_mbase(instance)) = 99;      //键显最大屏数
    nd_mbase_lcd_autodis_keep_sec(nd_mb_mbase(instance)) = 5;                           /*轮显持续时间 */
    nd_mbase_lcd_keydis_keep_sec(nd_mb_mbase(instance)) = 60;                           /*按键轮显持续时间 */
    nd_mbase_Baut_rs485(nd_mb_mbase(instance)) = 10;//6;
    nd_mbase_Baut_plc(nd_mb_mbase(instance)) = DEF_BAUT_PLC;//6;
    nd_mbase_SafeEn(nd_mb_mbase(instance)) = 1;       //安全模式启用
    nd_mbase_relay_ctl_mode(nd_mb_mbase(instance)) = 0; //脉冲式控制方式
    nd_mbase_Limit_T_Max(nd_mb_mbase(instance)) = 300;  //广播校时最大允许时间
    nd_mbase_Limit_T_Min(nd_mb_mbase(instance)) = 60;   //广播校时最小允许时间
    
    s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
    nd_mb_offset_meter_no());
    s_len = nd_mb_offset_over_current_threshold() - nd_mb_offset_meter_no();
    nd_set_offset_port(port, s_index, (uint8_t*)(nd_mbase_meterNo(nd_mb_mbase(instance))), s_len);
    
    memset((nd_mbase_tsa(nd_mb_mbase(instance))), 0x11, 6);//表地址
    s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
    nd_mb_offset_tsa());
    nd_set_offset_port(port, s_index, (nd_mbase_tsa(nd_mb_mbase(instance))), 6);
    

    nd_mbase_OverCurrent_threshold(nd_mb_mbase(instance)) = 720000;         //参数 电能表过流事件-电流触发下限 
    nd_mbase_ZeroLineErrS_rate_threshold(nd_mb_mbase(instance)) = 5000;   // 电能表零线电流异常事件 限值
    nd_mbase_ZeroLineErrS_Current_threshold(nd_mb_mbase(instance)) = 10000;// 电能表零线电流异常事件-电流触发下限
    nd_mbase_OverCurrent_duration_para(nd_mb_mbase(instance)) = 60;  //参数 判定延时时间  
    nd_mbase_PowerOffS_duration_para(nd_mb_mbase(instance)) = 0;    //参数 判定延时时间  
    nd_mbase_CoverOpenS_duration_para(nd_mb_mbase(instance)) = 3;   //参数 判定延时时间  
    nd_mbase_SwitchErrS_duration_para(nd_mb_mbase(instance)) = 5;   //参数 判定延时时间  
    nd_mbase_EmuErrS_duration_para(nd_mb_mbase(instance)) = 60;      //参数 判定延时时间  
    nd_mbase_RTCErrS_duration_para(nd_mb_mbase(instance)) = 1;      //参数 判定延时时间  
    nd_mbase_ZeroLineErrS_duration_para(nd_mb_mbase(instance)) = 60; //参数 判定延时时间      

    nd_mbase_report_2015mode(nd_mb_mbase(instance)) = 0;

    nd_mbase_active_report_sec_limit(nd_mb_mbase(instance)) = 3600; //掉电 主动上报 上电时间阈值 默认3600 
    memset((nd_mbase_report_mode_645(nd_mb_mbase(instance))), 0x00, 8);//645主动上报模式 待调整

    nd_mbase_factor_mode(nd_mb_mbase(instance)) = true; //用于 自动初始化时  进入厂内

    s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
    nd_mb_offset_over_current_threshold());
    s_len = nd_mb_offset_factor_mode() - nd_mb_offset_over_current_threshold() + sizeof(nd_mbase_factor_mode(nd_mb_mbase(instance)));
    nd_set_offset_port(port, s_index, (uint8_t*)&nd_mbase_OverCurrent_threshold(nd_mb_mbase(instance)), s_len);  

    // 波特率更新标志
    nd_mbase_baud_chg(nd_mb_mbase(instance)) = 0xFF;

    //掉电保存区
    nd_mbase_sta(nd_mb_mbase(instance)) = 0; //继电器命令状态
    s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_persistent_eprom << 16) + \
        nd_mb_offset_sta()) -  nd_mb_offset_persistent_section_start();
    nd_set_offset_port(port, s_index, (uint8_t*)&nd_mbase_sta(nd_mb_mbase(instance)), sizeof(nd_mbase_sta(nd_mb_mbase(instance))));

    //双备份区初始化
    num = sizeof(parameter_item_1)/sizeof(parameter_item_t);
    for(i=0; i<num; i++)
    {
        if( parameter_item_1[i].data != 0 )
        {
            v85xxp_clear_watchdog();
            p_data = parameter_item_1[i].data;
                    
            s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + parameter_item_1[i].paramerer_index);
            nd_set_index_port(port, s_index, (uint8_t*)(p_data), parameter_item_1[i].len); 
        }
    }

    v85xxp_clear_watchdog();
    //EE部分更新
    num = sizeof(parameter_item)/sizeof(parameter_item_t);
    for(i=0; i<num; i++)
    {
        v85xxp_clear_watchdog();
        if( parameter_item[i].data != 0 )
        {
            p_data = parameter_item[i].data;
            
            if (((parameter_item[i].paramerer_index >= MinuteFreeze_oad) && (parameter_item[i].paramerer_index <= ZeroLineErrS_seq))
                || ((parameter_item[i].paramerer_index >= __INITFLAG2_Start) && (parameter_item[i].paramerer_index <= __INITFLAG2_End)))
            {

                s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + parameter_item[i].paramerer_index);
                nd_set_index_port(port, s_index, (uint8_t*)(p_data), parameter_item[i].len); 
            }
            else
            {
                if((parameter_item[i].paramerer_index == Day_Table00) || (parameter_item[i].paramerer_index == Day_Table10))
                {
                    sm = parameter_item[i].same;
                }
                else
                {
                    sm = 1;
                }
                for(j=0; j<sm; j++)
                {
                    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + parameter_item[i].paramerer_index + j);
                    nd_set_index_port(port, s_index, (uint8_t*)(p_data+1), (*p_data)); 
                }
            }
        }
    }

    ret = freez_size_sectors_init(instance, (nd_freeze_key_t){ ND_FREEZE_MINUTE, 0 });//分钟冻结 空间分配
    if(ret < 0)
    {
        return -1;
    }

    return 0;
}

//首次上电 参数自动初始化
//条件: 开盖,参数校验区异常, 表型读取异常,
int auto_parameter_inital(void *instance)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint32_t s_index = 0;
    int ret = 0;
    uint8_t* buf = ((stategrid_context_t *)instance)->apdu_cache;
    uint8_t i,meter_cover_flag = 0;
    uint16_t check_id[3] = {KeyDisplayList, Report_channel, OverCurrentAS_oad  }; //mbase_block_parameter 区参数   按键显示项、上报通道、过流事件关联对象


    nd_board_cover_input_enable();
    if(!nd_board_cover_closed())//开盖下
    {
        ret = nd_get_index_e2p_port(port, buf, mbase_block_parameter, ParaInitFinish_Flag, 2);
        if((ret > 0) && ((buf[0] == 0x55) || (buf[1] == 0x55) || (buf[2] == 0xaa) || (buf[1] != 0xaa)) )
        {
            return 0;
        }
        
        ret = Check_para_Pro(instance);     //判断static参数区效验
        if(ret > 0) 
        {
            return 0;
        }

        for(i=0;i<(sizeof(check_id)/sizeof(check_id[0]));i++) //判断 三个 mbase_block_parameter 区参数 
        {
            ret = nd_get_index_e2p_port(port, buf, mbase_block_parameter, check_id[i], 1); 
            if(ret > 0)
            {
                break;
            }
        }
        // 若存储器异常 退出
        if (i == (sizeof(check_id)/sizeof(check_id[0])))
        {
            para_init( instance );
            reset_all_channel_baud(instance); 
            //执行完成标志
            buf[0] = 0x55; buf[1] = 0x55; buf[2] = 0xaa; buf[3] = 0xaa;
            nd_set_index_e2p_port(port, buf, mbase_block_parameter, ParaInitFinish_Flag, 2);
            return 1;
        } 
    }   
    
    return 0;
    
}


//编程记录 判断  协议set和 action 调用
//set (OAD)
//action   类7  24 的 方法 4/5(OMD)；    类9 的 方法 4/5/7/8(OMD);    类21 的方法4（OAD）/7(OMD = 0xF1000700)/9（OMD = 0xF1000900）

void fr_dl645_sec_task(void *instance,  void *pipeline)
{
    uint8_t i,cilent_index, channel;

    if (nd_mbase_auth_timeout_645(nd_mb_mbase(instance)) > 0)    
    {
        nd_mbase_auth_timeout_645(nd_mb_mbase(instance))--;
        if (nd_mbase_auth_timeout_645(nd_mb_mbase(instance)) == 0)    
        {
            MeterWr645_obj_list_clear(instance, NULL, NULL);
        }
    }

    report_645state_reset_sec_judge(instance);

    
}

// 698协议 秒任务
void fr_dl698_sec_task(void *instance,  void *pipeline)
{
    uint8_t i,cilent_index, channel;


    if (nd_mbase_infrared_auth_timeout(nd_mb_mbase(instance)) > 0)    nd_mbase_infrared_auth_timeout(nd_mb_mbase(instance))--;
    if (nd_mbase_term_auth_timeout(nd_mb_mbase(instance)) > 0)        nd_mbase_term_auth_timeout(nd_mb_mbase(instance))--;
    if (nd_mbase_poweron_active_report_dly(nd_mb_mbase(instance)) < 10)     nd_mbase_poweron_active_report_dly(nd_mb_mbase(instance))++;


    for(i = 0; i < 4; i++)
    {
        if((nd_mbase_active_report_retry_dly(nd_mb_mbase(instance)))[i] > 0)
        {
            (nd_mbase_active_report_retry_dly(nd_mb_mbase(instance)))[i]--;  //R_3011_END
        }
    }


    for(cilent_index=0; cilent_index<2; cilent_index++)
    {
        //待调整  块抄读 超时复位
        for(channel=0; channel<4; channel++)
        {
            if ((nd_mbase_connect_status(nd_mb_mbase(instance)))[channel][cilent_index])
            {
                if ((nd_mbase_esam_connect_timeout(nd_mb_mbase(instance)))[channel][cilent_index] > 0)
                {
                    (nd_mbase_esam_connect_timeout(nd_mb_mbase(instance)))[channel][cilent_index]--;
                }

                (nd_mbase_connect_timeout_cnt(nd_mb_mbase(instance)))[channel][cilent_index]++;

                if (((nd_mbase_connect_timeout_cnt(nd_mb_mbase(instance)))[channel][cilent_index] >  (nd_mbase_connect_timeout(nd_mb_mbase(instance)))[channel][cilent_index]) || ((nd_mbase_esam_connect_timeout(nd_mb_mbase(instance)))[channel][cilent_index] == 0))
                {
                    //待调整    释放链接通知
                    //return release_notification(channel, s,cilent_index);
                    stategrid_dl698_disconnect(instance, cilent_index, channel);
                    
                }
            }

        }
    }
    
}

// 645协议相关的认证、上报等数据上电初始化

void fr_dl645_power_on(void *instance,  void *pipeline)
{

    nd_mbase_auth_timeout_645(nd_mb_mbase(instance)) = 0;
    memset(&(nd_mbase_rand8_645(nd_mb_mbase(instance)))[0], 0, 8);
    report_645stat_recover(instance);

}



// 698协议相关的认证、上报等数据上电初始化
void fr_dl698_power_on(void *instance,  void *pipeline)
{


    nd_mbase_infrared_auth_timeout(nd_mb_mbase(instance)) = 0;
    nd_mbase_term_auth_timeout(nd_mb_mbase(instance)) = 0;
    nd_mbase_poweron_active_report_dly(nd_mb_mbase(instance)) = 0;   
    (nd_mbase_active_report_retry_dly(nd_mb_mbase(instance)))[R_3320] = 0;  //R_3011_END
    (nd_mbase_active_report_retry_dly(nd_mb_mbase(instance)))[R_2015] = 0;
    (nd_mbase_active_report_retry_dly(nd_mb_mbase(instance)))[R_3011_END] = 0;
    (nd_mbase_active_report_retry_dly(nd_mb_mbase(instance)))[R_3011_START] = 0;

    (nd_mbase_active_report_retry_cnt(nd_mb_mbase(instance)))[R_3011_END] = 0;
    (nd_mbase_active_report_retry_cnt(nd_mb_mbase(instance)))[R_3011_START] = 0;

    //(nd_mbase_active_report_retry_cnt(nd_mb_mbase(instance)))[R_3320] = 0; //从 e2p中获取
    //(nd_mbase_active_report_retry_cnt(nd_mb_mbase(instance)))[R_2015] = 0;

    nd_mbase_report_piid(nd_mb_mbase(instance)) = 0;
    

    stategrid_dl698_disconnect_all_channel(instance, 0);
    stategrid_dl698_disconnect_all_channel(instance, 1);


    stategrid_event_out_check(instance);  
}


// 应用链接相关----------------end




int freeze_key_from_oad(uint32_t oad, nd_freeze_key_t *key)
{
    return nd_obj_freeze_key(oad, key);
}

int freeze_record_size_sectors(void *instance, uint8_t *capture_ptr,
                               uint8_t *depth_ptr, uint32_t oad)
{
    nd_freeze_key_t key;

    if (freeze_key_from_oad(oad, &key) < 0)
    {
        return -1;
    }
    return nd_freeze_record_size_sectors(instance, key, capture_ptr, depth_ptr);
}

/* Event records still size themselves through the OAD-keyed record tables;
 * the event slice moves this behind its own semantic port. */
int event_record_size_sectors(void *instance, uint8_t *capture_ptr,
                              uint32_t oad)
{
    uint8_t obj_num = capture_ptr[0];
    uint8_t tmpbuf[220] = {0};
    uint16_t k, recordID = 0;
    int16_t single_len = 0;
    uint32_t offset = 0, obj, addr_index = 0, sectorMax = 0, sector = 0;
    uint32_t depth = 0;
    struct record_storage_id_info_t record_id_info;
    int ret;

    ret = get_record_id_info(instance, oad, &record_id_info);
    if (ret < 0)
    {
        return -1;
    }
    recordID = (uint16_t)record_id_info.save_index;
    ret = supply_event_info(instance, recordID, &addr_index, &sectorMax,
                            &depth);
    if (ret < 0)
    {
        return -1;
    }

    offset = 5 + 5;
    for (k = 0; k < obj_num; k++)
    {
        obj = buf_to_uint32_msb(&capture_ptr[4 * k + 1]);
        if (((obj >> 13) & 0x07) != 0)
        {
            continue;
        }
        single_len = nd_size(instance, tmpbuf, obj);
        if (single_len > 0)
        {
            ret = record_change_format(instance, NULL, NULL, obj, 0,
                                       RFC_GET_STORE_LEN);
            if (ret >= 0)
            {
                single_len = (int16_t)ret;
            }
        }
        else
        {
            single_len = 1;
        }
        offset += (uint32_t)single_len;
    }
    if (depth != 0)
    {
        sector += nd_freeze_scheme_units(0, offset, depth);
    }
    return (sector <= sectorMax) ? 1 : -1;
}

#define U32toBufMSB(x)  ((uint8_t)(x>>24)),((uint8_t)(x>>16)), ((uint8_t)(x>>8)), ((uint8_t)(x))

// 初始化默认数据
// 过流事件关联对象
//const uint8_t init_30050200[] = { 0x01,0x08, U32toBufMSB(0x00102201), U32toBufMSB(0x00202201), U32toBufMSB(0x20002200), U32toBufMSB(0x20012200), U32toBufMSB(0x20042200), U32toBufMSB(0x200A2200), U32toBufMSB(0x00108201), U32toBufMSB(0x00208201) };
//const uint8_t init_302B0200[] = { 0x01,0x05, U32toBufMSB(0xf2052201), U32toBufMSB(0x00102201), U32toBufMSB(0x00202201), U32toBufMSB(0x00108201), U32toBufMSB(0x00208201) };
//const uint8_t init_50020300[] = { 0x01,0x07, U32toBufMSB(0x00100401), U32toBufMSB(0x00200401), U32toBufMSB(0x20000200), U32toBufMSB(0x20010200), U32toBufMSB(0x20010400), U32toBufMSB(0x20040200), U32toBufMSB(0x200A0200) };


const uint8_t  init_MinuteFreeze_oad[ND_EVENT_OAD_LIST_BYTES]      = { 0x07, U32toBufMSB(0x00100401), U32toBufMSB(0x00200401), U32toBufMSB(0x20000200), U32toBufMSB(0x20010200), U32toBufMSB(0x20010400), U32toBufMSB(0x20040200), U32toBufMSB(0x200A0200) };
const uint8_t  init_HourFreeze_oad[ND_EVENT_OAD_LIST_BYTES]        = { 0x02, U32toBufMSB(0x00100401), U32toBufMSB(0x00200401) };
const uint8_t  init_DayFreeze_oad[ND_EVENT_OAD_LIST_BYTES]         = { 0x03, U32toBufMSB(0x00100400), U32toBufMSB(0x00200400), U32toBufMSB(0x20040200) };
const uint8_t  init_BillFreeze_oad[ND_EVENT_OAD_LIST_BYTES]        = { 0x04, U32toBufMSB(0x00000400), U32toBufMSB(0x00100400), U32toBufMSB(0x00200400), U32toBufMSB(0x20310200) };
const uint8_t  init_MonthFreeze_oad[ND_EVENT_OAD_LIST_BYTES]       = { 0x03, U32toBufMSB(0x00000400), U32toBufMSB(0x00100400), U32toBufMSB(0x00200400), };
const uint8_t  init_SeasonTabCutFreeze_oad[ND_EVENT_OAD_LIST_BYTES]= { 0x03, U32toBufMSB(0x00100400), U32toBufMSB(0x00200400), U32toBufMSB(0x20040200) };
const uint8_t  init_DayTabCutFreeze_oad[ND_EVENT_OAD_LIST_BYTES]   = { 0x03, U32toBufMSB(0x00100400), U32toBufMSB(0x00200400), U32toBufMSB(0x20040200) };
const uint8_t  init_FeePriceCutFreeze_oad[ND_EVENT_OAD_LIST_BYTES] = { 0x03, U32toBufMSB(0x00100400), U32toBufMSB(0x00200400), U32toBufMSB(0x20040200) };
#if RESET_INFO  
const uint8_t  init_StepCutFreeze_oad[ND_EVENT_OAD_LIST_BYTES]     = { 0x02, U32toBufMSB(0xFFFF0201), U32toBufMSB(0xFFFF0202), }; //复位次数      测试代码
#else
const uint8_t  init_StepCutFreeze_oad[ND_EVENT_OAD_LIST_BYTES]     = { 0x03, U32toBufMSB(0x00100400), U32toBufMSB(0x00200400), U32toBufMSB(0x20040200) };
#endif
const uint8_t  init_StepBillFreeze_oad[ND_EVENT_OAD_LIST_BYTES]    = { 0x01, U32toBufMSB(0x20320200)};
const uint8_t  init_InstantFreeze_oad[ND_EVENT_OAD_LIST_BYTES]     = { 0x03, U32toBufMSB(0x00100400), U32toBufMSB(0x00200400), U32toBufMSB(0x20040200) };

const uint8_t  init_Event_ReportFlag_3[]    = { 0x03 };
const uint8_t  init_Event_ReportFlag_1[]    = { 0x01 };
const uint8_t  init_Event_ReportFlag_0[]    = { 0x00 };

const uint8_t  init_Event_ReportMode_1[] = { 0x01 }; // 跟随
const uint8_t  init_Event_ReportMode_0[] = { 0x00 }; // 主动

const uint8_t  init_MinuteFreeze_period[]   = { 0x07, 0x00, 0x0F,     0x00, 0x00, 0x00,   0x00, 0x00, 0x00,   0x00, 0x00, 0x00,   0x00, 0x00, 0x00,   0x00, 0x00, 0x00,   0x00, 0x00, 0x00,   0x00, 0x00, 0x00, };   
const uint8_t  init_HourFreeze_period[]     = { 0x02, 0x00, 0x01 };
const uint8_t  init_DayFreeze_period[]      = { 0x03, 0x00, 0x01 };
const uint8_t  init_BillFreeze_period[]     = { 0x04, 0x00, 0x01 };
const uint8_t  init_MonthFreeze_period[]    = { 0x03, 0x00, 0x01 };
const uint8_t  init_SeasonTabCutFreeze_period[] = { 0x03, 0x00, 0x01 };
const uint8_t  init_DayTabCutFreeze_period[] = { 0x03, 0x00, 0x01 };
const uint8_t  init_FeePriceCutFreeze_period[] = { 0x03, 0x00, 0x01 };
const uint8_t  init_StepCutFreeze_period[]  = { 0x03, 0x00, 0x01 };
const uint8_t  init_StepBillFreeze_period[] = { 0x03, 0x00, 0x01 };
const uint8_t  init_InstantFreeze_period[]  = { 0x03, 0x00, 0x00 };                                           
                                                                                         
const uint8_t  init_MinuteFreeze_depth[ND_MINUTE_FREEZE_DEPTH_BYTES] = { 0x88, 0xE0,    0x00, 0x00,     0x00, 0x00,     0x00, 0x00,     0x00, 0x00,     0x00, 0x00,     0x00, 0x00,     0x00, 0x00, };
const uint8_t  init_HourFreeze_depth[] = { 0x00,0xFE };
const uint8_t  init_DayFreeze_depth[] = { 0x01,0x6D };
const uint8_t  init_BillFreeze_depth[] = { 0x00,0x0C };
const uint8_t  init_MonthFreeze_depth[] = { 0x00,0x18};
const uint8_t  init_SeasonTabCutFreeze_depth[] = { 0x00,0x02 };
const uint8_t  init_DayTabCutFreeze_depth[] = { 0x00,0x02 };
const uint8_t  init_FeePriceCutFreeze_depth[] = { 0x00,0x02 };                                                     

#if RESET_INFO  
const uint8_t  init_StepCutFreeze_depth[] = { 0x00,0x05 };//复位记录  测试 
#else
const uint8_t  init_StepCutFreeze_depth[] = { 0x00,0x02 };
#endif

const uint8_t  init_StepBillFreeze_depth[] = { 0x00,0x02 };                                                        
const uint8_t  init_InstantFreeze_depth[] = { 0x00,0x03 };

const uint8_t  init_BeforSet_SeasonT [ND_BEFOR_SET_SEASON_T_BYTES] = { 0x01,0x01,0x02,0x03,0x11,0x01,0x11,0x01,0x11,0x11};



const uint8_t  init_SecurityMode_En[] = { 0x01 };
const uint8_t  init_SecurityMode_EXData[ND_SECURITY_MODE_EXDATA_BYTES] = { 0x00 };
const uint8_t  init_AuthTime_DL645[] = {  0x1E, 0x00 };




const uint8_t  init_OverCurrentAS_oad[ND_EVENT_OAD_LIST_BYTES] = { 0x08, U32toBufMSB(0x00102201), U32toBufMSB(0x00202201), U32toBufMSB(0x20002200), U32toBufMSB(0x20012200), U32toBufMSB(0x20042200), U32toBufMSB(0x200A2200), U32toBufMSB(0x00108201), U32toBufMSB(0x00208201) };
const uint8_t  init_PowerOffS_oad[ND_EVENT_OAD_LIST_BYTES]     = { 0x02, U32toBufMSB(0x00102201), U32toBufMSB(0x00202201)};
const uint8_t  init_MeterWrS_oad[ND_EVENT_OAD_LIST_BYTES]      = { 0x00 };
const uint8_t  init_MeterClrS_oad[ND_EVENT_OAD_LIST_BYTES]     = { 0x02, U32toBufMSB(0x00102201), U32toBufMSB(0x00202201)};
const uint8_t  init_EventClrS_oad[ND_EVENT_OAD_LIST_BYTES]     = { 0x00 };
const uint8_t  init_SetTimeS_oad[ND_EVENT_OAD_LIST_BYTES]      = { 0x02, U32toBufMSB(0x00102201), U32toBufMSB(0x00202201) };
const uint8_t  init_DayTabWrS_oad[ND_EVENT_OAD_LIST_BYTES]     = { 0x00 };
const uint8_t  init_SeasonTabWrS_oad[ND_EVENT_OAD_LIST_BYTES]  = { 0x01, U32toBufMSB(0x40152200)};
const uint8_t  init_WeekTabWrS_oad[ND_EVENT_OAD_LIST_BYTES]    = { 0x01, U32toBufMSB(0x40132200) };
const uint8_t  init_BillDayWrS_oad[ND_EVENT_OAD_LIST_BYTES]    = { 0x01, U32toBufMSB(0x41162200) };
const uint8_t  init_CoverOpenS_oad[ND_EVENT_OAD_LIST_BYTES]    = { 0x04, U32toBufMSB(0x00102201), U32toBufMSB(0x00202201), U32toBufMSB(0x00108201), U32toBufMSB(0x00208201)};
const uint8_t  init_SwitchOffS_oad[ND_EVENT_OAD_LIST_BYTES]    = { 0x02, U32toBufMSB(0x00102201), U32toBufMSB(0x00202201) };
const uint8_t  init_SwitchOnS_oad[ND_EVENT_OAD_LIST_BYTES]     = { 0x02, U32toBufMSB(0x00102201), U32toBufMSB(0x00202201) };
const uint8_t  init_HolidayWrS_oad[ND_EVENT_OAD_LIST_BYTES]    = { 0x00 };
const uint8_t  init_ActCombWrS_oad[ND_EVENT_OAD_LIST_BYTES]    = { 0x01, U32toBufMSB(0x41122200) };
const uint8_t  init_FeeTabWrS_oad[ND_EVENT_OAD_LIST_BYTES]     = { 0x00 };
const uint8_t  init_StepTabWrS_oad[ND_EVENT_OAD_LIST_BYTES]    = { 0x00 };
const uint8_t  init_SecretKeyWrS_oad[ND_EVENT_OAD_LIST_BYTES]  = { 0x01, U32toBufMSB(0xF1002400) };
const uint8_t  init_ErrPlugCardS_oad[ND_EVENT_OAD_LIST_BYTES]  = { 0x00 };
const uint8_t  init_RechargeS_oad[ND_EVENT_OAD_LIST_BYTES]     = { 0x00 };
const uint8_t  init_RefundS_oad[ND_EVENT_OAD_LIST_BYTES]       = { 0x00 };
const uint8_t  init_SwitchErrS_oad[ND_EVENT_OAD_LIST_BYTES]    = { 0x05, U32toBufMSB(0xF2052201), U32toBufMSB(0x00102201), U32toBufMSB(0x00202201), U32toBufMSB(0x00108201), U32toBufMSB(0x00208201) };
const uint8_t  init_PowerAbnormalS_oad[ND_EVENT_OAD_LIST_BYTES]= { 0x02, U32toBufMSB(0x00102201), U32toBufMSB(0x00202201) };
const uint8_t  init_RTCErrS_oad[ND_EVENT_OAD_LIST_BYTES]       = { 0x04, U32toBufMSB(0x00102201), U32toBufMSB(0x00202201), U32toBufMSB(0x00108201), U32toBufMSB(0x00208201) };
const uint8_t  init_EmuErrS_oad[ND_EVENT_OAD_LIST_BYTES]       = { 0x02, U32toBufMSB(0x00102201), U32toBufMSB(0x00202201) };
const uint8_t  init_BroadcastTimeS_oad[ND_EVENT_OAD_LIST_BYTES]= { 0x02, U32toBufMSB(0x00102201), U32toBufMSB(0x00202201) };
const uint8_t  init_ZeroLineErrS_oad[ND_EVENT_OAD_LIST_BYTES]  = { 0x02, U32toBufMSB(0x20012201), U32toBufMSB(0x20012400) };






// 获取事件参数配置表
int get_event_para_pack(void *instance, uint32_t oad, struct event_para_pack_t *para_pack)
{

    uint16_t OI = ((uint16_t)((oad & 0xFFFF0000) >> 16));
    if (!nd_mb_valid(instance))
    {
        return -1;
    }

    switch (OI) //
    {
        case 0x3005:// 过流
        {
            struct para_698_tag_t OverCurrentAS_para[2] =
            {
                {TYPE_double_long,      (uint8_t*)&nd_mbase_OverCurrent_threshold(nd_mb_mbase(instance)),      4},
                {TYPE_unsigned,         (uint8_t*)&nd_mbase_OverCurrent_duration_para(nd_mb_mbase(instance)),  1},
            };
            
            memcpy((uint8_t*)para_pack->event_para, (uint8_t*)OverCurrentAS_para , sizeof(OverCurrentAS_para));
            para_pack->para_num = sizeof(OverCurrentAS_para)/ sizeof(OverCurrentAS_para[0]);
            return 1;
        }
        break;
        case 0x3011:// 掉电事件
        {
            struct para_698_tag_t PowerOffS_para[1] =
            {
                {TYPE_unsigned,         (uint8_t*)&nd_mbase_PowerOffS_duration_para(nd_mb_mbase(instance)),        1},
            };
          
            memcpy((uint8_t*)para_pack->event_para, (uint8_t*)PowerOffS_para, sizeof(PowerOffS_para));
            para_pack->para_num = sizeof(PowerOffS_para) / sizeof(PowerOffS_para[0]);
            return 1;
        }
        break;   
        case 0x302F:// 计量芯片故障
        {
            struct para_698_tag_t EmuErrS__para[1] =
            {
                {TYPE_unsigned,         (uint8_t*)&nd_mbase_EmuErrS_duration_para(nd_mb_mbase(instance)),        1},
            };
            memcpy((uint8_t*)para_pack->event_para, (uint8_t*)EmuErrS__para, sizeof(EmuErrS__para));
            para_pack->para_num = sizeof(EmuErrS__para) / sizeof(EmuErrS__para[0]);
            return 1;
        }
        break;         
        case 0x3040:// 零线电流异常
        {
            struct para_698_tag_t ZeroLineErrS_para[3] =
            {
                {TYPE_double_long,      (uint8_t*)&nd_mbase_ZeroLineErrS_Current_threshold(nd_mb_mbase(instance)),    4},
                {TYPE_long_unsigned,    (uint8_t*)&nd_mbase_ZeroLineErrS_rate_threshold(nd_mb_mbase(instance)),       2},
                {TYPE_unsigned,         (uint8_t*)&nd_mbase_ZeroLineErrS_duration_para(nd_mb_mbase(instance)),        1},
            };

            memcpy((uint8_t*)para_pack->event_para, (uint8_t*)ZeroLineErrS_para, sizeof(ZeroLineErrS_para));
            para_pack->para_num = sizeof(ZeroLineErrS_para) / sizeof(ZeroLineErrS_para[0]);
            return 1;
        }
        break;

    default:
        return -1;
        break;
    }
}





//现存事件oad列表
const uint32_t event_oad_list[] =
{
    0x30050700,   //A过流
    0x30110200,   //电能表掉电事件
    0x30120200,   //电能表编程事件
    0x30130200,   //电能表清零事件       // 单独处理
    0x30150200,   //电能表事件清零事件   // 单独处理
    0x30160200,   //电能表校时事件
    0x30170200,   //电能表时段表编程事件
    0x30180200,   //电能表时区表编程事件
    0x30190200,   //电能表周休日编程事件
    0x301A0200,   //电能表结算日编程事件
    0x301B0200,   //电能表开盖事件
    0x301F0200,   //电能表跳闸事件
    0x30200200,   //电能表合闸事件
    0x30210200,   //电能表节假日编程事件
    0x30220200,   //电能表有功组合方式编程事件
    0x30260200,   //电能表密钥更新事件
    0x302B0200,   //电能表负荷开关误动作事件
    0x302C0200,   //电能表电源异常事件
    0x302E0200,   //电能表时钟故障事件
    0x302F0200,   //电能表计量芯片故障事件
    0x303C0200,   //广播校时事件
    0x30400200,   //零线电流异常事件
    0xFF310000,   //电能表编程事件645
};
const uint8_t event_oad_num = sizeof(event_oad_list) / sizeof(event_oad_list[0]);
