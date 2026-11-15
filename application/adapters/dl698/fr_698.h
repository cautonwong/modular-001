#ifndef __FR_698_H__
#define __FR_698_H__

#include "fr_698_context.h"
#include "fr_698_message.h"
#include "fr_axdr.h"
#include "fr_698_comm.h"

#define is_scrambler_set(ctrl) ((((ctrl)>>3)&0x01) != 0)
#define DIR(ctrl)  ((((ctrl)>>7)&0x01))
#define PRM(ctrl)  ((((ctrl)>>6)&0x01))
#define get_addr_type(ctrl)  (((ctrl)&0xC0) >>6)

#define is_cmd(ctrl)  (((ctrl)&0x03) != 3)

#define is_segment_set(ctrl)  ((((ctrl)>>5)&0x01) != 0)
#define clr_segment(ctrl)  ((ctrl) &= 0xDF)
#define set_segment(ctrl)  ((ctrl) |= (1<<5))
#define get_segment_no(s)  ((s) & 0x0fff)
#define set_segment_no(s)  ((s)=((s) & 0xfff))
#define get_segment_type(s)  (((s)>>14)&0x03)
#define is_confirm_segment(s)  ((((s)>>14)&0x03) == 2)
#define is_first_segment(s)  ((((s)>>14)&0x03) == 0)
#define is_middle_segment(s)  ((((s)>>14)&0x03) == 3)
#define is_last_segment(s)  ((((s)>>14)&0x03) == 1)
#define set_first_segment_no(s)  do{set_segment_no(s);((s) |= (0<<14));}while(0)
#define set_middle_segment_no(s)  do{set_segment_no(s);((s) |= (3<<14));}while(0)
#define set_last_segment_no(s)  do{set_segment_no(s);((s) |= (1<<14));}while(0)
#define set_confirm_segment(s)  ((s) |= (0x8000))
#define FC_CODE(ctrl)  ((ctrl)&0x07)

#define CA_TYPE_TER(ca)     (((ca)&0xF0) == 0)

#define SA_TYPE(SA)         (((SA)&0xC0)>>6) //0-单地址 1-通配地址 2-组地址 3-广播地址
#define SA_LOGIC(SA)        (((SA)&0x30)>>4)
#define SA_LOGIC_TYPE(SA)   (((SA)&0x20)>>5)
#define SA_LEN(SA)          (((SA))&0x0f)

#define APDU_OFFSET(SA)    (9 + SA_LEN(SA))

#define get_OAD_OIA1(oad)       (uint8_t)(((oad)&0xF0000000)>>28)
#define get_OAD_Class(oad)      (uint8_t)(((oad)&0xF0000000)>>28)
#define get_OAD_Attribute(oad)  (uint8_t)(((oad)&0x00001F00)>>8)
#define get_OAD_Index(oad)      (uint8_t)(((oad)&0x000000FF))
#define get_OAD_Schem(oad)      (uint8_t)(0x07 & (uint8_t)((oad) >> 13))
#define get_OAD_OI(oad)         ((uint16_t)(((oad)&0xFFFF0000) >> 16))

#define ignore_OAD_Schem(oad)   (uint32_t)((oad)&0xFFFF1FFF)




/** data-assess-result */
enum dl698_dar_t
{
    DAR_SUCCESS = 0,                        /**< 成功 （ 0）， */
    DAR_HARDWARE_INVALID = 1,               /**< 硬件失效 （ 1）， */
    DAR_TEMP_INVALID = 2,                   /**< 暂时失效 （ 2）， */
    DAR_RW_REJECT = 3,                      /**< 拒绝读写 （ 3）， */
    DAR_OBJECT_UNDEF = 4,                   /**< 对象未定义 （ 4）， */
    DAR_IC_ERROR = 5,                       /**< 对象接口类不符合 （ 5）， */
    DAR_OBJECT_NOT_EXIST = 6,               /**< 对象不存在 （ 6）， */
    DAR_TYPE_NOT_MATCH = 7,                 /**< 类型不匹配 （ 7）， */
    DAR_BUFFER_OVERFLOW = 8,                /**< 越界 （ 8）， */
    DAR_BLOCK_DATA_UNUSED = 9,              /**< 数据块不可用 （ 9）， */
    DAR_BLOCK_TRANSFER_CANCEL = 10,         /**< 分帧传输已取消 （ 10）， */
    DAR_NOT_IN_BLOCK_TRANSFER_STATE = 11,   /**< 不处于分帧传输状态 （ 11）， */
    DAR_BLOCK_WRITE_CANCEL = 12,            /**< 块写取消 （ 12）， */
    DAR_BLOCK_WRITE_STATE_NOT_EXIST = 13,   /**< 不存在块写状态 （ 13）， */
    DAR_BLOCK_NUM_INVALID = 14,             /**< 数据块序号无效 （ 14）， */
    DAR_UNAUTHORIZED = 15,                  /**< 密码错/未授权 （ 15）， */
    DAR_COMM_SPEED_CANNOT_CHANGE = 16,      /**< 通信速率不能更改 （ 16）， */
    DAR_TIME_ZONE_EXCEED = 17,              /**< 年时区数超 （ 17）， */
    DAR_DAY_INTERVAL_EXCEED = 18,           /**< 日时段数超 （ 18）， */
    DAR_TARIFF_NUM_EXCEED = 19,             /**< 费率数超 （ 19）， */
    DAR_SECURITY_AUTH_NOT_MATCH = 20,       /**< 安全认证不匹配       （20）， */
    DAR_REPEAT_TOPUP = 21,                  /**< 重复充值 */
    DAR_ESAM_CHECK_FAILED = 22,             /**< ESAM验证失败        （22）, */
    DAR_SECURITY_AUTH_FAILED = 23,          /**< 安全认证失败        （23）， */
    DAR_CUSTOMER_NUM_NOT_MATCH = 24,        /**< 客户编号不匹配      （24）， */
    DAR_TOPUP_TIMES_ERROR = 25,             /**< 充值次数错误        （25）， */
    DAR_TOPUP_EXCEED_MAX_VALUE = 26,        /**< 购电超囤积 */
    DAR_ADDRESS_ABNORMAL = 27,              /**< 地址异常 */
    DAR_SYMMETRIC_DESCRYPT_ERROR = 28,      /**< 对称解密错误        （28）， */
    DAR_ASYMMETRIC_DESCRYPT_ERROR = 29,     /**< 非对称解密错误      （29）， */
    DAR_SIGNATURE_ERROR = 30,               /**< 签名错误            （30）， */
    DAR_METER_SUSPEND = 31,                 /**< 电能表挂起 */
    DAR_TIME_TAG_INVALID = 32,              /**< 时间标签无效         (32)， */
    DAR_REQUEST_TIMEOUT = 33,               /**< 请求超时             （33），*/
    DAR_ESAM_P1P2_ERROR = 34,               /**< ESAM的P1P2不正确    （34），*/
    DAR_ESAM_LC_ERROR = 35,                 /**< ESAM的LC错误        （35），*/

    /*自扩*/
    DAR_EX_TAG_ERROR = 251,                 /**< tag错误（252），*/
    DAR_EX_OI_INVALID = 252,                /**< OI无效   （252），*/
    DAR_EX_STORAGE_DEPTH_ERROR = 253,       /**< 分钟冻结存储空间不足（253），*/
    DAR_EX_READ_WRITE_ERROR = 254,          /**< fs读写函数错        （254），*/
    /*自扩结束*/

    DAR_OTHERS_ERROR = 255,                 /**< 其它 （ 255） */
};

enum dl698_fr_err_t
{
    FRM_OK = 0,
    FRM_RSP_ERR = -1,
    FRM_HEADER_ERR = -1,
    FRM_LEN_ERR1 = -2,//长度太小
    FRM_LEN_ERR2 = -3,//长度超出
    FRM_CTRL_ERR = -4,//控制码错误
    FRM_TIME_TAG_ERR = -5,//时间标签超时

};



enum dlt698_command_e
{
    //LINK-APDU
    LINK_Request            = 1,
    LINK_Response           = 129,
    //Client-APDU
    CONNECT_Request         = 2,
    RELEASE_Request         = 3,
    GET_Request             = 5,
    SET_Request             = 6,
    ACTION_Request          = 7,
    REPORT_Response         = 8,
    PROXY_Request           = 9,
    COMPACT_GET_Request     = 69,
    COMPACT_SET_Request     = 70,
    COMPACT_PROXY_Request   = 73,
    ERROR_C_Response        = 110,
    //Server-APDU
    CONNECT_Response        = 130,
    RELEASE_Response        = 131,
    RELEASE_Notification    = 132,
    GET_Response            = 133,
    SET_Response            = 134,
    ACTION_Response         = 135,
    REPORT_Notification     = 136,
    PROXY_Response          = 137,
    COMPACT_GET_Response    = 197,
    COMPACT_SET_Response    = 198,
    COMPACT_PROXY_Response  = 201,
    ERROR_S_Response        = 238,
    //SECURITY-APDU
    SECURITY_Request        = 16,
    SECURITY_Response       = 144,
#if WIN32
    TEST_CASE_Request       = 255
#endif
};

enum sec
{
    SECURITY_CHOICE_0_Plaintext  = 0,    //明文数据单元
    SECURITY_CHOICE_1_Ciphertext = 1,    //密文数据单元
};


enum unit_type_t
{
    unit_year      = 1,
    unit_month     = 2,
    unit_week      = 3,
    unit_day       = 4,
    unit_hour      = 5,
    unit_minute    = 6,
    unit_second    = 7,
    unit_angle     = 8,   /**< 度 */
    unit_tempture  = 9,   /**< 温度 */
    unit_currency  = 10,  /**< 货币 */
    unit_W         = 27,  /**< 有功功率,W */
    unit_kW        = 28,  /**< 有功功率,kW */
    unit_VA        = 29,  /**< 视在功率,VA */
    unit_kVA       = 30,  /**< 视在功率,kVA */
    unit_var       = 31,  /**< 无功功率,var */
    unit_kvar      = 32,  /**< 无功功率,kvar */
    unit_kWh       = 33,  /**< 有功电能,kWh */
    unit_kVAh      = 34,  /**< 视在电能,kVAh */
    unit_kvarh     = 35,  /**< 无功电能,kvarh */
    unit_A         = 36,  /**< 电流（ I） */
    unit_V         = 38,  /**< 电压（ U） */
    unit_Hz        = 47,  /**< 频率 */
    unit_percent   = 51,  /**< 百分比 % */
    unit_byte      = 52,  /**< 字节 */
    unit_price     = 54,  /**< 电价 */
    unit_Ah        = 55,  /**< 安时 */
                          
    unit_ohters    = 254, /**< 其他单位 */
    unit_undefined = 255  /**< 无单位、缺单位、计数 */
};


#if WIN32
#define TEST_CASE_ID 0xFAFAFAFA
#endif

enum sa_type_e
{
    SA_TYPE_SINGLE      = 0,    //0-单地址 
    SA_TYPE_GENERAL     = 1,    //1-通配地址 
    SA_TYPE_GROUP       = 2,    //2-组地址 
    SA_TYPE_BROADECAST  = 3,    //3-广播地址
};

#define WILDCARD_NULL               0x00
#define WILDCARD_YEAR               0x01
#define WILDCARD_MONTH              0x02
#define WILDCARD_DAY                0x04
#define WILDCARD_WEEK               0x08
#define WILDCARD_HOUR               0x10
#define WILDCARD_MINUTE             0x20
#define WILDCARD_SECOND             0x40
#define WILDCARD_MILLISECOND        0x80
#define WILDCARD_ALL                0xFF

#pragma pack(push, 1)
struct oad_t
{
    union
    {
        //00H表示整个属性全部内容。
        //如果属性是一个结构或数组，01H指向对象属性的第一个元素；
        //如果属性是一个记录型的存储区，非零值n表示最近第n次的记录。
        uint8_t  index;
        uint8_t  no : 5; //属性编号  取值0…31，其中0表示整个对象属性，即对象的所有属性；
        uint8_t  attr : 3;//属性特征
        uint16_t oi;
    }s;

    uint32_t id;
    struct coder_t* coder;
};

// 分钟冻结关联对象 数据信息包
struct frozen_obj_t
{
    uint16_t PeriodId;
    uint16_t PeriodLen;
    uint16_t CaptureId;
    uint16_t CaptureLen;
    uint16_t DepthId;
    uint16_t DepthLen;
};


/** 日期和时间的十六进制格式。 */
/** year = FFFF表示无效。 */
/** month、day、hour、minute、second = FF表示无效。 */
struct data_time_s_t
{
    uint8_t  second;
    uint8_t  minute;
    uint8_t  hour;
    uint8_t  day;
    uint8_t  month;
    uint16_t year;
};

struct para_698_tag_t
{
    uint8_t tag;
    uint8_t* ctrlblock_para;
    uint8_t datalen;  //数据长度 不包含tag
};


struct connect_request_t
{
    uint16_t pro_ver;
    uint8_t  protocal_conformance[8];   //期望的协议一致性块 ∷=bit-string(SIZE(64))
    uint8_t  function_conformance[16];  //期望的功能一致性块 ∷=bit-string(SIZE(128))
    uint16_t send_frm_size;             //客户机发送帧最大尺寸 long-unsigned
    uint16_t recv_frm_size;             //客户机接收帧最大尺寸 long-unsigned
    uint8_t  client_win_size;           //客户机接收帧最大窗口尺寸 unsigned
    uint16_t client_apdu_size;          //客户机最大可处理帧尺寸 long-unsigned
    uint32_t connect_time;              //期望的应用连接超时时间 double-long-unsigned，
    uint8_t  connect_mode;              //认证模式enum connect_mode_e
};



enum security_result_t
{
    DL698_SEC_SUCCESS               = 0,     // 允许建立应用连接 
    DL698_SEC_PASSWORD_ERR          = 1,     // 密码错误 
    DL698_SEC_SYMMETRIC_DECODE_ERR  = 2,     // 对称解密错误 
    DL698_SEC_ASYMMETRIC_DECODE_ERR = 3,     // 非对称解密错误
    DL698_SEC_SIGNATURE_ERR         = 4,     // 签名错误 
    DL698_SEC_VERSION_NOT_MATCH     = 5,     // 协议版本不匹配 
    DL698_SEC_ESM_ERR               = 6,     // ESAM 
    DL698_SEC_OTHERS_ERR            = 255,   // 其他错误 
};


///////////////////////////////////




enum dl698_unit_e
{
    second_e= 0,   //秒 （0），
    minute_e= 1,   //分 （1），
    hour_e  = 2,   //时 （2），
    day_e   = 3,   //日 （3），
    month_e = 4,   //月 （4），
    year_e  = 5,   //年 （5）
};


struct dl698_ti_t
{
    uint8_t  unit;      // 单位 dl698_unit_e
    uint16_t ti_val;    // 间隔值 long - unsigned
};

struct dl698_date_time_t
{
    uint16_t year;
    uint8_t month;
    uint8_t day_of_month;
    uint8_t day_of_week;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    uint16_t milliseconds;
};

struct dl698_date_time_s_t
{
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
};

struct dl698_date_t
{
    uint16_t year;
    uint8_t month;
    uint8_t day_of_month;
    uint8_t day_of_week;
};

struct dl698_time_t
{
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
};

struct event_para_pack_t
{
    struct para_698_tag_t event_para[10]; //预留10个参数
    uint8_t para_num;
};

enum auth_type_t
{
    AUTH_SID_MAC = 0,
    AUTH_RN      = 1,
    AUTH_RN_MAC  = 2,
    AUTH_SID     = 3,
};






//---- 上报相关
//上报数据内容类型
enum active_report_type_t {
    R_3320 = 0,
    R_2015 = 1,
    R_3011_END = 2,
    R_3011_START = 3,
};

//事件上报标志
enum report_flag_t {
    NO_RPT = 0,     //不上报
    START_RPT = 1,  //发生上报
    END_RPT = 2,    //恢复上报
    ALL_RPT = 3,    //发生恢复均上报
};
//事件上报方式
enum report_mode_t {
    ACTIVE_RPT = 0,     //主动上报
    FOLLOW_RPT = 1,     //跟随上报
};
//
/**主动上报 请求类型 active_report_CMDtype */
#define  ACTIVE_REPORT_3320            (1 << R_3320)
#define  ACTIVE_REPORT_2015            (1 << R_2015)
#define  ACTIVE_REPORT_3011_END        (1 << R_3011_END)//掉电恢复
#define  ACTIVE_REPORT_3011_START      (1 << R_3011_START)//掉电发生



// 2015跟随上报状态字 // 
#define RPT_2015_ESAM_ERR           (1<<(31 -1 ))//(BIT1) //ESAM错误    
#define RPT_2015_RTC_BATTERY_LOW    (1<<(31 -3 ))//(BIT3) //时钟电池欠压    
#define RPT_2015_MEMORIZER_ERR      (1<<(31 -5 ))//(BIT5) //存储器故障或损
#define RPT_2015_READ_BATTERY_LOW   (1<<(31 -8 ))//(BIT8) //停电抄表电池欠压   
#define RPT_2015_OVERDRAFT          (1<<(31 -9 ))//(BIT9) //透支状态    
#define RPT_2015_SWITCH_OFF_SUCCEES  (1<<(31 -14 ))//(BIT14) //跳闸成功   
#define RPT_2015_SWITCH_ON_SUCCEES  (1<<(31 -15 ))//(BIT15) //合闸成功  


#define REQ_RCSD_MAXNUM 30 //待调整 单相
#define SecurityMode_EXData_LEN 101 


//厂家扩展 ------------OI  
#if 0
0xFF310000   //电能表编程事件645 

0xFFFE0000   //电能表编程列表645
0xFFFE0001   //操作者代码645          4 字节



#endif


// 上报相关
extern uint8_t report_2015state_update(struct instance_t* instance, uint32_t mask);
extern void report_3320list_add(struct instance_t* instance,uint32_t oad);
extern uint8_t active_report_3320list_confirmed(struct instance_t* instance);
extern uint8_t report_3320list_confirmed(struct instance_t* instance, uint8_t cnl, uint32_t oad, uint8_t confirm_SUB_event);
extern uint8_t report_3320list_confirmed_All_channel(struct instance_t* instance, uint32_t oad);
extern int fr_handle_report_response(struct instance_t* instance, struct pipeline_t* pipeline, nd_dl698_msg_t* mesg);
extern void EventOut_698_check(struct instance_t* instance);
extern void report_3320list_2015state_clear(struct instance_t* instance);
extern void clear_active_report_time_count(struct instance_t* instance, enum active_report_type_t type);
extern int active_report_handle(struct instance_t* instance);

extern int get_report_apdu(struct instance_t* instance, struct pipeline_t* pipeline, nd_dl698_msg_t* mesg);

extern void update_connect_timeout_cnt(struct instance_t* instance, struct pipeline_t* pipeline, nd_dl698_msg_t* mesg);

extern int get_event_para_pack(struct instance_t* instance, uint32_t oad, struct event_para_pack_t *para_pack);

extern uint8_t get_event_oad_class(uint32_t oad);



extern struct connect_request_t cfg_connect;
extern const struct connect_request_t default_connect;
extern int fr_security_encode(struct instance_t* instance, struct pipeline_t* pipeline, nd_dl698_msg_t* mesg);
extern uint32_t dt_buf_to_second(uint8_t* dt);
extern int second_to_dt_buf(uint32_t timesec, uint8_t* dt);
extern uint8_t fr_698_current_connect_status_get(struct instance_t* instance, struct pipeline_t* pipeline, uint8_t client_index);
extern struct connect_request_t get_default_connect_para(uint8_t channel);


int dl698_report_list_read(uint16_t channel, uint8_t* buffer, uint16_t length);
int dl698_report_list_write(uint16_t channel, const uint8_t* buffer, uint16_t length);
extern int get_capture_list(struct instance_t* instance, uint32_t oad, uint32_t *rcsd_list, uint8_t mode);
extern uint8_t read_event_report_flag_mode(struct instance_t* instance, uint32_t oad, uint8_t mode);
extern int get_capture_list(struct instance_t* instance, uint32_t oad, uint32_t *rcsd_list, uint8_t mode);
extern uint8_t get_upreport_esam_rn_mac(struct instance_t* instance, uint8_t *apdu, uint8_t apdu_len , uint8_t *dst);
extern uint8_t read_event_report_flag_mode(struct instance_t* instance, uint32_t oad, uint8_t mode);
extern uint8_t fr_698_get_logic_name(uint8_t *buf, uint16_t OI);
extern int read_record_data_form_698_protocol(struct instance_t* instance, uint8_t* buf, uint32_t Record_oad, uint32_t capture_oad, uint8_t last_no, uint16_t bufsize);
extern int check_record_table_oad__support(struct instance_t* instance, uint32_t oad);
int fr_handle_disconnect_all_channel(struct instance_t* instance, struct pipeline_t* pipeline, uint8_t client_index);
int fr_handle_disconnect2(struct instance_t* instance, struct pipeline_t* pipeline, uint8_t client_index, uint8_t channel);
int check_oad(uint32_t oad);
int fr_rx_698_entry(struct instance_t* instance, struct pipeline_t* pipeline, nd_dl698_msg_t* mesg);
int fr_tx_698_entry(struct instance_t* instance, struct pipeline_t* pipeline, nd_dl698_msg_t* mesg);
int GET_record_sel_1(struct instance_t* instance, uint32_t oad, uint8_t* buf, struct rsd_info_t *rsd_info, uint32_t *rcsd_info, uint16_t buf_size, void *ctx);
int GET_record_sel_2(struct instance_t* instance, uint32_t oad, uint8_t* buf, struct rsd_info_t *rsd_info, uint32_t *rcsd_info, uint16_t buf_size, void *ctx);
int GET_record_sel_9(struct instance_t* instance, uint32_t oad, uint8_t* buf, struct rsd_info_t *rsd_info, uint32_t *rcsd_info, uint16_t buf_size, void *ctx);
extern uint16_t report_flag;
int fr_gatekeeper_698_client(struct instance_t* instance, struct pipeline_t* pipeline, nd_dl698_msg_t* mesg);
int fr_gatekeeper_698_server(struct instance_t* instance, struct pipeline_t* pipeline, nd_dl698_msg_t* mesg);
#pragma pack(pop)
#endif //__FR_698_H__
