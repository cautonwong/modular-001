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

    if (esam_in != NULL) {
        uint8_t *buf = esam_in->data_buf;
        uint16_t n = esam_in->data_buf_len;
        if ((buf != NULL) && (n != 0u)) nd_secure_wipe(buf, n);
    }
    para->output->esam_err_no = 0x6700;
    return -1;
}

static int esam_stage_field(uint8_t *buf, uint16_t *len,
                            uint16_t capacity, const uint8_t *src,
                            uint16_t n, int overwrite)
{
    uint16_t at = overwrite ? 0u : *len;

    if (overwrite) {
        if (n > capacity) return -1;
    } else if ((uint32_t)at + n > capacity) {
        return -1;
    }
    memmove(buf + at, src, n);
    *len = (uint16_t)(at + n);
    return 0;
}

static int __comm_esam_handle(uint8_t *head, struct esam_698_data_t *para, uint8_t type, void *esam_hal)
{
    struct esam_698_output_t *esam_out = para->output;
    struct esam_698_input_t *esam_in = para->input;

    uint16_t len = 0, sw = 0;
    uint16_t rx_len, staged_len;
    uint16_t outdata_size = esam_out->data_len;
    uint16_t capacity = esam_in->data_buf_len;
    uint8_t *buf = esam_in->data_buf;

    if ((buf == NULL) || (capacity == 0u)) return comm_length_error(para);
    uint8_t *df = esam_in->Dispersion_factor;
    uint8_t *rn = esam_in->RN_Data;
    uint8_t *att = esam_in->AttachData;
    uint8_t *data = esam_in->data;
    uint8_t *mac = esam_in->MAC_data;
    uint16_t df_len = esam_in->Dispersion_factor_len;
    uint16_t rn_len = esam_in->RN_Data_len;
    uint16_t att_len = esam_in->AttachData_len;
    uint16_t data_len = esam_in->data_len;
    uint8_t mac_len = esam_in->MAC_len;

    if (((df_len != 0u) && (df == NULL))
        || ((rn_len != 0u) && (rn == NULL))
        || ((data_len != 0u) && (data == NULL))
        || ((mac_len != 0u) && (mac == NULL))
        || ((att_len > 2u) && (att == NULL))) {
        return comm_length_error(para);
    }

    if (df_len && esam_stage_field(buf, &len, capacity, df, df_len, 1) < 0) {
        return comm_length_error(para);
    }
    if (rn_len && esam_stage_field(buf, &len, capacity, rn, rn_len, 0) < 0) {
        return comm_length_error(para);
    }
    if (att_len > 2 && esam_stage_field(buf, &len, capacity, att + 2,
                                        (uint16_t)(att_len - 2u), 1) < 0) {
        return comm_length_error(para);
    }
    if (data_len && esam_stage_field(buf, &len, capacity, data, data_len, 0) < 0) {
        return comm_length_error(para);
    }
    if (mac_len && esam_stage_field(buf, &len, capacity, mac, mac_len, 0) < 0) {
        return comm_length_error(para);
    }

    staged_len = len;

    if (att_len >= 2) {
        uint16_t declared = (uint16_t)((att[0] << 8) + att[1]);

        /* The attach prefix declares the transceive length; it may only
         * shorten what was actually staged, never read past it. */
        if (declared > len) {
            nd_secure_wipe(buf, len);
            return comm_length_error(para);
        }
        len = declared;
    }

    rx_len = len;
    nd_esam_t *esam = board_esam(board_from_hal(esam_hal));
    sw = (uint16_t)nd_esam_transceive(esam, head, buf, len, buf, capacity, &rx_len);
    len = rx_len;

    if (sw == 0x9000) {
        uint16_t copy_len = (outdata_size == 0) ? len : MIN(outdata_size, len);
        esam_out->data_len = copy_len;
        if (type) memcpy(esam_out->data, buf, copy_len);
        esam_out->esam_err_no = 0x9000;
        return 0;
    } else {
        /* Timeout, link loss or a chip reject: erase the staged key material,
         * RN and MAC rather than leaving it in the shared APDU cache. */
        nd_secure_wipe(buf, staged_len);
        esam_out->esam_chip_abnormal =
            nd_esam_link_ok(esam) ? ND_WIRE_STATUS_RESET : ND_WIRE_STATUS_SET;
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
    (void)para;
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
    uint8_t cmd = esam_in->cmd_type;

    if(cmd == 1)//终端会话
    {
        head[0] = 0x82;
    }
    
    esam_in->RN_Data_len = 0;
    esam_in->AttachData_len = 0;
    esam_in->data_len = 32;
    esam_in->MAC_len = 4;
    esam_in->Dispersion_factor_len = 0;
      
    if(0 == __comm_esam_handle(head, para, 0, esam_hal)){
        uint16_t n = cmd == 1 ? 64 : 48;
        uint8_t *buf = esam_in->data_buf;

        esam_out->data_len = n;
        memcpy(esam_out->data, buf, n);
        esam_out->MAC_len = 4;
        memcpy(esam_out->MAC_data, buf + n, 4);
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
    uint8_t cmd = esam_in->cmd_type;
              
    if(cmd == 1){
        head[1] = 0x0E;  //电表计算明文+MAC
    }
    else if(cmd == 2){
        head[1] = 0x0A;  //电表计算密文
    }
    else if(cmd == 3){
        head[1] = 0x10;  //电表计算密文+MAC
    }else{
        return -1;
    }

    esam_in->AttachData_len = 0;
    esam_in->MAC_len = 0;
    esam_in->Dispersion_factor_len = 0;
      
    if(0 == __comm_esam_handle(head, para, 0, esam_hal)){
        uint16_t n = esam_out->data_len;
        uint8_t *buf = esam_in->data_buf;

        if(cmd == 1){
            if (n < 4u) {
                return -1;
            }
            memcpy(esam_out->MAC_data, buf, 4); //电表计算明文+MAC
            esam_out->MAC_len = 4;
        }
        else if(cmd == 2)
        {
            memcpy(esam_out->data, buf, n); //电表计算密文
        }
        else
        {
            if (n < 4u) {
                return -1;
            }
            n = (uint16_t)(n - 4u);
            esam_out->data_len = n;
            memcpy(esam_out->data, buf, n); //电表计算密文
            memcpy(esam_out->MAC_data, &buf[n], 4); //电表计算密文+MAC
            esam_out->MAC_len = 4;
        }
        return 0;
    }
    return -1;
}

static int f_esam_type_sid_mac(struct esam_698_data_t *para, void *esam_hal)
{
    struct esam_698_input_t *esam_in = para->input;
    struct esam_698_output_t *esam_out = para->output;
    uint8_t head[4] = {0x81,0x1c,0x00,0x00};
    uint8_t cmd = esam_in->cmd_type;
    uint8_t *buf = esam_in->data_buf;

    if (1 ==esam_in->from_type){
        head[0] = 0x82; head[1] = 0x24; head[2] = 0x00;
        if((1 != cmd) && (3 != cmd) && (2 != cmd)) return -1;
        head[3] = (uint8_t)(0x10 + cmd);
        if (2 != cmd) {
            uint16_t apdu_len = esam_in->data_len;
            uint16_t header_len;
            uint8_t *src = esam_in->data;

            if ((buf == NULL) || (src == NULL)
                || ((uint32_t)apdu_len + 6u > esam_in->data_buf_len)) {
                return -1;
            }
            /* Stage the body in the chip buffer, then append the six-byte
             * APDU header the terminal-session command carries. The caller
             * span is never extended past its own bytes. */
            memcpy(buf, src, apdu_len);
            header_len = (1 == cmd) ? (uint16_t)(apdu_len + 4u)
                                    : (uint16_t)(16u * ((uint32_t)apdu_len + 18u) / 16u + 4u);
            buf[apdu_len] = 0x80;
            buf[apdu_len + 1] = 0x24;
            buf[apdu_len + 2] = head[3];
            buf[apdu_len + 3] = 0x00;
            buf[apdu_len + 4] = (uint8_t)(header_len >> 8);
            buf[apdu_len + 5] = (uint8_t)header_len;
            esam_in->data = buf;
            esam_in->data_len = (uint16_t)(apdu_len + 6u);
        }
    }else{
        if(cmd < 1 || cmd > 3) return -1;
        head[3] = (cmd == 1) ? 0x11 : (uint8_t)(cmd == 2 ? 0xA6 : 0xA7);
    }

    
    esam_in->RN_Data_len = 0;
    esam_in->AttachData_len = 0;
    esam_in->MAC_len = 0;
    esam_in->Dispersion_factor_len = 0;
    
    if(0 == __comm_esam_handle(head, para, 0, esam_hal)){
        uint16_t n = esam_out->data_len;
        buf = esam_in->data_buf;
        if(2 == cmd){
            memcpy(esam_out->data, buf, n); 
            esam_out->MAC_len = 0;
            return 0;
        }
        if (n < 4u) {
            return -1;
        }
        memcpy(esam_out->data, buf, n);
        esam_out->MAC_len = 4;
        n = (uint16_t)(n - 4u);
        esam_out->data_len = n;
        memcpy(esam_out->MAC_data, &buf[n], 4);
        return 0;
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
    uint8_t cmd = esam_in->cmd_type;
    
    if((cmd > 0x08) && (cmd < 0x0E))
    {
        head[3] = cmd;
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
        memcpy(esam_out->data, esam_in->data_buf, 16); 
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
    {f_esam_type_write},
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

