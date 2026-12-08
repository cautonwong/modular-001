#include "components/core/types/type_def.h"
#define MIN(a, b) (((a) < (b)) ? (a) : (b))
#include <string.h>
#include "components/core/utils/utils.h"
#include "domains/common/secure_wipe.h"
#include "components/profiles/stategrid_single/include/meter_wire_status.h"
#include "targets/metering/stategrid_single/board/board_esam.h"
#include "targets/metering/stategrid_single/board/meter_status.h"
#include "infra/soc/v85xxp/v8500/time_link.h"
#include "fr_698_esam.h"
#include "components/security/esam/io_type.h"
#include "targets/metering/stategrid_single/app/events/events_applications.h"
#include "targets/metering/stategrid_single/app/ram_budget.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/board/board_state.h"
#include "targets/metering/stategrid_single/security/esam_pro.h"

enum verification_choice_e
{
   verification_choice_SID_MAC,
   verification_choice_RN,
   verification_choice_RN_MAC,
   verification_choice_SID,
};



static stategrid_board_state_t *board_from_hal(void *esam_hal)
{
    return (stategrid_board_state_t *)esam_hal;
}

static int comm_length_error(struct esam_698_data_t *para)
{
    struct esam_698_input_t *esam_in = para->input;

    if ((esam_in != NULL) && (esam_in->data_buf != NULL)
        && (esam_in->data_buf_len != 0u)) {
        nd_secure_wipe(esam_in->data_buf, esam_in->data_buf_len);
    }
    para->output->esam_err_no = 0x6700;
    return -1;
}

static int __comm_esam_handle(uint8_t *head, struct esam_698_data_t *para, uint8_t type, void *esam_hal)
{
    struct esam_698_output_t *esam_out = para->output;
    struct esam_698_input_t *esam_in = para->input;

    uint16_t len = 0;
    uint16_t sw = 0;
    uint16_t rx_len;
    uint16_t staged_len;
    uint16_t outdata_size = esam_out->data_len;
    uint16_t capacity = esam_in->data_buf_len;

    if ((esam_in->data_buf == NULL) || (capacity == 0u)) {
        return comm_length_error(para);
    }
    if (((esam_in->Dispersion_factor_len != 0u)
         && (esam_in->Dispersion_factor == NULL))
        || ((esam_in->RN_Data_len != 0u) && (esam_in->RN_Data == NULL))
        || ((esam_in->data_len != 0u) && (esam_in->data == NULL))
        || ((esam_in->MAC_len != 0u) && (esam_in->MAC_data == NULL))
        || ((esam_in->AttachData_len > 2u) && (esam_in->AttachData == NULL))) {
        return comm_length_error(para);
    }

    if(esam_in->Dispersion_factor_len){
        if (esam_in->Dispersion_factor_len > capacity) {
            return comm_length_error(para);
        }
        memcpy(esam_in->data_buf , esam_in->Dispersion_factor , esam_in->Dispersion_factor_len);
        len += esam_in->Dispersion_factor_len;
    }

    if(esam_in->RN_Data_len){
        if ((uint32_t)len + esam_in->RN_Data_len > capacity) {
            return comm_length_error(para);
        }
        /* Stage after the dispersion factor; writing at offset 0 clobbered
         * the factor and left stale cache bytes in the payload. */
        memcpy(&esam_in->data_buf[len], esam_in->RN_Data ,
               esam_in->RN_Data_len);
        len += esam_in->RN_Data_len;
    }

    if(esam_in->AttachData_len > 2){
        uint16_t attach = (uint16_t)(esam_in->AttachData_len - 2u);

        if (attach > capacity) {
            return comm_length_error(para);
        }
        memcpy(esam_in->data_buf , esam_in->AttachData + 2 , attach);
        len = attach;
    }

    if(esam_in->data_len){
        if ((uint32_t)len + esam_in->data_len > capacity) {
            return comm_length_error(para);
        }
        memmove(&esam_in->data_buf[len] , esam_in->data , esam_in->data_len);
        len += esam_in->data_len;
    }

    if(esam_in->MAC_len){
        if ((uint32_t)len + esam_in->MAC_len > capacity) {
            return comm_length_error(para);
        }
        memmove(&esam_in->data_buf[len] , esam_in->MAC_data , esam_in->MAC_len);
        len += esam_in->MAC_len;
    }

    staged_len = len;

    if(esam_in->AttachData_len >= 2){
        uint16_t declared = (uint16_t)((esam_in->AttachData[0] << 8)
                                       + esam_in->AttachData[1]);

        /* The attach prefix declares the transceive length; it may only
         * shorten what was actually staged, never read past it. */
        if (declared > len) {
            nd_secure_wipe(esam_in->data_buf, len);
            return comm_length_error(para);
        }
        len = declared;
    }

    rx_len = len;
    sw = (uint16_t)nd_esam_transceive(board_esam(board_from_hal(esam_hal)), head, esam_in->data_buf,
                                      len, esam_in->data_buf, capacity, &rx_len);
    len = rx_len;

    if(sw == 0x9000)
    {
//  
        if (outdata_size == 0) //外部未赋值
        {
            esam_out->data_len = len;
        }
        else
        {
            esam_out->data_len = MIN(outdata_size, len);
        }
//
        if(type){
            memcpy(esam_out->data , esam_in->data_buf , esam_out->data_len); //             
        }

        esam_out->esam_err_no = 0x9000;
        return 0;
    }
    else
    {
        /* Timeout, link loss or a chip reject: erase the staged key material,
         * RN and MAC rather than leaving it in the shared APDU cache. */
        nd_secure_wipe(esam_in->data_buf, staged_len);
        esam_out->esam_chip_abnormal =
            nd_esam_link_ok(board_esam(board_from_hal(esam_hal))) ? ND_WIRE_STATUS_RESET : ND_WIRE_STATUS_SET;
        esam_out->esam_err_no = sw;
        return -1;
    }
}


//////////////////////////////////////////////////////////////////////////////////
static int f_esam_698_power_ctrl_on(struct esam_698_data_t *para, void *esam_hal)
{
    (void)para;
    return nd_esam_power_on(board_esam(board_from_hal(esam_hal)));
}

static int f_esam_698_power_ctrl_off(struct esam_698_data_t *para, void *esam_hal)
{
    struct esam_698_input_t *esam_in = para->input;

    if ((esam_in != NULL) && (esam_in->data_buf != NULL)
        && (esam_in->data_buf_len != 0u)) {
        nd_secure_wipe(esam_in->data_buf, esam_in->data_buf_len);
    }
    return nd_esam_power_off(board_esam(board_from_hal(esam_hal)));
}

static int f_esam_type_read_esam_no(struct esam_698_data_t *para, void *esam_hal)
{
    struct esam_698_input_t *esam_in = para->input; 
    uint8_t head[4] = {0x80, 0x2C, 0x00, 0x01};
    uint8_t tx_data[7] = { 0, 5, 0, 0, 0, 0, 0x0D };

    esam_in->RN_Data_len = 0;
    esam_in->data_len = 7;
    esam_in->Dispersion_factor_len = 0;
    
    esam_in->data = tx_data;

    return  __comm_esam_handle(head, para, 7, esam_hal);
}

static int f_esam_type_read_esam_data(struct esam_698_data_t *para, void *esam_hal)
{
    struct esam_698_input_t *esam_in = para->input; 
    uint8_t head[4];
    
    memcpy(head , (uint8_t *)&esam_in->sid_id , 4);

    esam_in->RN_Data_len = 0;
//    esam_in->data_len = 0;
    esam_in->MAC_len = 0;
    esam_in->Dispersion_factor_len = 0;

    return  __comm_esam_handle(head, para, 1, esam_hal);
}

static int f_esam_type_meet_consult(struct esam_698_data_t *para, void *esam_hal)
{
    struct esam_698_output_t *esam_out = para->output;
    struct esam_698_input_t *esam_in = para->input;
    uint8_t head[4] = {0x81, 0x02, 0x00, 0x00};
    
    if(esam_in->cmd_type == 1)//终端会话
    {
        head[0] = 0x82;
    }
    
    esam_in->RN_Data_len = 0;
    esam_in->AttachData_len = 0;
    esam_in->data_len = 32;
    esam_in->MAC_len = 4;
    esam_in->Dispersion_factor_len = 0;
      
    if(0 == __comm_esam_handle(head, para, 0, esam_hal)){
        if(esam_in->cmd_type == 1){//终端会话
            esam_out->data_len = 64;
        }else{
            esam_out->data_len = 48;
        }
    
        memcpy(esam_out->data, esam_in->data_buf , esam_out->data_len);
        esam_out->MAC_len = 4;
        memcpy(esam_out->MAC_data, esam_in->data_buf+esam_out->data_len , esam_out->MAC_len);
        return 0;
    }
    return -1;
}

static int f_esam_type_get_esam_p2_info2(struct esam_698_data_t *para , void *esam_hal)
{
    struct esam_698_input_t *esam_in = para->input;
    
    uint8_t head[4] = {0x80, 0x36, 0x00, 0x00};    
    head[3] = esam_in->cmd_type;
    
    esam_in->RN_Data_len = 0;
    esam_in->AttachData_len = 0;
    esam_in->data_len = 0;
    esam_in->MAC_len = 0;
    esam_in->Dispersion_factor_len = 0;
      
    return  __comm_esam_handle(head, para, 1, esam_hal);
}


static  int f_esam_type_ver_rn_mac(struct esam_698_data_t *para, void *esam_hal)
{
    struct esam_698_output_t *esam_out = para->output;
    struct esam_698_input_t *esam_in = para->input;    
    uint8_t head[4] = {0x80, 0x0E, 0x40, 0x02};
              
    if(esam_in->cmd_type == 1){
        head[1] = 0x0E;  //电表计算明文+MAC
    }
    else if(esam_in->cmd_type == 2){
        head[1] = 0x0A;  //电表计算密文
    }
    else if(esam_in->cmd_type == 3){
        head[1] = 0x10;  //电表计算密文+MAC
    }else{
        return -1;
    }

    esam_in->AttachData_len = 0;
    esam_in->MAC_len = 0;
    esam_in->Dispersion_factor_len = 0;
      
    if(0 == __comm_esam_handle(head, para, 0, esam_hal)){
        if(esam_in->cmd_type == 1){
            if (esam_out->data_len < 4u) {
                return -1;
            }
            memcpy(esam_out->MAC_data, esam_in->data_buf , 4); //电表计算明文+MAC
            esam_out->MAC_len = 4;
        }
        else if(esam_in->cmd_type == 2)
        {
            memcpy(esam_out->data, esam_in->data_buf , esam_out->data_len); //电表计算密文
        }
        else
        {
            if (esam_out->data_len < 4u) {
                return -1;
            }
            esam_out->data_len = esam_out->data_len - 4;
            memcpy(esam_out->data, esam_in->data_buf , esam_out->data_len); //电表计算密文
            memcpy(esam_out->MAC_data, &esam_in->data_buf[esam_out->data_len] , 4); //电表计算密文+MAC
            esam_out->MAC_len = 4;
        }
        return 0;
    }
    return -1;
}

static  int f_esam_type_ver_sid_mac(struct esam_698_data_t *para, void *esam_hal)
{
//    struct esam_698_output_t *esam_out = para->output;
    struct esam_698_input_t *esam_in = para->input;    
    uint8_t head[4] = {0};
         
    mem_swap_cpy(head, (uint8_t *)&esam_in->sid_id , 4);
    esam_in->RN_Data_len = 0;
    esam_in->Dispersion_factor_len = 0;
      
    if(0 == __comm_esam_handle(head, para, 1, esam_hal)){
        return 0;
    }
    return -1;
}

static int f_esam_type_sid_mac(struct esam_698_data_t *para, void *esam_hal)
{
    struct esam_698_input_t *esam_in = para->input;
    struct esam_698_output_t *esam_out = para->output;
    uint8_t head[4] = {0x81,0x1c,0x00,0x00};

    if(1 ==esam_in->from_type){
        head[0] = 0x82; head[1] = 0x24; head[2] = 0x00;
        if((1 == esam_in->cmd_type) || (3 == esam_in->cmd_type)){
            uint16_t apdu_len = esam_in->data_len;
            uint16_t header_len;
            uint8_t *buf = esam_in->data_buf;

            head[3] = (1 == esam_in->cmd_type) ? 0x11 : 0x13;
            if ((buf == NULL) || (esam_in->data == NULL)
                || ((uint32_t)apdu_len + 6u > esam_in->data_buf_len)) {
                return -1;
            }
            /* Stage the body in the chip buffer, then append the six-byte
             * APDU header the terminal-session command carries. The caller
             * span is never extended past its own bytes. */
            memcpy(buf, esam_in->data, apdu_len);
            if (1 == esam_in->cmd_type) {
                header_len = (uint16_t)(apdu_len + 4u);
            } else {
                header_len = (uint16_t)(16u * ((uint32_t)apdu_len + 18u)
                                        / 16u + 4u);
            }
            buf[apdu_len] = 0x80;
            buf[apdu_len + 1] = 0x24;
            buf[apdu_len + 2] = head[3];
            buf[apdu_len + 3] = 0x00;
            buf[apdu_len + 4] = (uint8_t)(header_len >> 8);
            buf[apdu_len + 5] = (uint8_t)header_len;
            esam_in->data = buf;
            esam_in->data_len = (uint16_t)(apdu_len + 6u);
        }
        else if(2 == esam_in->cmd_type){
            head[3] = 0x12;
        }else{
            return -1;
        }
    }else{
        if(1 == esam_in->cmd_type){
            head[3] = 0x11;
        }
        else if(2 == esam_in->cmd_type){
            head[3] = 0xA6;
        }
        else if(3 == esam_in->cmd_type){
            head[3] = 0xA7;
        }else{
            return -1;
        }
    }

    
    esam_in->RN_Data_len = 0;
    esam_in->AttachData_len = 0;
    esam_in->MAC_len = 0;
    esam_in->Dispersion_factor_len = 0;
    
    if(0 == __comm_esam_handle(head, para, 0, esam_hal)){
        if(2 == esam_in->cmd_type){
            memcpy(esam_out->data, esam_in->data_buf , esam_out->data_len); 
            esam_out->MAC_len = 0;
            return 0;
        }
        if((3 == esam_in->cmd_type) || (1 == esam_in->cmd_type)){
            if (esam_out->data_len < 4u) {
                return -1;
            }
            memcpy(esam_out->data, esam_in->data_buf , esam_out->data_len);
            esam_out->MAC_len = 4;
            esam_out->data_len = esam_out->data_len - esam_out->MAC_len;
            memcpy(esam_out->MAC_data, &esam_in->data_buf[esam_out->data_len] , esam_out->MAC_len);
            return 0;
        }
    }
    return -1;
}


static  int f_esam_type_write(struct esam_698_data_t *para, void *esam_hal)
{
//    struct esam_698_output_t *esam_out = para->output;
    struct esam_698_input_t *esam_in = para->input;    
    uint8_t head[4] = {0};
         
    mem_swap_cpy(head, (uint8_t *)&esam_in->sid_id , 4);
    esam_in->RN_Data_len = 0;
    esam_in->Dispersion_factor_len = 0;
      
    if(0 == __comm_esam_handle(head, para, 1, esam_hal)){
        return 0;
    }
    return -1;
}

static  int f_esam_type_software_check(struct esam_698_data_t *para, void *esam_hal)
{
    struct esam_698_input_t *esam_in = para->input; 
//    struct esam_698_output_t *esam_out = para->output;
    uint8_t head[4] = {0x80,0x0A,0x48,0x00};
    
    if((esam_in->cmd_type > 0x08) && (esam_in->cmd_type < 0x0E))
    {
        head[3] = esam_in->cmd_type;
    }
    else{
        return -1;
    }

    esam_in->AttachData_len = 0;
    esam_in->MAC_len = 0;
    if(0 == __comm_esam_handle(head, para, 1, esam_hal)){
        return 0;
    }
    return -1;
}


static  int f_esam_type_upreport(struct esam_698_data_t *para, void *esam_hal)
{
    struct esam_698_input_t *esam_in = para->input; 
    struct esam_698_output_t *esam_out = para->output;
    uint8_t head[4] = {0x80,0x14,0x01,0x03};

    esam_in->Dispersion_factor_len = 0;
    esam_in->RN_Data_len = 0;
    esam_in->AttachData_len = 0;
    esam_in->MAC_len = 0;
    
    if(0 == __comm_esam_handle(head, para, 0, esam_hal)){
        esam_out->data_len = 16;
        memcpy(esam_out->data, esam_in->data_buf , esam_out->data_len); 
        return 0;
    }
    return -1;
}



static  int f_esam_type_upreport_check(struct esam_698_data_t *para, void *esam_hal)
{
    struct esam_698_input_t *esam_in = para->input; 
//    struct esam_698_output_t *esam_out = para->output;
    uint8_t head[4] = {0x80,0x0e,0x40,0x81};

    esam_in->Dispersion_factor_len = 0;
    //esam_in->RN_Data_len = 0;
    esam_in->AttachData_len = 0;
    //esam_in->MAC_len = 0;
    
    if(0 == __comm_esam_handle(head, para, 0, esam_hal)){
        return 0;
    }
    return -1;
}


typedef int(*pFunc)(struct esam_698_data_t *para, void *esam_hal);


struct Func_esam_698_t
{
    int(*pFunc)(struct esam_698_data_t *para, void *esam_hal);
};


static const struct Func_esam_698_t Func_esam[] = 
{
    {f_esam_698_power_ctrl_on},
    {f_esam_698_power_ctrl_off},
    {f_esam_type_read_esam_no},
    {f_esam_type_read_esam_data},
    {f_esam_type_meet_consult},
    {f_esam_type_get_esam_p2_info2},
    {f_esam_type_ver_rn_mac},
    {f_esam_type_ver_sid_mac},
    {f_esam_type_sid_mac}, 
    {f_esam_type_write},
    {f_esam_type_software_check},
    {f_esam_type_upreport},
    {f_esam_type_upreport_check}
};


int esam_pro_handle(void *instance, int fd, int request, void *param)
{
    struct esam_698_data_t *para = (struct esam_698_data_t *)param;
    int ret = 0;

    (void)fd;

    //打开电源
    if (nd_meter_status_esam_power(instance) == 0)
    {
        ret = f_esam_698_power_ctrl_on((struct esam_698_data_t *)param,
                                stategrid_context_board(instance));
        nd_meter_status_esam_power_set(instance, 1, 10);
        if (ret < 0) //停电 退出
        {
            return ret;
        }
    }
    
    if((request < esam_type_max_cmd) && (request >= esam_type_base)){

        ret = Func_esam[request - esam_type_base].pFunc(
            (struct esam_698_data_t *)param, stategrid_context_board(instance));

        if (request == esam_type_poweroff_cmd) {
            /* The rail is down: the shared staging cache may still hold RN,
             * key material or a MAC. Wipe it regardless of how the handler
             * was called (the legacy power-supply path passes no buffer). */
            stategrid_context_t *context = (stategrid_context_t *)instance;
            if ((ret == 0) && (context != NULL)
                && (context->apdu_cache != NULL)) {
                nd_secure_wipe(context->apdu_cache, STG_698_APDU_CACHE_SIZE);
            }
        }
        if (( request != esam_type_poweroff_cmd ) && ( request != esam_type_poweron_cmd ))
        {
            if ((ret < 0) && (para->output->esam_err_no))
            {
                mac_err_cnt_add(instance);
            }   
        }
        
        return ret; 
    }
    return -1;  
}

