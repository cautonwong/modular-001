#include "targets/metering/stategrid_single/app/metering/metering_applications.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/profiles/stategrid_single/object/nd_obj_record.h"
#include "components/profiles/stategrid_single/object/nd_obj_freeze.h"
#include "targets/metering/stategrid_single/tools/app_resource_tool/resource_tool.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/include/context_view.h"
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
#include "domains/common/calendar.h"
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
#include "components/profiles/stategrid_single/object/param_generated/item/stategrid_parameter_item_param_table.h"
#include "components/profiles/stategrid_single/object/param_generated/item_1/stategrid_parameter_item_1_param_table.h"
//参数初始化  







//extern const uint8_t   init_Meter_Number[];//表号

#define POINTER_EMPTY(a)  if(a == NULL) { return -1; }
struct record_item_t
{
    uint16_t  event_flag_id_start;  // 事件代码
    uint16_t  event_flag_id_end;    // 事件代码2   若无填0
    uint16_t len;                   // 申请e2p时 为字节长度
    uint16_t max_depth;             // 默认最大深度
};
_Static_assert(sizeof(struct record_item_t) == 8u, "compact record entry");
struct record_item_compact_t
{
    uint16_t  event_flag_id_start;
    uint16_t  event_flag_id_end;
    uint16_t  len;
    uint16_t  max_depth;
};
struct record_item_range_t
{
    uint16_t  event_flag_id_start;
    uint16_t  event_flag_id_end;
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
const struct record_item_range_t  record_item_1[] =
{
    { MinuteFreeze1, 0 },// 分钟冻结1
    { MinuteFreeze2, 0 },// 分钟冻结2
    { MinuteFreeze3, 0 },// 分钟冻结3
    { MinuteFreeze4, 0 },// 分钟冻结4
    { MinuteFreeze5, 0 },// 分钟冻结5
    { MinuteFreeze6, 0 },// 分钟冻结6
    { MinuteFreeze7, 0 },// 分钟冻结7
    { MinuteFreeze8, 0 },// 分钟冻结8
};

//一个表格只能放在一个存储器上，注册的时候绑定设备   FLASH  其他
// 计算冻结空间大小处同步修改
struct record_flash_item_t
{
    uint16_t event_flag_id_start;
    uint16_t len_sectors;
    uint16_t max_depth;
};
const struct record_flash_item_t  record_item_2[] =
{
    { HourFreeze ,          HourFreeze_SECTION_SIZE,          254 },//小时冻结
    { DayFreeze  ,          DayFreeze_SECTION_SIZE,           365 },//日冻结
    { MonthFreeze,          MonthFreeze_SECTION_SIZE,          24 },//月冻结
};

#if defined(ND_PARAM_TABLE_ORACLE)
/* Extraction oracle: tools/generators/parameter_table.py and
 * tools/checks/check_param_tables.py parse this text. The firmware
 * compiles the generated compact table above instead. */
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
    { MeterWrS_oad                  , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_zero_pool        }, //oad列表 1+ 4*15     默认8个   电能表编程事件
    { MeterClrS_oad                 , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_PowerOffS_oad       }, //oad列表 1+ 4*15     默认8个   电能表清零事件
    { EventClrS_oad                 , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_zero_pool       }, //oad列表 1+ 4*15     默认8个   电能表事件清零事件
    { SetTimeS_oad                  , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_PowerOffS_oad        }, //oad列表 1+ 4*15     默认8个   电能表校时事件
    { DayTabWrS_oad                 , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_zero_pool       }, //oad列表 1+ 4*15     默认8个   电能表时段表编程事件
    { SeasonTabWrS_oad              , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_SeasonTabWrS_oad    }, //oad列表 1+ 4*15     默认8个   电能表时区表编程事件
    { WeekTabWrS_oad                , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_WeekTabWrS_oad      }, //oad列表 1+ 4*15     默认8个   电能表周休日编程事件
    { BillDayWrS_oad                , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_BillDayWrS_oad      }, //oad列表 1+ 4*15     默认8个   电能表结算日编程事件
    { CoverOpenS_oad                , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_CoverOpenS_oad      }, //oad列表 1+ 4*15     默认8个   电能表开盖事件
    { SwitchOffS_oad                , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_PowerOffS_oad      }, //oad列表 1+ 4*15     默认8个   电能表跳闸事件
    { SwitchOnS_oad                 , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_PowerOffS_oad       }, //oad列表 1+ 4*15     默认8个   电能表合闸事件
    { HolidayWrS_oad                , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_zero_pool      }, //oad列表 1+ 4*15     默认8个   电能表节假日编程事件
    { ActCombWrS_oad                , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_ActCombWrS_oad      }, //oad列表 1+ 4*15     默认8个   电能表有功组合方式编程事件
    { FeeTabWrS_oad                 , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_zero_pool       }, //oad列表 1+ 4*15     默认8个   电能表费率参数表编程事件
    { StepTabWrS_oad                , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_zero_pool      }, //oad列表 1+ 4*15     默认8个   电能表阶梯表编程事件
    { SecretKeyWrS_oad              , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_SecretKeyWrS_oad    }, //oad列表 1+ 4*15     默认8个   电能表密钥更新事件
    { ErrPlugCardS_oad              , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_zero_pool    }, //oad列表 1+ 4*15     默认8个   电能表异常插卡事件
    { RechargeS_oad                 , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_zero_pool       }, //oad列表 1+ 4*15     默认8个   电能表购电记录
    { RefundS_oad                   , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_zero_pool         }, //oad列表 1+ 4*15     默认8个   电能表退费记录
    { SwitchErrS_oad                , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_SwitchErrS_oad      }, //oad列表 1+ 4*15     默认8个   电能表负荷开关误动作事件
    { PowerAbnormalS_oad            , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_PowerOffS_oad  }, //oad列表 1+ 4*15     默认8个   电能表电源异常事件
    { RTCErrS_oad                   , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_CoverOpenS_oad         }, //oad列表 1+ 4*15     默认8个   电能表时钟故障事件
    { EmuErrS_oad                   , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_PowerOffS_oad         }, //oad列表 1+ 4*15     默认8个   电能表计量芯片故障事件
    { BroadcastTimeS_oad            , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_PowerOffS_oad  }, //oad列表 1+ 4*15     默认8个   广播校时事件
    { ZeroLineErrS_oad              , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_ZeroLineErrS_oad    }, //oad列表 1+ 4*15     默认8个   零线电流异常事件
    //冻结关联对象
    { MinuteFreeze_oad              , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_MinuteFreeze_oad       }, //oad列表 1+ 4*15     默认7个
    { HourFreeze_oad                , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_HourFreeze_oad         }, //oad列表 1+ 4*15
    { DayFreeze_oad                 , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_DayFreeze_oad          }, //oad列表 1+ 4*15
    { BillFreeze_oad                , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_BillFreeze_oad         }, //oad列表 1+ 4*15
    { MonthFreeze_oad               , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_MonthFreeze_oad        }, //oad列表 1+ 4*15
    { SeasonTabCutFreeze_oad        , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_DayFreeze_oad }, //oad列表 1+ 4*15
    { DayTabCutFreeze_oad           , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_DayFreeze_oad    }, //oad列表 1+ 4*15
    { FeePriceCutFreeze_oad         , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_DayFreeze_oad  }, //oad列表 1+ 4*15
    { StepCutFreeze_oad             , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_DayFreeze_oad      }, //oad列表 1+ 4*15
    { StepBillFreeze_oad            , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_StepBillFreeze_oad     }, //oad列表 1+ 4*15
    { InstantFreeze_oad             , 0x01,  ND_EVENT_OAD_LIST_BYTES, init_DayFreeze_oad      }, //oad列表 1+ 4*15
    //上报标识
    { OverCurrentAS_RptFlag         , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报标识   电能表A相过流事件
    { PowerOffS_RptFlag             , 0x01,   0x01,  init_Event_ReportFlag_3 },// 上报标识   电能表掉电事件            
    { MeterWrS_RptFlag              , 0x01,   0x01,  init_zero_pool },// 上报标识   电能表编程事件            
    { MeterClrS_RptFlag             , 0x01,   0x01,  init_zero_pool },// 上报标识   电能表清零事件            
    { EventClrS_RptFlag             , 0x01,   0x01,  init_zero_pool },// 上报标识   电能表事件清零事件        
    { SetTimeS_RptFlag              , 0x01,   0x01,  init_zero_pool },// 上报标识   电能表校时事件            
    { DayTabWrS_RptFlag             , 0x01,   0x01,  init_zero_pool },// 上报标识   电能表时段表编程事件      
    { SeasonTabWrS_RptFlag          , 0x01,   0x01,  init_zero_pool },// 上报标识   电能表时区表编程事件      
    { WeekTabWrS_RptFlag            , 0x01,   0x01,  init_zero_pool },// 上报标识   电能表周休日编程事件      
    { BillDayWrS_RptFlag            , 0x01,   0x01,  init_zero_pool },// 上报标识   电能表结算日编程事件  
    { CoverOpenS_RptFlag            , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报标识   电能表开盖事件            
    { SwitchOffS_RptFlag            , 0x01,   0x01,  init_zero_pool },// 上报标识   电能表跳闸事件            
    { SwitchOnS_RptFlag             , 0x01,   0x01,  init_zero_pool },// 上报标识   电能表合闸事件            
    { HolidayWrS_RptFlag            , 0x01,   0x01,  init_zero_pool },// 上报标识   电能表节假日编程事件      
    { ActCombWrS_RptFlag            , 0x01,   0x01,  init_zero_pool },// 上报标识   电能表有功组合方式编程事件
    { FeeTabWrS_RptFlag             , 0x01,   0x01,  init_zero_pool },// 上报标识   电能表费率参数表编程事件  
    { StepTabWrS_RptFlag            , 0x01,   0x01,  init_zero_pool },// 上报标识   电能表阶梯表编程事件      
    { SecretKeyWrS_RptFlag          , 0x01,   0x01,  init_zero_pool },// 上报标识   电能表密钥更新事件 
    { ErrPlugCardS_RptFlag          , 0x01,   0x01,  init_zero_pool },// 上报标识   电能表异常插卡事件        
    { RechargeS_RptFlag             , 0x01,   0x01,  init_zero_pool },// 上报标识   电能表购电记录            
    { RefundS_RptFlag               , 0x01,   0x01,  init_zero_pool },// 上报标识   电能表退费记录  
    { SwitchErrS_RptFlag            , 0x01,   0x01,  init_zero_pool },// 上报标识   电能表负荷开关误动作事件  
    { PowerAbnormalS_RptFlag        , 0x01,   0x01,  init_zero_pool },// 上报标识   电能表电源异常事件 
    { RTCErrS_RptFlag               , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报标识   电能表时钟故障事件 
    { EmuErrS_RptFlag               , 0x01,   0x01,  init_zero_pool },// 上报标识   电能表计量芯片故障事件
    { BroadcastTimeS_RptFlag        , 0x01,   0x01,  init_zero_pool },// 上报标识   广播校时事件 
    { ZeroLineErrS_RptFlag          , 0x01,   0x01,  init_zero_pool },// 上报标识   零线电流异常事件 
     //上报方式
    { OverCurrentAS_RptMode         , 0x01,   0x01,  init_zero_pool },// 上报方式   电能表A相过流事件
    { PowerOffS_RptMode             , 0x01,   0x01,  init_zero_pool },// 上报方式   电能表掉电事件            
    { MeterWrS_RptMode              , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表编程事件            
    { MeterClrS_RptMode             , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表清零事件            
    { EventClrS_RptMode             , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表事件清零事件        
    { SetTimeS_RptMode              , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表校时事件            
    { DayTabWrS_RptMode             , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表时段表编程事件      
    { SeasonTabWrS_RptMode          , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表时区表编程事件      
    { WeekTabWrS_RptMode            , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表周休日编程事件      
    { BillDayWrS_RptMode            , 0x01,   0x01,  init_Event_ReportMode_1 },// 上报方式   电能表结算日编程事件  
    { CoverOpenS_RptMode            , 0x01,   0x01,  init_zero_pool },// 上报方式   电能表开盖事件            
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
    { RTCErrS_RptMode               , 0x01,   0x01,  init_zero_pool },// 上报方式   电能表时钟故障事件 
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
    { MonthFreeze_period            , 0x01,  3, init_DayFreeze_period        }, //月冻结冻结 周期   3 
    { SeasonTabCutFreeze_period     , 0x01,  3, init_DayFreeze_period }, //时区表切换冻结冻结 周期   3 
    { DayTabCutFreeze_period        , 0x01,  3, init_DayFreeze_period    }, //日时段表切换冻结冻结 周期   3 
    { FeePriceCutFreeze_period      , 0x01,  3, init_DayFreeze_period  }, //费率电价切换冻结冻结 周期   3 
    { StepCutFreeze_period          , 0x01,  3, init_DayFreeze_period      }, //阶梯切换冻结冻结 周期   3 
    { StepBillFreeze_period         , 0x01,  3, init_DayFreeze_period     }, //阶梯结算冻结冻结 周期   3 
    { InstantFreeze_period          , 0x01,  3, init_InstantFreeze_period      }, //瞬时冻结冻结 周期   3                                      
    //冻结深度                    
    { MinuteFreeze_depth            , 0x01, ND_MINUTE_FREEZE_DEPTH_BYTES, init_MinuteFreeze_depth       }, //分钟冻结 深度     2*15
    { HourFreeze_depth              , 0x01,  2, init_HourFreeze_depth         }, //分钟冻结 深度     2   
    { DayFreeze_depth               , 0x01,  2, init_DayFreeze_depth          }, //分钟冻结 深度     2   
    { BillFreeze_depth              , 0x01,  2, init_BillFreeze_depth         }, //分钟冻结 深度     2   
    { MonthFreeze_depth             , 0x01,  2, init_MonthFreeze_depth        }, //分钟冻结 深度     2   
    { SeasonTabCutFreeze_depth      , 0x01,  2, init_SeasonTabCutFreeze_depth }, //分钟冻结 深度     2   
    { DayTabCutFreeze_depth         , 0x01,  2, init_SeasonTabCutFreeze_depth    }, //分钟冻结 深度     2   
    { FeePriceCutFreeze_depth       , 0x01,  2, init_SeasonTabCutFreeze_depth  }, //分钟冻结 深度     2   
    { StepCutFreeze_depth           , 0x01,  2, init_SeasonTabCutFreeze_depth      }, //分钟冻结 深度     2   
    { StepBillFreeze_depth          , 0x01,  2, init_SeasonTabCutFreeze_depth     }, //分钟冻结 深度     2   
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
    
    { Report3320_EnableList         , 0x01 ,     161  , init_Report3320_empty       }, // 3320 上报使能列表  1 + 2*80
    { Report3320_OADList1           , 0x01 ,     241  , init_Report3320_empty       }, // 3320 oad上报列表   1 + 4*60     //红外
    { Report3320_OADList2           , 0x01 ,     241  , init_Report3320_empty       }, // 3320 oad上报列表   1 + 4*60     //rs485-1
    { Report3320_OADList3           , 0x01 ,     241  , init_Report3320_empty       }, // 3320 oad上报列表   1 + 4*60     //PLC
    { Report3320_OADList4           , 0x01 ,     241  , init_Report3320_empty       }, // 3320 oad上报列表   1 + 4*60     //rs485-2
    { ActReport_Info                , 0x01 ,     4    , 0                           }, // ----未使用 主动上报 停电下缓存信息  2 + 1 + 1   主动上报标志（2） + 3320上报次数（1）+2015上报次数（1）                                                                                      
    { MinFrez_Sectors               , 0x01 ,     18   , 0                           }, //分钟冻结各方案的扇区偏移 9*2     ram也存一份                                              
    { SecurityMode_En               , 0x01 ,     1    , init_Event_ReportMode_1        }, //安全模式参数使能0-dis   1-en
    { SecurityMode_EXData           , 0x01 ,     ND_SECURITY_MODE_EXDATA_BYTES  , init_zero_pool    }, //显式安全模式参数缓存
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
    { WeekendFee                    , 0x01 ,     1    , init_Meter_Num             }, //周休日采用费率号
    { Season_Table0                 , 0x0E ,     3    , init_Season_Table0          }, //当前套时区表，≤14
    { Season_Table1                 , 0x0E ,     3    , init_Season_Table0          }, //备用套时区表，≤14
    { Day_Table00                   , 0x08 ,     42   , init_Day_Table00            }, //当前套日时段表数据
    { Day_Table10                   , 0x08 ,     42   , init_Day_Table00            }, //备用套日时段表数据
    { Meter_CT                      , 0x01 ,     4    , init_Meter_CT               }, //CT
    { Meter_PT                      , 0x01 ,     4    , init_Meter_CT               }, //PT
    { Pulse_Width                   , 0x01 ,     1    , init_Pulse_Width            }, //脉冲宽度
    { ASCII_AssetsMan               , 0x01 ,     32   , init_ASCII_Factor        }, //资产管理编码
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
    { Meter_Location2               , 0x01 ,     10   , init_Meter_Location1        }, //设备地理位置纬度
    { Meter_Location3               , 0x01 ,     5    , init_Meter_Location3        }, //设备地理位置高度
	
    { Device_descriptor             , 0x01 ,     32   , init_ASCII_MeterType      }, //设备描述符
                                                
    { Factory_No                    , 0x01 ,     4    , init_Factory_No             }, //厂家代码
    { Version_SoftWare              , 0x01 ,     4    , init_Factory_No       }, //软件版本
    { Date_SoftWare                 , 0x01 ,     6    , init_Date_SoftWare          }, //软件版本日期
    { Version_HardWare              , 0x01 ,     4    , init_Factory_No       }, //硬件版本
    { Date_HardWare                 , 0x01 ,     6    , init_Date_SoftWare          }, //硬件版本日期
    { Extend_Info                   , 0x01 ,     8    , init_Extend_Info            }, //扩展信息
                                                
    { Produced_Date                 , 0x01 ,     10   , init_Produced_Date          }, //生产日期
    { Subset_List                   , 0x01 ,     1    , init_MeterRunWord            }, //子设备列表(num+2*oi)
    { Protocol_List                 , 0x01 ,   	 ND_PROTOCOL_LIST_BYTES   , init_Protocol_List          }, //协议列表
    { FollowReport_en               , 0x01 ,     1    , init_MeterRunWord        }, //允许跟随上报
    { ActiveReport_en               , 0x01 ,     1    , init_Meter_Num        }, //允许主动上报
    { Comm_Master_en                , 0x01 ,     1    , init_Meter_Num         }, //允许与主站通讯
    { Report_channel                , 0x01 ,     ND_REPORT_CHANNEL_BYTES   , init_zero_pool         }, //上报通道
                                                
    { ImaxProtectValue              , 0x01 ,     4    , init_ImaxProtectValue       }, //继电器拉闸电流门限值
    { ImaxProtectTime               , 0x01 ,     2    , init_ImaxProtectTime        }, //超电流门限保护延时时间
    { IrAuthenTime                  , 0x01 ,     4    , init_IrAuthenTime           }, //红外认证时效
    { AuthMeth                      , 0x01 ,     1    , 0                           }, //连接认证机制
    { Bat_UseTime                   , 0x01 ,     4    , 0                           }, //电池使用时间
    { Pstart_En                     , 0x01 ,     1    , init_MeterRunWord              }, //防潜功能开关，AA关闭防潜功能，其他值打开防潜功能
    { Blt_Alarm_Byte                , 0x01 ,     4    , init_Blt_Alarm_Byte         }, //背光报警配置字

    { ToupriceTable_Changetime      , 0x01 ,     7    , init_SeasonTable_Changetime }, //两套分时费率切换时间
    { StepZone_Changetime           , 0x01 ,     7    , init_SeasonTable_Changetime }, //两套阶梯切换时间
    { Alarm_Credit1                 , 0x01 ,     4    , init_Alarm_Credit1          }, //报警金额1
    { Alarm_Credit2                 , 0x01 ,     4    , init_Alarm_Credit2          }, //报警金额2
    { HourFroze_StartTime           , 0x01 ,     5    , init_HourFroze_StartTime    }, //整点冻结起始时间
    { HourFroze_Inv                 , 0x01 ,     1    , init_HourFroze_Inv          }, //整点冻结间隔时间
    { DayFroze_Time                 , 0x01 ,     2    , init_DayFroze_Time          }, //日冻结时间
    { Remote_RelayOffTime           , 0x01 ,     2    , init_DayFroze_Time    }, //跳闸延时时间
    { ReportRstTime                 , 0x01 ,     1    , init_ReportRstTime          }, //主动上报状态字自动复位延时时间
    { Step_Num                      , 0x01 ,     1    , init_MeterRunWord               }, //阶梯数
    { ASCII_ptl645_Version          , 0x01 ,     16   , init_ASCII_ptl645_Version   }, //645协议版本号
    { ASCII_SoftWareNo              , 0x01 ,     32   , init_ASCII_Factor       }, //软件版本号
    { ASCII_HardWareNo              , 0x01 ,     32   , init_ASCII_Factor       }, //硬件版本号
    { ASCII_Factor                  , 0x01 ,     32   , init_ASCII_Factor           }, //
    { SoftWareNo_645                , 0x01 ,     8    , init_SoftWareNo_645         }, //软件备案号
    { LoadRec_Mode                  , 0x01 ,     1    , init_LoadRec_Mode           }, //负荷记录模式字
    { TimeFroze_Mode                , 0x01 ,     1    , init_TimeFroze_Mode         }, //定时冻结模式字
    { InsFroze_Mode                 , 0x01 ,     1    , init_TimeFroze_Mode          }, //瞬时冻结模式字
    { AppointFroze_Mode             , 0x01 ,     1    , init_TimeFroze_Mode      }, //约定冻结模式字
    { HourFroze_Mode                , 0x01 ,     1    , init_HourFroze_Mode         }, //整点冻结模式字
    { DayFroze_Mode                 , 0x01 ,     1    , init_TimeFroze_Mode          }, //日冻结模式字
    { LoadRec_Time                  , 0x01 ,     4    , init_LoadRec_Time           }, //负荷记录起始时间
    { LoadRec_Inv1                  , 0x01 ,     2    , init_LoadRec_Inv1           }, //第1类负荷记录间隔时间
    { LoadRec_Inv2                  , 0x01 ,     2    , init_LoadRec_Inv1           }, //第2类负荷记录间隔时间
    { LoadRec_Inv3                  , 0x01 ,     2    , init_LoadRec_Inv1           }, //第3类负荷记录间隔时间
    { LoadRec_Inv4                  , 0x01 ,     2    , init_LoadRec_Inv1           }, //第4类负荷记录间隔时间
	
    { Meter_02Password              , 0x01 ,     4    , init_Meter_02Password       }, //02级密码
    { Meter_04Password              , 0x01 ,     4    , init_Meter_04Password       }, //04级密码

    { MeterWr645_List               , 0x01,      52   , 0                           }, //编程对象列表  645  (格式同698array OAD)  

    { AuthTime_DL645                , 0x01 ,     2    , init_AuthTime_DL645         }, // 身份认证时效
    { report_stat_645_E             , 0x01 ,   108    , 0                           }, // 645上报状态字E2p地址
    { Produced_Date645              , 0x01 ,     10   , init_Produced_Date       }, // 645生产日期

    { ParaInitFinish_Flag           , 0x01 ,     4    , init_ParaInitFinish_Flag    }, // 参数初始化完成标志 5555AAAA
    

     
#else
    {0}
#endif
};
#endif /* ND_PARAM_TABLE_ORACLE */

//带备份区   mbase_block_parameter_1
#if defined(ND_PARAM_TABLE_ORACLE)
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
#endif /* ND_PARAM_TABLE_ORACLE */


#ifdef ND_PERF_PROBE
/* Host-only counters: the probe build measures the parameter-table walk. The
 * firmware build does not define ND_PERF_PROBE, so it carries neither call. */
void nd_perf_param_probe(void);
#endif

static __attribute__((noinline)) int16_t supply_param_common(
    void *instance, uint16_t id, uint32_t *addr, uint32_t *size,
    uint32_t *offset, uint8_t table)
{
    size_t lo = 0u, hi = table ? ND_SG_PARAMETER_1_PARAM_RANGE_COUNT
                               : ND_SG_PARAMETER_PARAM_RANGE_COUNT;

    (void)instance;
    POINTER_EMPTY(addr);
    *addr = 0x00;

    while (lo < hi)
    {
#ifdef ND_PERF_PROBE
        if (!table) nd_perf_param_probe();
#endif
        size_t mid = lo + (hi - lo) / 2u;
        nd_param_compact_t row;
        if (table) row = k_sg_parameter_1_param_rows[mid];
        else (void)nd_sg_parameter_param_get_row(mid, &row);
        uint32_t first = (uint32_t)row.first_id;

        if ((uint32_t)id < first)
        {
            hi = mid;
        }
        else if ((uint32_t)id >= first + (uint32_t)row.count)
        {
            lo = mid + 1u;
        }
        else
        {
            *addr = row.addr;
            POINTER_EMPTY(size);
            *size = (uint32_t)row.count * (uint32_t)row.len + 0x02u;
            POINTER_EMPTY(offset);
            *offset = ((uint32_t)id - row.first_id) * (uint32_t)row.len;
            return 1;
        }
    }
    return -1;
}

int16_t supply_parameter_info(void *instance, uint16_t id, uint32_t* addr, uint32_t* size,uint32_t *offset)
{
    return supply_param_common(instance, id, addr, size, offset, 0u);
}

#ifdef ND_PERF_PROBE
uint16_t nd_perf_parameter_ids(uint16_t *ids, uint16_t capacity)
{
    uint16_t count = 0;
    size_t i;
    uint16_t k;

    for (i = 0; i < ND_SG_PARAMETER_PARAM_RANGE_COUNT; i++)
    {
        nd_param_compact_t row;
        (void)nd_sg_parameter_param_get_row(i, &row);

        for (k = 0; k < row.count; k++)
        {
            if (count >= capacity)
            {
                return count;
            }
            ids[count++] = (uint16_t)(row.first_id + k);
        }
    }
    return count;
}
#endif

int16_t supply_parameter_1_info(void *instance, uint16_t id, uint32_t* addr, uint32_t* size,uint32_t *offset)
{
    return supply_param_common(instance, id, addr, size, offset, 1u);
}

static int16_t event_table_find(const struct record_item_t *tab, uint16_t count,
                                uint16_t event_flag, uint32_t *addr,
                                const struct record_item_t **match)
{
    uint32_t off = 0;
    if (addr == NULL) return -1;
    for (uint16_t i = 0; i < count; i++, tab++)
    {
        if ((event_flag == tab->event_flag_id_start) ||
            (event_flag == tab->event_flag_id_end))
        {
            *addr = off;
            *match = tab;
            return 1;
        }
        off += tab->len;
    }
    *addr = 0x00;
    return -1;
}

int16_t supply_event_info(void *instance, uint16_t event_flag, uint32_t* addr, uint32_t* size, uint32_t* depth)
{
    const struct record_item_t *row;
    (void)instance;
    if (event_table_find(record_item, (uint16_t)eleof(record_item), event_flag,
                         addr, &row) < 0) {
        return -1;
    }
    if (size == NULL) return -1;
    *size = row->len;
    if (depth == NULL) return -1;
    *depth = row->max_depth;
    return 1;
}

static void read_eeprom_or_zero(void *port, uint32_t addr, uint8_t *buf, uint16_t len)
{
    if (nd_get_index_port(port, addr, buf, len) < 0) {
        memset(buf, 0, len);
    }
}

int16_t supply_event_flash_1_info(void *instance, uint16_t event_flag, uint32_t* addr, uint32_t* size, uint32_t* depth)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint16_t sector_size[9];
    uint8_t tempbuf[2*8];
    uint32_t addr_index;

    if (addr == NULL) {
        return -1;
    }
    addr_index = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16));
    read_eeprom_or_zero(port, addr_index + MinFrez_Sectors, (uint8_t*)&sector_size[0], 18);
    read_eeprom_or_zero(port, addr_index + MinuteFreeze_depth, &tempbuf[0], 16);
    for (uint16_t i = 0; i < sizeof(record_item_1) / sizeof(record_item_1[0]); i++)
    {
        if ((event_flag == record_item_1[i].event_flag_id_start) ||
            (event_flag == record_item_1[i].event_flag_id_end))
        {
            *addr = sector_size[i] * 4096;
            *size = (sector_size[i + 1] > sector_size[i])
                ? (sector_size[i + 1] - sector_size[i]) * 4096 : 0x00;
            if (depth == NULL) {
                return -1;
            }
            *depth = buf_to_uint16_msb(&tempbuf[2 * i]);
            return 1;
        }
    }
    *addr = 0x00;
    return -1;
}

int16_t supply_event_flash_2_info(void *instance, uint16_t event_flag, uint32_t* addr, uint32_t* size, uint32_t* depth)
{
    uint32_t off = 0;
    (void)instance;
    if (addr == NULL) return -1;
    for (uint16_t i = 0; i < (uint16_t)eleof(record_item_2); i++) {
        const struct record_flash_item_t *row = &record_item_2[i];
        if (event_flag == row->event_flag_id_start) {
            *addr = off;
            if (size == NULL) return -1;
            *size = (uint32_t)row->len_sectors * 4096u;
            if (depth == NULL) return -1;
            *depth = row->max_depth;
            return 1;
        }
        off += (uint32_t)row->len_sectors * 4096u;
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
    info->record_head = nd_obj_record_head(record);
    return 1;
}

// 通过oad 获取 事件rcsd
// mode = 1，获取记录头；   mode=2，获取配置关联对象， mode = 3，获取所有关联对象
static void capture_head_append(uint32_t *rcsd_list,
                                const uint32_t *record_head, uint32_t scheme,
                                uint8_t head_count)
{
    for (uint8_t i = 0; i < head_count; i++)
    {
        rcsd_list[1 + i] = record_head[1 + i] | scheme;
    }
}

int get_capture_list(void *instance, uint32_t oad, uint32_t *rcsd_list, uint8_t mode)
{
    uint8_t num = 0, head_count = 0, kept = 0;
    uint8_t schemNo = get_OAD_Schem(oad);
    uint8_t filter = ((oad & 0xFFFF0000u) == 0x50020000u);
    uint32_t base_oad = (oad & 0xFFFF1FFF);
    uint32_t scheme = filter ? (oad & 0x0000E000u) : 0u;
    nd_obj_record_addr_t addr;
    const nd_obj_record_t *record;
    const uint32_t *record_head;

    if (!nd_mb_valid(instance))
    {
        return -DAR_OBJECT_NOT_EXIST;
    }
    record = nd_obj_record_find(base_oad);
    if (record == NULL || nd_obj_record_resolve(base_oad, &addr) < 0)
    {
        return -DAR_OBJECT_NOT_EXIST;
    }
    record_head = nd_obj_record_head(record);

    if ((mode & 0x01) && (record_head != NULL))
    {
        if (record_head[0] > REQ_RCSD_MAXNUM)
        {
            return -1;
        }
        head_count = (uint8_t)record_head[0];
    }

    if (mode & 0x02)
    {
        if (nd_get_index_port(instance, addr.capture, &num, 1) <= 0
            || num > REQ_RCSD_MAXNUM)
        {
            if (head_count != 0)
            {
                capture_head_append(rcsd_list, record_head, scheme, head_count);
            }
            *rcsd_list = head_count;
            return -1;
        }
        if (num != 0)
        {
            uint8_t *raw = (uint8_t *)rcsd_list;
            if (nd_get_index_port(instance, addr.capture, raw,
                                  (uint16_t)(1 + 4 * num)) <= 0)
            {
                return -1;
            }
            uint8_t *q = raw + 1 + 4 * (num - 1);
            for (uint8_t i = num; i != 0; i--)
            {
                rcsd_list[i] = buf_to_uint32_msb(q);
                q -= 4;
            }
            if (filter)
            {
                for (uint8_t i = 0; i < num; i++)
                {
                    uint32_t v = rcsd_list[1 + i];
                    if (schemNo != get_OAD_Schem(v))
                    {
                        continue;
                    }
                    rcsd_list[1 + kept] = v;
                    kept++;
                }
            }
            else
            {
                kept = num;
            }
            if (head_count != 0)
            {
                if (head_count + kept > REQ_RCSD_MAXNUM)
                {
                    kept = (uint8_t)(REQ_RCSD_MAXNUM - head_count);
                }
                memmove(&rcsd_list[1 + head_count], &rcsd_list[1],
                        (size_t)kept * sizeof(uint32_t));
                capture_head_append(rcsd_list, record_head, scheme, head_count);
            }
        }
    }
    *rcsd_list = (uint32_t)(head_count + kept);
    return 1;
}

// data_time_s 转4字节
/* ---------------------------------------------------- record conversion
 * One table and one engine decode and encode both the 698 A-XDR stored
 * record columns and the 645 wire columns. The dialect bit picks the wire
 * shape; the storage layout of each OAD is shared. */
enum rec_conv_kind {
    RC_DT, RC_VOLT, RC_CURR, RC_POWER, RC_PF, RC_FUN02, RC_FUN03,
    RC_COPY_OFF, RC_BALANCE, RC_MODE, RC_WEEKDAY, RC_PROGLIST, RC_MONTH
};

enum rec_op {
    OP_DT, OP_SCALAR, OP_AXDR, OP_COPY_OFF, OP_BALANCE, OP_MODE,
    OP_WEEKDAY, OP_PROGLIST, OP_MONTH
};

struct rec_conv_row {
    uint32_t key;
    uint8_t orig;
    uint8_t store;
    uint8_t dialects;
    uint8_t op;
    uint8_t arg;
    uint8_t mask;
};
_Static_assert(sizeof(struct rec_conv_row) == 12u, "compact conversion row");
#define REC_LEN_NONE 0xFFu
#define REC_MASK_FULL 0u
#define REC_MASK_CLASS 1u
#define REC_MASK_ANY 2u
static uint32_t rec_row_mask(uint8_t mask)
{
    static const uint32_t k_masks[3] = {
        0xFFFF1FFFu, 0xFFFF1F00u, 0xFFFFFFFFu
    };
    return k_masks[mask];
}

static const uint8_t k_scalar_tag[4] = {
    TYPE_long_unsigned, TYPE_double_long, TYPE_double_long, TYPE_long
};
static const uint8_t k_scalar_len[16] = {
    5, 7, 12, 8, 3, 5, 5, 3, 6, 9, 12, 8, 2, 3, 3, 2
};

static uint8_t rec_energy_block_num(void *instance, uint8_t clamp)
{
    uint8_t block_num = 5;
    uint32_t addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16)
                     + SeasonDay_Para + 3);
    nd_get_index_port(instance, addr, &block_num, 1);
    block_num++;
    return (clamp && block_num > 13) ? 13 : block_num;
}

static uint8_t rec_energy_sign(uint16_t oi)
{
    uint8_t q = (uint8_t)(oi >> 4);
    return (q == 0u) || ((uint8_t)(q - 3u) <= 1u);
}

static __attribute__((noinline)) int64_t rec_energy_value(const uint8_t *src, uint8_t sign_flag)
{
    uint32_t lo = ((uint32_t)src[1] << 24) | ((uint32_t)src[2] << 16)
                | ((uint32_t)src[3] << 8) | src[4];
    uint32_t hi = src[0];
    if (sign_flag && (src[0] & 0x80u)) hi |= 0xFFFFFF00u;
    return (int64_t)(((uint64_t)hi << 32) | lo);
}

static int rec_energy_convert(uint8_t dialect, void *instance,
                              uint32_t oad_req, uint32_t oad_src,
                              uint8_t *des, uint8_t *src,
                              enum format_conversion_mode mode)
{
    uint8_t attr = get_OAD_Attribute(oad_req);
    uint8_t index = (uint8_t)oad_req;
    uint16_t oi = get_OAD_OI(oad_req);

    if (dialect == 1 && ((oi & 0xFFCFu) != 0u || oi > 0x0020u)) return -1;
    uint8_t block_num = rec_energy_block_num(instance, dialect == 2);
    uint8_t is_e = (attr == 2u) || (attr == 4u);

    if ((mode == RFC_GET_ORIGINAL_LEN) || (mode == RFC_GET_STORE_LEN)) {
        if (!is_e) return 0;
        if (mode == RFC_GET_STORE_LEN) return index ? 5 : 65;
        static const uint8_t wtab[4] = { 5, 9, 4, 5 };
        uint8_t w = wtab[((dialect == 2) ? 2u : 0u) + ((attr == 4u) ? 1u : 0u)];
        uint16_t len = (uint16_t)(w * (index ? 1u : block_num));
        if (dialect == 1 && !index) len = (uint16_t)(len + 2u);
        return len;
    }
    if (dialect == 1 && block_num > 13) block_num = 13;
    if (dialect == 1 && mode == RFC_WRITE) {
        if (!is_e) return 0;
        uint8_t width = (attr == 4u) ? 5 : 4;
        uint8_t pad = (attr == 2u) ? 1 : 4;
        if (index) {
            src += pad;
            ndv_memcopy(des, src, width);
            return width;
        }
        uint8_t *p = des;
        src += (uint16_t)(2u + pad);
        for (uint8_t i = 0; i < block_num; i++) {
            ndv_memcopy(p, src, width);
            src += (uint8_t)(width + pad);
            p += width;
        }
        memset(p, 0, (uint16_t)(13u - block_num) * width);
        return (int)(13u * width);
    }
    if (mode != RFC_READ) return 0;
    if (dialect == 2 ? (attr != 2u) : !is_e) return 0;
    uint8_t sign_flag = rec_energy_sign(oi);
    if (index && (uint8_t)oad_src == 0) src += (index - 1) * 5;
    uint8_t count = index ? 1 : block_num;
    uint8_t *p = des;
    if (dialect == 1) {
        uint8_t tag = (attr == 2u)
            ? (sign_flag ? TYPE_double_long : TYPE_double_long_unsigned)
            : (sign_flag ? TYPE_long64 : TYPE_long64_unsigned);
        if (!index) {
            *p++ = TYPE_array;
            *p++ = block_num;
        }
        for (uint8_t i = 0; i < count; i++) {
            int64_t v = rec_energy_value(src, sign_flag);
            *p++ = tag;
            if (attr == 2u) {
                (void)uint32_to_buf_msb((uint32_t)nd_div_s64_u32(v, 100u), p);
                p += 4;
            } else {
                (void)uint32_to_buf_msb((uint32_t)((uint64_t)v >> 32), p);
                (void)uint32_to_buf_msb((uint32_t)v, p + 4);
                p += 8;
            }
            src += 5;
        }
    } else {
        for (uint8_t i = 0; i < count; i++) {
            int64_t v = nd_div_s64_u32(rec_energy_value(src, sign_flag), 100u);
            if (sign_flag) HEX_BCD_Signed((int32_t)v, p, 4);
            else HEX_BCD(p, (uint32_t)v);
            p += 4;
            src += 5;
        }
    }
    return (int)(p - des);
}

static const struct rec_conv_row k_rec_conv[] = {
    { 0x201E0200u, 8, 5, 1, OP_DT, 0u, REC_MASK_FULL },
    { 0x20200200u, 8, 5, 1, OP_DT, 0u, REC_MASK_FULL },
    { 0x20210200u, 8, 5, 1, OP_DT, 0u, REC_MASK_FULL },
    { 0x40000200u, 8, 5, 1, OP_DT, 0u, REC_MASK_FULL },
    { 0x201E0200u, 6, 5, 2, OP_DT, 0u, REC_MASK_FULL },
    { 0x20200200u, 6, 5, 2, OP_DT, 0u, REC_MASK_FULL },
    { 0x20210200u, 5, 5, 2, OP_DT, 0u, REC_MASK_FULL },
    { 0x40000200u, 6, 5, 2, OP_DT, 0u, REC_MASK_FULL },
    { 0x20000200u, REC_LEN_NONE, 2, 3, OP_SCALAR, RC_VOLT, REC_MASK_CLASS },
    { 0x20010200u, REC_LEN_NONE, 4, 3, OP_SCALAR, RC_CURR, REC_MASK_CLASS },
    { 0x20040200u, REC_LEN_NONE, 4, 3, OP_SCALAR, RC_POWER, REC_MASK_CLASS },
    { 0x200A0200u, REC_LEN_NONE, 2, 3, OP_SCALAR, RC_PF, REC_MASK_CLASS },
    { 0x33020206u, 0, 52, 1, OP_AXDR, 0u, REC_MASK_FULL },
    { 0x33140207u, REC_LEN_NONE, 114, 1, OP_AXDR, 1u, REC_MASK_FULL },
    { 0x40152200u, REC_LEN_NONE, 114, 1, OP_AXDR, 1u, REC_MASK_ANY },
    { 0x41162200u, REC_LEN_NONE, 20, 1, OP_AXDR, 1u, REC_MASK_ANY },
    { 0x330C0206u, 4, 7, 2, OP_COPY_OFF, 0u, REC_MASK_FULL },
    { 0xF2050201u, 1, 15, 2, OP_COPY_OFF, 0u, REC_MASK_FULL },
    { 0x41160200u, 6, 20, 2, OP_BALANCE, 0u, REC_MASK_FULL },
    { 0x41120200u, 1, 3, 2, OP_MODE, 0u, REC_MASK_FULL },
    { 0x40130200u, 1, 2, 2, OP_WEEKDAY, 0u, REC_MASK_FULL },
    { 0xFFFE0000u, 40, 52, 2, OP_PROGLIST, 0u, REC_MASK_FULL },
    { 0x20310200u, 4, 5, 2, OP_MONTH, 0u, REC_MASK_FULL },
};

static int rec_format_convert(void *instance, uint8_t *des, uint8_t *src,
                              uint32_t oad_req, uint32_t oad_src,
                              enum format_conversion_mode mode, uint8_t dialect)
{
    if (get_OAD_Class(oad_req) == 0) {
        return rec_energy_convert(dialect, instance, oad_req, oad_src, des, src, mode);
    }
    const struct rec_conv_row *row = k_rec_conv;
    for (uint8_t i = (uint8_t)eleof(k_rec_conv); i != 0; i--, row++) {
        if ((row->dialects & dialect) == 0 ||
            ((oad_req & rec_row_mask(row->mask)) != row->key)) continue;
        if (mode == RFC_GET_ORIGINAL_LEN && row->orig != REC_LEN_NONE) return row->orig;
        if (mode == RFC_GET_STORE_LEN && row->store != REC_LEN_NONE) return row->store;
        switch (row->op) {
        case OP_DT: {
            if (dialect == 2) {
                if (mode != RFC_READ) return 0;
                uint8_t tmp[8];
                uint16_t len = row->orig;
                second_to_dt_buf(buf_to_uint32_msb(src + 1), tmp);
                des[0] = BYTE_BCD((uint8_t)(buf_to_uint16_msb(tmp) - 2000u));
                for (uint8_t j = 1; j < len; j++) des[j] = BYTE_BCD(tmp[j + 1]);
                swap_buffer(des, len);
                return (int)len;
            }
            uint8_t *p = des;
            *p++ = *src++;
            if (mode == RFC_WRITE) {
                p += uint32_to_buf_msb(dt_buf_to_second(src), p);
            } else if (mode == RFC_READ) {
                p += second_to_dt_buf(buf_to_uint32_msb(src), p);
            }
            return (int)(p - des);
        }
        case OP_SCALAR: {
            uint8_t idx = (uint8_t)oad_req;
            uint8_t kind = row->arg;
            if (mode == RFC_GET_ORIGINAL_LEN) {
                return k_scalar_len[((dialect == 2) ? 8u : 0u)
                                    | ((idx != 0) ? 4u : 0u)
                                    | (uint8_t)(kind - RC_VOLT)];
            }
            if (dialect == 2) {
                if (mode != RFC_READ) return 0;
                if (kind == RC_VOLT) {
                    uint16_to_buf_lsb(shorthex_to_bcd(buf_to_uint16_msb(src)), des);
                    if (idx == 0) { memset(des + 2, 0xFF, 4); return 6; }
                    return 2;
                }
                int32_t v;
                uint8_t slen;
                if (kind == RC_PF) {
                    v = (int16_t)buf_to_uint16_msb(src);
                    slen = 2;
                } else {
                    v = (int32_t)buf_to_uint32_msb(src);
                    slen = 3;
                }
                uint8_t *p = des;
                HEX_BCD_Signed(v, p, slen);
                p += slen;
                if (idx == 0) {
                    if (kind >= RC_POWER) {
                        HEX_BCD_Signed(v, p, slen);
                        p += slen;
                    }
                    uint8_t ff = (kind == RC_PF) ? 4u : 6u;
                    memset(p, 0xFF, ff);
                    p += ff;
                }
                return (int)(p - des);
            }
            uint8_t width = row->store;
            if (mode == RFC_WRITE) {
                if (idx == 0) src += 3;
                else if (idx == 1 || (idx == 2 && kind >= RC_POWER)) src++;
                else return 0;
                ndv_memcopy(des, src, width);
                return width;
            }
            if (mode != RFC_READ) return 0;
            uint8_t reps = (kind >= RC_POWER) ? 2u : 1u;
            if (idx != 0 && idx > reps) return 0;
            uint8_t n = reps;
            uint8_t *p = des;
            if (idx == 0) {
                *p++ = TYPE_array;
                *p++ = reps;
            } else {
                n = 1;
            }
            uint8_t tag = k_scalar_tag[kind - RC_VOLT];
            for (uint8_t j = 0; j < n; j++) {
                *p++ = tag;
                ndv_memcopy(p, src, width);
                p += width;
            }
            return (int)(p - des);
        }
        case OP_AXDR: {
            if (mode == RFC_GET_ORIGINAL_LEN) return axdr_get_len(src, row->store);
            if (mode == RFC_WRITE) {
                ndv_memcopy(des, src, row->store);
                return row->store;
            }
            if (mode != RFC_READ) return 0;
            uint16_t n = row->arg ? axdr_get_len(src, row->store)
                                  : (uint16_t)(5 * src[1] + 2);
            if (n > row->store) n = 0;
            ndv_memcopy(des, src, n);
            return (int)n;
        }
        case OP_COPY_OFF:
            if (mode != RFC_READ) return 0;
            if (row->orig == 4) {
                mem_swap_cpy(des, src + 3, 4);
                return 4;
            }
            des[0] = src[12];
            return 1;
        case OP_BALANCE: {
            if (mode != RFC_READ) return 0;
            uint8_t *p = des;
            src += 2;
            for (uint8_t j = 0; j < 3; j++) {
                src += 3;
                p[1] = BYTE_BCD(src[0]); src += 2;
                p[0] = BYTE_BCD(src[0]); src++;
                p += 2;
            }
            return 6;
        }
        case OP_MODE:
            if (mode != RFC_READ) return 0;
            des[0] = swap_byte_bit(src[2]);
            return 1;
        case OP_WEEKDAY:
            if (mode != RFC_READ) return 0;
            des[0] = BYTE_BCD(src[1]);
            return 1;
        case OP_PROGLIST: {
            if (mode != RFC_READ) return 0;
            uint8_t num = src[1];
            if (num == 0 || num > 10) return 0;
            uint8_t *p = des;
            src += 3;
            for (uint8_t j = 0; j < 10; j++) {
                if (j < num) mem_swap_cpy(p, src, 4);
                else memset(p, 0xFF, 4);
                p += 4;
                src += 5;
            }
            return 40;
        }
        case OP_MONTH: {
            if (mode != RFC_READ) return 0;
            uint32_t v;
            mem_swap_cpy((uint8_t *)&v, src + 1, 4);
            HEX_BCD(des, v);
            return 4;
        }
        default: return -1;
        }
    }
    return -1;
}

int record_change_format(void *instance, uint8_t *des, uint8_t *src,
                         uint32_t oad_req, uint32_t oad_src,
                         enum format_conversion_mode mode)
{
    return rec_format_convert(instance, des, src, oad_req, oad_src, mode, 1);
}

int record_change_format_645(void *instance, uint8_t *des, uint8_t *src,
                             uint32_t oad_req, uint32_t oad_src,
                             enum format_conversion_mode mode)
{
    return rec_format_convert(instance, des, src, oad_req, oad_src, mode, 2);
}

/* The migrated handler contract takes the port request. Build one from the
 * legacy caller's context. A NULL context means the caller passed none, as
 * the 645 mapper does; ca 0xFF keeps CA_TYPE_TER() false, which is what the
 * old NULL guard produced. */

/* The generated init_direct ranges are the two ranges the hand-written
 * table wrote byte-for-byte; every other default follows the prefix/repeat
 * rule. */
static int param_init_direct(uint16_t id)
{
#if ND_SG_PARAMETER_PARAM_INIT_COUNT > 0
    size_t i;

    for (i = 0u; i < ND_SG_PARAMETER_PARAM_INIT_COUNT; i++)
    {
        uint32_t first = k_sg_parameter_param_init_ranges[i].first_id;
        if (((uint32_t)id - first) <=
            (uint32_t)(k_sg_parameter_param_init_ranges[i].last_id - first))
        {
            return 1;
        }
    }
#endif
    (void)id;
    return 0;
}

struct para_init_defaults_t
{
    uint32_t meter_const;
    uint8_t active_energy_cal_word;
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
};

static const struct para_init_defaults_t k_para_init_defaults = {
    2000, 0xA0, 5, 60, 10, 30, 2, 4, 0,
    60, 5, 99, 23, 99, 5, 10, DEF_BAUT_PLC,
    1, 0, 300, 60, 720000, 5000, 10000,
    60, 0, 3, 60, 60, 1, 60,
    0, 3600, { 0 }, true,
};

_Static_assert(nd_mbase_offset_factor_mode() -
               nd_mbase_offset_meter_const() ==
               offsetof(struct para_init_defaults_t, factor_mode),
               "para init default layout mismatch");

int para_init(void *instance )
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint16_t i,s_len;
    uint32_t s_index=0;
    int ret;
    int16_t err=0;

    v85xxp_clear_watchdog();
    
    err = Check_para_Pro(instance);
    
    //RAM部分更新

    //if (nd_mbase_metertype(m) & F_Password_En)
    //{
        //memset((nd_mbase_meterNo(m)), 0x00, 6);//表号 //由esam恢复
    //}

    
    memcpy((uint8_t *)&m->meter_const, &k_para_init_defaults,
           offsetof(struct para_init_defaults_t, factor_mode) + 1u);

    s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) +
    nd_mbase_offset_meterNo());
    s_len = nd_mbase_offset_OverCurrent_threshold() - nd_mbase_offset_meterNo();
    nd_set_offset_port(port, s_index, (uint8_t*)(nd_mbase_meterNo(m)), s_len);
    
    memset((nd_mbase_tsa(m)), 0x11, 6);//表地址
    s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) + 
    nd_mbase_offset_tsa());
    nd_set_offset_port(port, s_index, (nd_mbase_tsa(m)), 6);
    

    s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_static_eprom << 16) +
    nd_mbase_offset_OverCurrent_threshold());
    s_len = nd_mbase_offset_factor_mode() - nd_mbase_offset_OverCurrent_threshold() + sizeof(nd_mbase_factor_mode(m));
    nd_set_offset_port(port, s_index, (uint8_t*)&nd_mbase_OverCurrent_threshold(m), s_len);

    // 波特率更新标志
    nd_mbase_baud_chg(m) = 0xFF;

    //掉电保存区
    nd_mbase_sta(m) = 0; //继电器命令状态
    s_index = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_persistent_eprom << 16) + \
        nd_mbase_offset_sta()) -  nd_mbase_offset_persistent_section_start();
    nd_set_offset_port(port, s_index, (uint8_t*)&nd_mbase_sta(m), sizeof(nd_mbase_sta(m)));

    //双备份区初始化
    for(i=0; i<ND_SG_PARAMETER_1_PARAM_DEFAULT_COUNT; i++)
    {
        const nd_param_compact_t *row = &k_sg_parameter_1_param_rows[k_sg_parameter_1_param_defaults[i].row];

        v85xxp_clear_watchdog();
        s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + row->first_id);
        nd_set_index_port(port, s_index, (uint8_t *)k_sg_parameter_1_param_defaults[i].data, row->len);
    }

    v85xxp_clear_watchdog();
    //EE部分更新
    uint16_t dflt_row = 46u;
    uint32_t param_base = ((uint32_t)(DEV_EEPROM << 24) + ((uint32_t)mbase_block_parameter << 16));
    for(i=0; i<ND_SG_PARAMETER_PARAM_DEFAULT_COUNT; i++)
    {
        if (i > 0u) dflt_row = (uint16_t)(dflt_row + nd_sg_parameter_param_default_delta_at((uint8_t)(i - 1u)));
        nd_param_compact_t row;
        (void)nd_sg_parameter_param_get_row(dflt_row, &row);
        const uint8_t *p_init =
            k_sg_parameter_param_default_unique[k_sg_parameter_param_default_data[i]];
        uint16_t j, sm;

        v85xxp_clear_watchdog();
        if (param_init_direct(row.first_id))
        {
            s_index = param_base + row.first_id;
            if (row.len == ND_EVENT_OAD_LIST_BYTES)
            {
                uint8_t pad[ND_EVENT_OAD_LIST_BYTES] = { 0 };
                uint16_t copy_len = (uint16_t)(1u + 4u * p_init[0]);
                if (copy_len > sizeof(pad)) copy_len = sizeof(pad);
                memcpy(pad, p_init, copy_len);
                nd_set_index_port(port, s_index, pad, row.len);
            }
            else
            {
                nd_set_index_port(port, s_index, (uint8_t *)p_init, row.len);
            }
        }
        else
        {
            sm = ((Day_Table00 == row.first_id) || (Day_Table10 == row.first_id)) ? row.count : 1u;
            for(j=0; j<sm; j++)
            {
                s_index = param_base + row.first_id + j;
                nd_set_index_port(port, s_index, (uint8_t *)(p_init + 1), p_init[0]);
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
    static const uint16_t check_id[3] = {KeyDisplayList, Report_channel, OverCurrentAS_oad};
    uint8_t i;

    nd_board_cover_input_enable();
    if(!nd_board_cover_closed())
    {
        ret = nd_get_index_e2p_port(port, buf, mbase_block_parameter, ParaInitFinish_Flag, 2);
        if((ret > 0) && ((buf[1] != 0xaa) || (buf[0] == 0x55) || (buf[2] == 0xaa)))
        {
            return 0;
        }
        ret = Check_para_Pro(instance);
        if(ret > 0)
        {
            return 0;
        }
        if (nd_get_index_e2p_port(port, buf, mbase_block_parameter, check_id[0], 1) > 0
            || nd_get_index_e2p_port(port, buf, mbase_block_parameter, check_id[1], 1) > 0
            || nd_get_index_e2p_port(port, buf, mbase_block_parameter, check_id[2], 1) > 0)
        {
            return 0;
        }
        para_init(instance);
        reset_all_channel_baud(instance);
        buf[0] = 0x55; buf[1] = 0x55; buf[2] = 0xaa; buf[3] = 0xaa;
        nd_set_index_e2p_port(port, buf, mbase_block_parameter, ParaInitFinish_Flag, 2);
        return 1;
    }
    return 0;
    
}


//编程记录 判断  协议set和 action 调用
//set (OAD)
//action   类7  24 的 方法 4/5(OMD)；    类9 的 方法 4/5/7/8(OMD);    类21 的方法4（OAD）/7(OMD = 0xF1000700)/9（OMD = 0xF1000900）

void fr_dl645_sec_task(void *instance,  void *pipeline)
{
    uint8_t i,cilent_index, channel;
    struct mbase_control_block_t *m = nd_mb_mbase(instance);

    if (nd_mbase_auth_timeout_645(m) > 0)    
    {
        nd_mbase_auth_timeout_645(m)--;
        if (nd_mbase_auth_timeout_645(m) == 0)    
        {
            MeterWr645_obj_list_clear(instance, NULL, NULL);
        }
    }

    report_645state_reset_sec_judge(instance);

    
}

// 698协议 秒任务
void fr_dl698_sec_task(void *instance,  void *pipeline)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);

    (void)pipeline;
    if (nd_mbase_infrared_auth_timeout(m) > 0)    nd_mbase_infrared_auth_timeout(m)--;
    if (nd_mbase_term_auth_timeout(m) > 0)        nd_mbase_term_auth_timeout(m)--;
    if (nd_mbase_poweron_active_report_dly(m) < 10)     nd_mbase_poweron_active_report_dly(m)++;

    uint8_t *retry_dly = nd_mbase_active_report_retry_dly(m);
    for (uint8_t i = 0; i < 4; i++)
    {
        if (retry_dly[i] > 0)
        {
            retry_dly[i]--;
        }
    }

    uint8_t (*status)[2] = nd_mbase_connect_status(m);
    uint32_t (*esam_timeout)[2] = nd_mbase_esam_connect_timeout(m);
    uint32_t (*conn_timeout)[2] = nd_mbase_connect_timeout(m);
    uint32_t (*conn_cnt)[2] = nd_mbase_connect_timeout_cnt(m);
    for (uint8_t client = 0; client < 2; client++)
    {
        for (uint8_t channel = 0; channel < 4; channel++)
        {
            if (!status[channel][client])
            {
                continue;
            }
            if (esam_timeout[channel][client] > 0)
            {
                esam_timeout[channel][client]--;
            }
            conn_cnt[channel][client]++;
            if ((conn_cnt[channel][client] > conn_timeout[channel][client])
                || (esam_timeout[channel][client] == 0))
            {
                stategrid_dl698_disconnect(instance, client, channel);
            }
        }
    }
}

// 645协议相关的认证、上报等数据上电初始化

void fr_dl645_power_on(void *instance,  void *pipeline)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);

    nd_mbase_auth_timeout_645(m) = 0;
    memset(&(nd_mbase_rand8_645(m))[0], 0, 8);
    report_645stat_recover(instance);

}



// 698协议相关的认证、上报等数据上电初始化
void fr_dl698_power_on(void *instance,  void *pipeline)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);


    nd_mbase_infrared_auth_timeout(m) = 0;
    nd_mbase_term_auth_timeout(m) = 0;
    nd_mbase_poweron_active_report_dly(m) = 0;
    memset(nd_mbase_active_report_retry_dly(m), 0, 4);
    (nd_mbase_active_report_retry_cnt(m))[R_3011_END] = 0;
    (nd_mbase_active_report_retry_cnt(m))[R_3011_START] = 0;

    //(nd_mbase_active_report_retry_cnt(m))[R_3320] = 0; //从 e2p中获取
    //(nd_mbase_active_report_retry_cnt(m))[R_2015] = 0;

    nd_mbase_report_piid(m) = 0;
    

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
        sector = nd_freeze_scheme_units(0, offset, depth);
    }
    return (sector <= sectorMax) ? 1 : -1;
}

#define U32toBufMSB(x)  ((uint8_t)(x>>24)),((uint8_t)(x>>16)), ((uint8_t)(x>>8)), ((uint8_t)(x))

// 初始化默认数据
// 过流事件关联对象
//const uint8_t init_30050200[] = { 0x01,0x08, U32toBufMSB(0x00102201), U32toBufMSB(0x00202201), U32toBufMSB(0x20002200), U32toBufMSB(0x20012200), U32toBufMSB(0x20042200), U32toBufMSB(0x200A2200), U32toBufMSB(0x00108201), U32toBufMSB(0x00208201) };
//const uint8_t init_302B0200[] = { 0x01,0x05, U32toBufMSB(0xf2052201), U32toBufMSB(0x00102201), U32toBufMSB(0x00202201), U32toBufMSB(0x00108201), U32toBufMSB(0x00208201) };
//const uint8_t init_50020300[] = { 0x01,0x07, U32toBufMSB(0x00100401), U32toBufMSB(0x00200401), U32toBufMSB(0x20000200), U32toBufMSB(0x20010200), U32toBufMSB(0x20010400), U32toBufMSB(0x20040200), U32toBufMSB(0x200A0200) };


const uint8_t  init_MinuteFreeze_oad[]      = { 0x07, U32toBufMSB(0x00100401), U32toBufMSB(0x00200401), U32toBufMSB(0x20000200), U32toBufMSB(0x20010200), U32toBufMSB(0x20010400), U32toBufMSB(0x20040200), U32toBufMSB(0x200A0200) };
/* Shared empty 3320 report list: the first byte is the entry count (0), so
 * para_init writes one count byte and stamps a valid 0xA5A5 checksum on all
 * five 3320 list parameters instead of leaving the EEPROM record blank. */
const uint8_t  init_Report3320_empty[]                             = { 1, 0x00 };
const uint8_t  init_HourFreeze_oad[]        = { 0x02, U32toBufMSB(0x00100401), U32toBufMSB(0x00200401) };
const uint8_t  init_DayFreeze_oad[]         = { 0x03, U32toBufMSB(0x00100400), U32toBufMSB(0x00200400), U32toBufMSB(0x20040200) };
const uint8_t  init_BillFreeze_oad[]        = { 0x04, U32toBufMSB(0x00000400), U32toBufMSB(0x00100400), U32toBufMSB(0x00200400), U32toBufMSB(0x20310200) };
const uint8_t  init_MonthFreeze_oad[]       = { 0x03, U32toBufMSB(0x00000400), U32toBufMSB(0x00100400), U32toBufMSB(0x00200400), };
const uint8_t  init_StepBillFreeze_oad[]    = { 0x01, U32toBufMSB(0x20320200)};

const uint8_t  init_Event_ReportFlag_3[]    = { 0x03 };

const uint8_t  init_Event_ReportMode_1[] = { 0x01 }; // 跟随

const uint8_t  init_MinuteFreeze_period[]   = { 0x07, 0x00, 0x0F,     0x00, 0x00, 0x00,   0x00, 0x00, 0x00,   0x00, 0x00, 0x00,   0x00, 0x00, 0x00,   0x00, 0x00, 0x00,   0x00, 0x00, 0x00,   0x00, 0x00, 0x00, };   
const uint8_t  init_HourFreeze_period[]     = { 0x02, 0x00, 0x01 };
const uint8_t  init_DayFreeze_period[]      = { 0x03, 0x00, 0x01 };
const uint8_t  init_BillFreeze_period[]     = { 0x04, 0x00, 0x01 };
const uint8_t  init_InstantFreeze_period[]  = { 0x03, 0x00, 0x00 };                                           
                                                                                         
const uint8_t  init_MinuteFreeze_depth[ND_MINUTE_FREEZE_DEPTH_BYTES] = { 0x88, 0xE0,    0x00, 0x00,     0x00, 0x00,     0x00, 0x00,     0x00, 0x00,     0x00, 0x00,     0x00, 0x00,     0x00, 0x00, };
const uint8_t  init_HourFreeze_depth[] = { 0x00,0xFE };
const uint8_t  init_DayFreeze_depth[] = { 0x01,0x6D };
const uint8_t  init_BillFreeze_depth[] = { 0x00,0x0C };
const uint8_t  init_MonthFreeze_depth[] = { 0x00,0x18};
const uint8_t  init_SeasonTabCutFreeze_depth[] = { 0x00,0x02 };


const uint8_t  init_InstantFreeze_depth[] = { 0x00,0x03 };

const uint8_t  init_BeforSet_SeasonT [ND_BEFOR_SET_SEASON_T_BYTES] = { 0x01,0x01,0x02,0x03,0x11,0x01,0x11,0x01,0x11,0x11};



const uint8_t  init_AuthTime_DL645[] = {  0x1E, 0x00 };




const uint8_t  init_OverCurrentAS_oad[] = { 0x08, U32toBufMSB(0x00102201), U32toBufMSB(0x00202201), U32toBufMSB(0x20002200), U32toBufMSB(0x20012200), U32toBufMSB(0x20042200), U32toBufMSB(0x200A2200), U32toBufMSB(0x00108201), U32toBufMSB(0x00208201) };
const uint8_t  init_PowerOffS_oad[]     = { 0x02, U32toBufMSB(0x00102201), U32toBufMSB(0x00202201)};
const uint8_t  init_SeasonTabWrS_oad[]  = { 0x01, U32toBufMSB(0x40152200)};
const uint8_t  init_WeekTabWrS_oad[]    = { 0x01, U32toBufMSB(0x40132200) };
const uint8_t  init_BillDayWrS_oad[]    = { 0x01, U32toBufMSB(0x41162200) };
const uint8_t  init_CoverOpenS_oad[]    = { 0x04, U32toBufMSB(0x00102201), U32toBufMSB(0x00202201), U32toBufMSB(0x00108201), U32toBufMSB(0x00208201)};
const uint8_t  init_ActCombWrS_oad[]    = { 0x01, U32toBufMSB(0x41122200) };
const uint8_t  init_SecretKeyWrS_oad[]  = { 0x01, U32toBufMSB(0xF1002400) };
const uint8_t  init_SwitchErrS_oad[]    = { 0x05, U32toBufMSB(0xF2052201), U32toBufMSB(0x00102201), U32toBufMSB(0x00202201), U32toBufMSB(0x00108201), U32toBufMSB(0x00208201) };
const uint8_t  init_ZeroLineErrS_oad[]  = { 0x02, U32toBufMSB(0x20012201), U32toBufMSB(0x20012400) };






// 获取事件参数配置表
int get_event_para_pack(void *instance, uint32_t oad, struct event_para_pack_t *para_pack)
{
    static const struct evp_entry {
        uint16_t oi;
        uint16_t off;
        uint8_t tag;
        uint8_t len;
    } entries[] = {
        { 0x3005u, nd_mbase_offset_OverCurrent_threshold(), TYPE_double_long, 4 },
        { 0x3005u, nd_mbase_offset_OverCurrent_duration_para(), TYPE_unsigned, 1 },
        { 0x3011u, nd_mbase_offset_PowerOffS_duration_para(), TYPE_unsigned, 1 },
        { 0x302Fu, nd_mbase_offset_EmuErrS_duration_para(), TYPE_unsigned, 1 },
        { 0x3040u, nd_mbase_offset_ZeroLineErrS_Current_threshold(), TYPE_double_long, 4 },
        { 0x3040u, nd_mbase_offset_ZeroLineErrS_rate_threshold(), TYPE_long_unsigned, 2 },
        { 0x3040u, nd_mbase_offset_ZeroLineErrS_duration_para(), TYPE_unsigned, 1 },
    };
    uint16_t OI = (uint16_t)(oad >> 16);

    if (!nd_mb_valid(instance)) {
        return -1;
    }
    uint8_t *base = (uint8_t *)nd_mb_mbase(instance);
    struct para_698_tag_t *ep = para_pack->event_para;
    uint8_t n = 0;
    for (uint8_t i = 0; i < eleof(entries); i++) {
        const struct evp_entry *e = &entries[i];
        if (e->oi != OI) {
            continue;
        }
        ep[n].tag = e->tag;
        ep[n].ctrlblock_para = base + e->off;
        ep[n].datalen = e->len;
        n++;
    }
    if (n == 0) {
        return -1;
    }
    para_pack->para_num = n;
    return 1;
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

uint8_t read_event_report_flag_mode(void *instance, uint32_t oad, uint8_t mode)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t value = 0;
    uint32_t AddrID;

    if (!nd_mb_valid(instance)) return 0xFF;
    struct record_storage_id_info_t *info =
        (struct record_storage_id_info_t *)(void *)
            ((stategrid_context_t *)instance)->work.verify;
    if (get_record_id_info(instance, oad, info) <= 0) return 0xFF;
    AddrID = (mode == 0) ? info->rpt_flag : info->rpt_mode;
    if (AddrID == 0) return 0;
    nd_get_index_port(port, AddrID, &value, 1);
    return value;
}

uint8_t get_event_oad_class(uint32_t oad)
{
    uint16_t OI;
    OI = get_OAD_OI(oad);

    if (((OI >= 0x3000) && (OI <= 0x3008)) || (OI == 0x300B))
    {
        return 24;
    }
    return 7;
}

int check_record_item_support(void *instance, uint32_t oad)
{
    struct record_storage_id_info_t  record_id_info;
    int ret;

    ret = get_record_id_info(instance, oad, &record_id_info);
    if (ret <= 0)
    {
        return -DAR_OBJECT_NOT_EXIST;
    }
    return 1;
}

int check_record_table_oad__support(void *instance, uint32_t oad)
{
    struct record_storage_id_info_t  record_id_info;
    int ret;
    uint16_t OI;
    uint8_t index, attr, OadClass = 7, ndv_class, Schem = 0;

    ret = get_record_id_info(instance, oad, &record_id_info);
    if (ret <= 0)
    {
        return -DAR_OBJECT_NOT_EXIST;
    }

    OI = get_OAD_OI(oad);
    attr = get_OAD_Attribute(oad);
    ndv_class = get_OAD_Class(oad);
    index = get_OAD_Index(oad);
    Schem = get_OAD_Schem(oad);

    if (ndv_class == 5)
    {
        OadClass = 9;
    }
    else if(ndv_class == 3)
    {
        OadClass = 7;
        if (((OI >= 0x3000) && (OI <= 0x3008)) || (OI == 0x300B))
        {
            OadClass = 24;
        }
    }

    if((index != 0)||(Schem != 0))
    {
        return -DAR_OTHERS_ERROR;
    }

    if ((OadClass == 9) || (OadClass == 7))
    {
        if ((attr != 2))
        {
            return -DAR_OTHERS_ERROR;
        }
    }
    else if(OadClass == 24)
    {
        if ((attr != 7))
        {
            return -DAR_OTHERS_ERROR;
        }
    }

    return 1;
}

typedef struct
{
    uint16_t    s_index;
    uint16_t    oad;
    uint8_t     atr;
    uint8_t     tag;
    uint8_t     len;
} general_get4;

static const general_get4 general_get4_talble[] =
{
    User_Number,               0x4003,     0x02,   TYPE_octet_string,      6,
    SeasonTable_Changetime,    0x4008,     0x02,   TYPE_date_time_s,       7,
    DayTable_Changetime,       0x4009,     0x02,   TYPE_date_time_s,       7,
    Meter_Num,                 0x4010,     0x02,   TYPE_unsigned,          1,
    Weekend,                   0x4012,     0x02,   TYPE_bit_string,        1,
    WeekendFee,                0x4013,     0x02,   TYPE_unsigned,          1,
    Meter_CT,                  0x401C,     0x02,   TYPE_double_long_unsigned,   4,
    Meter_PT,                  0x401D,     0x02,   TYPE_double_long_unsigned,   4,
    Pulse_Width,               0x4102,     0x02,   TYPE_unsigned,          1,
    ASCII_AssetsMan,           0x4103,     0x02,   TYPE_visible_string,    32,
    ASCII_Un,                  0x4104,     0x02,   TYPE_visible_string,    6,
    ASCII_Ib,                  0x4105,     0x02,   TYPE_visible_string,    6,
    ASCII_Imax,                0x4106,     0x02,   TYPE_visible_string,    6,
    ASCII_Imin,                0x4106,     0x03,   TYPE_visible_string,    6,
    ASCII_Itr,                 0x4106,     0x04,   TYPE_visible_string,    6,
    ASCII_AccuracyClass1,      0x4107,     0x02,   TYPE_visible_string,    4,
    Meter_Const1,              0x4109,     0x02,   TYPE_double_long_unsigned,   4,
    ASCII_MeterType,           0x410B,     0x02,   TYPE_visible_string,    32,
    SoftWareNo,                0x4111,     0x02,   TYPE_visible_string,    16,
    Meter_Password,            0x4401,     0x02,   TYPE_visible_string,    8,
};

int general_get_4_para(void *ctx, uint32_t id, uint8_t *buf)
{
    void *port = ctx;
    uint16_t oad,i;
    uint8_t attribute;
    uint8_t* p = buf;
    uint32_t addr=0;

    switch(id)
    {
        case 0x40132200:
            addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + BeforSet_WeekTab);
            nd_get_index_port(port, addr, p, 2);
            p += 2;
            return (p-buf);
        case 0x41122200:
            addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + BeforSet_ActCom);
            nd_get_index_port(port, addr, p, 3);
            p += 3;
            return (p-buf);
        default:
            break;
    }

    oad = (uint16_t)((id & 0xFFFF0000) >> 16);
    attribute = (uint8_t)((id & 0x0000FF00) >> 8);

    for(i=0; i < sizeof(general_get4_talble)/sizeof(general_get4); i++)
    {
        if((oad == general_get4_talble[i].oad) && (attribute == general_get4_talble[i].atr))
        {
            if(0x4401 == oad)   return -DAR_RW_REJECT;
            *p++ = general_get4_talble[i].tag;
            if((general_get4_talble[i].tag == TYPE_octet_string) || (general_get4_talble[i].tag == TYPE_visible_string))
            {
                *p++ = general_get4_talble[i].len;
            }
            else if(general_get4_talble[i].tag == TYPE_bit_string)
            {
                *p++ = general_get4_talble[i].len * 8;
            }
            addr = ((DEV_EEPROM << 24) + (mbase_block_parameter << 16) + general_get4_talble[i].s_index);
            nd_get_index_port(port, addr, p, general_get4_talble[i].len);
            p = p + general_get4_talble[i].len;
            return (p-buf);
        }
    }
    return -1;
}
