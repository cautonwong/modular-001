#ifndef ND_APPLICATION_ADAPTERS_DL698_CONTEXT_H
#define ND_APPLICATION_ADAPTERS_DL698_CONTEXT_H

#include <stdint.h>
#include <time.h>

#include "fr_698_message.h"
#include "nd_dl698_object_port.h"
#include "nd_dl698_record_port.h"
#include "nd_dl698_report_port.h"
#include "nd_dl698_security_port.h"
#include "parameter_port.h"
#include "components/core/ports/platform.h"
#include "components/core/ports/record_storage.h"
#include "components/core/ports/resource_access.h"
#include "components/core/buf/nd_buf.h"

struct connect_request_t;

struct connect_cfg_info_t;
struct factory_version_t;
struct fifo_t;
#define Max698len       544
#define Max698_apdu     2000
#define Max698_apdu_rx  2048

#define FR_698_PID_RX 14
#define FR_698_PID_TX 15
#define FR_698_PID_PLC_RX 24
#define FR_698_PID_PLC_TX 25
#define FR_698_PID_IR_RX 26
#define FR_698_PID_4852_RX 28

#define FR_698_CHL_IR 0
#define FR_698_CHL_RS485_1 1
#define FR_698_CHL_PLC 2
#define FR_698_CHL_RS485_2 3
#define FR_698_CHL_NUM 4
#define FR_698_CHL_IR 0
#define FR_698_CHL_PLC 2


#define pl_tx_698_len   128

#define cache_max   2048

#define Reserved_EsamENCode_Len 64 //预留esam加密 数据变长问题

/* Frame matcher phases; one byte advances exactly one phase. */
enum nd698_rx_phase
{
    ND698_RX_HEADER = 0,
    ND698_RX_LEN_LO,
    ND698_RX_LEN_HI,
    ND698_RX_CTRL,
    ND698_RX_SA,
    ND698_RX_LA,
    ND698_RX_ADDR,
    ND698_RX_HCS_LO,
    ND698_RX_HCS_HI,
    ND698_RX_PAYLOAD,
    ND698_RX_FCS_LO,
    ND698_RX_FCS_HI,
    ND698_RX_TAIL,
};

/* Segment receive phase: the segment field is either still in the fifo or
 * already decoded into segment_rx for this frame. */
enum nd698_seg_rx_phase
{
    ND698_SEG_RX_NEED_FIELD = 0,
    ND698_SEG_RX_HAVE_FIELD,
};

/* Segment transmit phase; the wire type bits live in segment_tx_no. */
enum nd698_seg_tx_phase
{
    ND698_SEG_TX_IDLE = 0,
    ND698_SEG_TX_FIRST,
    ND698_SEG_TX_MIDDLE,
    ND698_SEG_TX_LAST,
};

struct context_698_t
{
    int magic_num;
    //配置信息
    struct connect_cfg_info_t *connect_info;
    struct factory_version_t *factory_version;
    //作为从站方用的临时状态
    
    uint8_t channel;
    uint16_t index;//临时计数器
    uint8_t SA; //0-单地址 1-通配地址 2-组地址 3-广播地址
    uint8_t sa_type_raw; //SA 掩码前地址类型，供 CONNECT 拒绝判断
    uint8_t LA;
    uint8_t ctrl;//接收到的控制字
    uint8_t rx_phase; //enum nd698_rx_phase
    uint8_t PIID;
    uint8_t len_unit;
    uint8_t service;
    uint8_t choice;
    uint8_t resp_choice;
    
    uint16_t fcs;
    uint16_t hcs;
    uint16_t min_len;//发送时和接收时的报文总长度
    uint8_t err_type;
    uint8_t CA;
      
    uint32_t err_n;
    uint8_t addr[16];
  
    int32_t fr_err;
    uint8_t segment_rx_phase; //enum nd698_seg_rx_phase
    uint16_t segment_rx;
    uint16_t segment;
    uint16_t last_segment;
    uint16_t segment_no;
      
    uint8_t next_index; 
    uint8_t next_last_frm;
    uint8_t next_index1_frm;
    uint8_t next_index2_frm;
    uint8_t next_choice; 
    uint8_t next_que; 
    
    
    uint8_t timeTag_valid;
    uint8_t timeTag[11]; //date_time_s + TI

    uint8_t security_choice;
    uint8_t verification_choice;
    uint16_t verification_len;
    uint8_t RN_len;
    uint8_t RN_data[64];
    uint8_t *security_data;
    uint16_t security_data_len;
    
    //作为主站方时用的临时状态
    uint8_t dst_addr[6];//目的地址
    uint8_t seq;//当前发送的帧序号 每次作为主站方加一
    clock_t waiting_rx;//tx的时标 tx==0 表示空闲
    uint8_t times;//重发次数
    uint8_t seconds;//超时时间
    uint16_t tx_len;

    uint8_t segment_tx_phase; //enum nd698_seg_tx_phase
    uint16_t segment_tx_no;
    


    uint16_t apdu_len_valid;
    uint16_t apdu_offset;
    
    uint8_t apdu_d_rx[Max698_apdu_rx]; 
    uint16_t apdu_rx_len;
    uint16_t apdu_l_len;
    uint16_t apdu_rx_offset;
    uint16_t apdu_len_after_decode;
    
    struct fifo_t* apdu;

   
    //接收和发送都要用的状态
    nd_dl698_send_fn send;
    nd_dl698_send_fn forward;
    const nd_dl698_object_port_t *object_port;
    void *object_ctx;
    const nd_dl698_record_port_t *record_port;
    void *record_ctx;
    const nd_dl698_report_port_t *report_port;
    void *report_ctx;
    const nd_dl698_security_port_t *security_port;
    void *security_ctx;
    uint8_t *apdu_cache;
    struct tm *time;
    struct connect_request_t *cfg_connect;
    const nd_dl698_parameter_port_t *parameter;
    const nd_record_storage_port_t *record_storage;
    const nd_platform_port_t *platform;
    const nd_resource_port_t *resource;
    void *plc_ctx;
    uint8_t *reset_flag;
    uint32_t *ac_power_off_sec_cnt;
    uint8_t *rtc_cnt;
    uint16_t *report_flag;
    int16_t (*object_size)(void *instance, uint8_t *buf, uint32_t oad);

    nd_block_t rx_block;
    nd_frame_t rx_frames[6];
    uint8_t rx_frame_count;
};

extern struct context_698_t ctx_698;
extern struct context_698_t client_ctx_698;

#endif
