#include "components/protocol/dl698/nd698_types.h"
#include <string.h>
#include "fr_698_esam.h"
#include "components/security/esam/io_type.h"
#include "components/protocol/dl698/nd698_axdr_codec.h"
#include "components/profiles/stategrid_single/include/meter_wire_status.h"
#include "components/protocol/dl698/fr_698_esam.h"
#include "targets/metering/stategrid_single/board/meter_status.h"
#include "components/security/esam/esam_status.h"
#include "targets/metering/stategrid_single/security/esam_pro.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "components/core/utils/utils.h"

enum verification_choice_e
{
   verification_choice_SID_MAC,
   verification_choice_RN,
   verification_choice_RN_MAC,
   verification_choice_SID,
};



uint16_t software_esam_check(void *instance, uint8_t *key, uint8_t *rn, uint8_t *data, uint8_t p2, uint16_t datalen, uint8_t *outbuf)
{
    int fd = 0;
    int request = esam_type_softwarecheck_cmd;
    struct esam_698_data_t param;
    struct esam_698_input_t  input = {0};
    struct esam_698_output_t output= {0};
    
    input.cmd_type      = p2;//这里填秘钥索引
    input.data_buf      = ((stategrid_context_t *)instance)->apdu_cache; //临时缓冲区
    input.data_buf_len  = cache_max;            //临时缓冲长度
    input.Dispersion_factor = key;//这里填比对因子内容。
    input.Dispersion_factor_len = 8;
    input.RN_Data       = rn;//这里填随机数
    input.RN_Data_len   = 16;  //这里填随机数长度
    input.data          = data;//这里填密文
    input.data_len      = datalen;//这里填密文长度
    output.data         = outbuf;  
    
    param.input  = (struct esam_698_input_t *)&input;
    param.output = (struct esam_698_output_t *)&output;    
    esam_pro_handle(instance, fd, request, (void *)&param);
    
    if(output.esam_err_no == 0x9000){
        return output.data_len;
    }
    
    return 0;
}

int write_esam(void *instance, uint32_t addr, uint8_t *buf, uint16_t len)
{
    int fd = 0;
    int request = esam_type_write_cmd;
    int ret;
    struct esam_698_data_t param;
    struct esam_698_input_t  input = {0};
    struct esam_698_output_t output= {0};

    input.data      = buf;
    input.data_len  = len;
    input.sid_id    = addr;
    input.data_buf      = ((stategrid_context_t *)instance)->apdu_cache; //临时缓冲区
    input.data_buf_len  = cache_max;            //临时缓冲长度
    
    output.data = buf;
    
    param.input  = (struct esam_698_input_t *)&input;
    param.output = (struct esam_698_output_t *)&output;
    ret = esam_pro_handle(instance, fd, request, (void *)&param);

    if(ret < 0)
    {
        return ret;
    }

    if(output.esam_err_no == 0x9000){
        return output.data_len;
    }
    return -1;
}

int esam_key_updata(void *instance, uint8_t *buf, uint16_t len)
{
    int fd = 0;
    int request = esam_type_write_cmd;
    struct esam_698_data_t param;
    struct esam_698_input_t  input = {0};
    struct esam_698_output_t output= {0};
    uint16_t offset = 0;
    uint16_t data_len = 0;
    uint32_t addr = 0;

    if (buf == NULL) {
        return -1;
    }
    offset = axdr_decode(TYPE_octet_string, buf, len, &data_len);
    if ((0u == offset) || ((uint32_t)offset + data_len > len)) {
        return -1;
    }
    input.data      = buf + offset;
    input.data_len  = data_len;
    offset = (uint16_t)(offset + data_len);
    if ((uint32_t)offset + 5u > len) {          /* tag + 4-byte SID */
        return -1;
    }
    mem_swap_cpy((uint8_t*)&addr, buf + offset + 1, 4);//sid
    //if(812E0000 != addr){
    //    return 0xff;
    //}
    input.sid_id    = addr;
    offset = (uint16_t)(offset + 5u);

    if ((uint32_t)offset + 1u > len) {          /* AttachData length byte */
        return -1;
    }
    input.AttachData_len = buf[offset];
    if ((uint32_t)offset + 1u + input.AttachData_len > len) {
        return -1;
    }
    input.AttachData = buf + offset + 1;
    offset = (uint16_t)(offset + 1u + input.AttachData_len);

    if ((uint32_t)offset + 5u > len) {          /* tag + 4-byte MAC */
        return -1;
    }
    input.MAC_data = buf + offset + 1;
    input.MAC_len = 4;
    offset = (uint16_t)(offset + 5u);
    input.data_buf      = ((stategrid_context_t *)instance)->apdu_cache; //临时缓冲区
    input.data_buf_len  = cache_max;            //临时缓冲长度
    
    output.data = buf;
    
    param.input  = (struct esam_698_input_t *)&input;
    param.output = (struct esam_698_output_t *)&output;
    esam_pro_handle(instance, fd, request, (void *)&param);

    if(output.esam_err_no == 0x9000){
        return offset;
    }
    return -1;
}

int read_esam_no(void *instance, uint8_t *esam_info, uint16_t capacity)
{
    int fd = 0;
    int request = esam_type_read_esam_no_cmd;
    struct esam_698_data_t param;
    struct esam_698_input_t  input = {0};
    struct esam_698_output_t output= {0};
    uint8_t tmpbuf[64] = {0};
    int ret;

    input.data_buf      = tmpbuf; //临时缓冲区
    input.data_buf_len  = 64;            //临时缓冲长度
    //input.data_buf      = ((stategrid_context_t *)instance)->apdu_cache; //临时缓冲区
    //input.data_buf_len  = cache_max;            //临时缓冲长度

    output.data  = esam_info;
    output.data_len = capacity;
    
    param.input  = (struct esam_698_input_t *)&input;
    param.output = (struct esam_698_output_t *)&output;
    ret = esam_pro_handle(instance, fd, request, (void *)&param);

    
    nd_esam_status_chip_abnormal_set(instance, output.esam_chip_abnormal);

    if (ret < 0)
    {
        return ret;
    }
    return output.data_len;
}

int read_esam_data(void *instance, uint32_t addr, uint8_t *buf, uint16_t len)
{
    int fd = 0;
    int request = esam_type_read_esam_data_cmd;
    struct esam_698_data_t param;
    struct esam_698_input_t  input = {0};
    struct esam_698_output_t output= {0};
    uint8_t tmpbuf[164] = {0};
    int ret = 0;
    
    input.data      = buf;
    input.data_len  = len;
    input.sid_id    = addr;

    input.data_buf      = tmpbuf; //临时缓冲区
    input.data_buf_len  = 164;            //临时缓冲长度
    //input.data_buf      = ((stategrid_context_t *)instance)->apdu_cache; //临时缓冲区
    //input.data_buf_len  = cache_max;            //临时缓冲长度

    output.data = buf;
    output.data_len = len;
    
    param.input  = (struct esam_698_input_t *)&input;
    param.output = (struct esam_698_output_t *)&output;
    ret = esam_pro_handle(instance, fd, request, (void *)&param);
    nd_esam_status_chip_abnormal_set(instance, output.esam_chip_abnormal);

    if (ret < 0)
    {
        return ret;
    }
    
    return output.data_len;
}

//读取对应长度 ESAM  随机数
int read_esam_random(void *instance,uint8_t read_num,  uint8_t *read_buf) 
{
    int rxlen = 0;
    uint16_t txlen = 0;
    uint32_t addr = 0x80040000;

    addr |= read_num;
    rxlen = write_esam(instance, addr , read_buf , txlen);  
    return rxlen;
}


//读 ESAM  序列号 8字节
int read_esam_serial_number(void *instance, uint8_t *read_buf) 
{
    int rxlen = 0;
    uint16_t txlen = 0;
    uint32_t addr = 0x80360002;

    rxlen = write_esam(instance, addr , read_buf , txlen);  
    return rxlen;
}



int esam_consult_key(void *instance, uint8_t cmd, uint8_t *p)
{
    int fd = 0;
    int request = 0;
    struct esam_698_data_t param;
    struct esam_698_input_t  input = {0};
    struct esam_698_output_t output= {0};
    int ret = 0;
    
    request = esam_type_meet_consult_cmd;
    input.cmd_type = cmd;
    input.data     = p;
    input.data_len = 32;
    input.MAC_data = p + 32 + 1;
    input.MAC_len  = 4;
    input.data_buf      = ((stategrid_context_t *)instance)->apdu_cache; //临时缓冲区
    input.data_buf_len  = cache_max;            //临时缓冲长度
    
    output.data     = p;
    if(cmd == 1){// 1-from 终端  0-from 主站
        output.MAC_data = p+64;
    }else{
        output.MAC_data = p+48;
    }
    
    param.input  = (struct esam_698_input_t *)&input;
    param.output = (struct esam_698_output_t *)&output;
    ret = esam_pro_handle(instance, fd, request, (void *)&param);
    if (ret < 0) //错误
    {
        return ret;
    }
    
    return (output.data_len + output.MAC_len) ;
}


int read_esam_info(void *instance, uint8_t *esam_info, uint16_t capacity,
                   uint8_t index)
{
    int fd = 0;
    int request = esam_type_get_esam_p2_info_cmd;
    struct esam_698_data_t param;
    struct esam_698_input_t  input = {0};
    struct esam_698_output_t output= {0};
    uint8_t tmpbuf[64] = {0};
    int ret;
    
    input.cmd_type = index;
    output.data    = esam_info;
    output.data_len = capacity;

    input.data_buf      = tmpbuf; //临时缓冲区
    input.data_buf_len  = 64;            //临时缓冲长度
    //input.data_buf      = ((stategrid_context_t *)instance)->apdu_cache; //临时缓冲区
    //input.data_buf_len  = cache_max;            //临时缓冲长度

    param.input  = (struct esam_698_input_t *)&input;
    param.output = (struct esam_698_output_t *)&output;    
    ret = esam_pro_handle(instance, fd, request, (void *)&param);

    nd_esam_status_chip_abnormal_set(instance, output.esam_chip_abnormal);

    if(ret < 0)
    {
        return ret;
    }

    return output.data_len;
   
}

uint8_t get_key_status(void *instance)
{
    uint8_t Buf[16] = {0};
    uint32_t keystate=0;
	
	read_esam_info(instance, Buf, sizeof(Buf), 0X04);//读密钥状态
    memcpy((uint8_t*)&keystate, (uint8_t*)&Buf[0], 4);

	if( (keystate >= 0x7FFFFFFF) && (Buf[4] >= 0xF0) ) 
        return false; //修改35条密钥以上，为私钥状态
	else 
        return true;
}


void esam_698_init(void *instance, uint8_t power_mode)
{
    int fd = 0;
    int request = 0;
    struct esam_698_data_t param = {0};
    
    if(power_mode == ND_WIRE_POWER_ON)
    {
        request = esam_type_poweron_cmd;
        esam_pro_handle(instance, fd, request, (void *)&param);
    }
}



void esam_698_power_on(void *instance)
{
    uint8_t esam_inf[45] = {0};
    int ret = 0;

    nd_esam_status_key_state_set(instance, get_key_status(instance));//获取秘钥状态

    ret = read_esam_info(instance, esam_inf, sizeof(esam_inf), 8);
    if (ret < 0)
    {
        esam_inf[0] = 0;
    }
    nd_esam_status_auth_on_set(instance, esam_inf[0]);


    memset(esam_inf, 0, sizeof(esam_inf));
    ret = read_esam_no(instance, esam_inf, sizeof(esam_inf));   // 获取表号   //ndv_memcopy(p, esam_inf+7, 6);
    if (ret > 0)
    {
        nd_esam_status_meter_no_update(instance, &esam_inf[7]); //优先使用 esam内部表号
    }
    nd_meter_status_esam_close_delay_set(instance, 2); // 上电获取表号后 即可关闭电源
}

//esam 电源控制(关闭)   秒调用 
void esam_698_power_supply_ctrl(void *instance, void *pipeline)
{
    int fd = 0;
    int request = 0;
    struct esam_698_data_t param = {0};
    struct esam_698_input_t input = {0};

    (void)pipeline;

    if (nd_meter_status_esam_power(instance) == 0) //电源未开启
    {
        return;
    }

    if ((stategrid_698_connect_status(instance, 0)== true)
        || (stategrid_698_connect_status(instance, 1)== true)
        || nd_esam_status_auth_pending(instance)
        || (nd_meter_status_esam_close_delay(instance) != 0))
    {
        return;
    }


    //关闭电源
    input.data_buf = ((stategrid_context_t *)instance)->apdu_cache;
    input.data_buf_len = cache_max;
    param.input = &input;
    request = esam_type_poweroff_cmd;
    esam_pro_handle(instance, fd, request, (void *)&param);
    nd_meter_status_esam_power_set(instance, 0,
                                   nd_meter_status_esam_close_delay(instance));
}

int esam_self_check(void *instance, void *pipeline)
{
    uint8_t result = 0, temp[42] = {0};

    (void)pipeline;

    result = read_esam_no(instance, temp, sizeof(temp));
    
    if (result > 0)
    {
        return 1;
    }
    else
    {
        return -1;
    }
    
}


int fr_698_handle_esam(void *instance, struct esam_698_input_t *p_input, struct esam_698_output_t *p_output)
{
    int fd = 0;
    int request = 0;
    struct esam_698_data_t param;

    if(0 == p_input->cmd_type){

        if((verification_choice_RN == p_input->verification_choice)||
          (verification_choice_RN_MAC == p_input->verification_choice))
        {
            request = esam_type_rn_mac_cmd;
            if(SECURITY_CHOICE_0_Plaintext == p_input->security_choice) {
                p_input->cmd_type = 1;
            } else if(verification_choice_RN == p_input->verification_choice) {
                p_input->cmd_type = 2;
            } else {
                p_input->cmd_type = 3;
            }
        }

        if((verification_choice_SID_MAC == p_input->verification_choice)||
           (verification_choice_SID == p_input->verification_choice)){
            request = esam_type_sid_mac_cmd;

            if((SECURITY_CHOICE_1_Ciphertext == p_input->security_choice) &&
               (verification_choice_SID == p_input->verification_choice)){
                p_input->cmd_type = 2;
                request = esam_type_sid_mac_cmd;
            }
            if((SECURITY_CHOICE_1_Ciphertext == p_input->security_choice) &&
               (verification_choice_SID_MAC == p_input->verification_choice)){
                p_input->cmd_type = 3;
                request = esam_type_sid_mac_cmd;
            }
            if((SECURITY_CHOICE_0_Plaintext == p_input->security_choice) &&
               (verification_choice_SID_MAC == p_input->verification_choice)){
                p_input->cmd_type = 1;
                request = esam_type_sid_mac_cmd;
            }
        }
    }else{
      
        if((verification_choice_RN == p_input->verification_choice)||
          (verification_choice_RN_MAC == p_input->verification_choice))
        {
            request = esam_type_rn_mac_cmd;
            if(SECURITY_CHOICE_0_Plaintext == p_input->security_choice) {
                p_input->cmd_type = 1;
            }
        }
        
        if((verification_choice_SID_MAC == p_input->verification_choice) ||
           (verification_choice_SID == p_input->verification_choice)){
            request = esam_type_ver_sid_mac_cmd;
            
            if(SECURITY_CHOICE_1_Ciphertext == p_input->security_choice) {
                p_input->cmd_type = 1;
            }
        }
    }
    param.input = p_input;
    param.output = p_output;
    {
        int ret = esam_pro_handle(instance, fd, request, (void *)&param);

        if (ret != 0) {
            p_output->esam_err_no = 0;
        }
        return ret;
    }
}

//主动上报
uint8_t get_upreport_esam_rn_mac(void *instance, uint8_t *apdu, uint16_t apdu_len , uint8_t *dst)
{
    int fd = 0;
    int request = esam_type_upreport_cmd;
    struct esam_698_data_t param;
    struct esam_698_input_t  input = {0};
    struct esam_698_output_t output= {0};
    int ret = 0;
    
    input.data_buf      = ((stategrid_context_t *)instance)->apdu_cache; //临时缓冲区
    input.data_buf_len  = cache_max;            //临时缓冲长度
    
    input.data = apdu;
    input.data_len = apdu_len;
    param.input = &input;
    
    output.data = dst;
    param.output = &output;
    
    ret = esam_pro_handle(instance, fd, request, (void *)&param);
    nd_meter_status_esam_close_delay_set(instance, 15);
    return ret;
}
//主动上报验证
int check_upreport_esam_rn_mac(void *instance, struct esam_698_input_t *p_input, struct esam_698_output_t *p_output)
{
    int fd = 0;
    int request = esam_type_upreportcheck_cmd;
    struct esam_698_data_t param;
    //struct esam_698_input_t  input = {0};
    //struct esam_698_output_t output= {0};

    param.input = p_input;
    param.output = p_output;

    esam_pro_handle(instance, fd, request, (void *)&param);
    
    if((0x9000 == p_output->esam_err_no)){
        return 1;
    }
    else
    {
        return -1;   
    }
}


//esam模块上电期间 秒处理. 电源控制 和  esam自检(间隔15分，每02、17、32、47分的第35秒 )。
void esam_sec_pro(void *instance, void *pipeline)
{
    uint16_t close_delay = nd_meter_status_esam_close_delay(instance);

    if (close_delay > 0)
    {
        nd_meter_status_esam_close_delay_set(instance, close_delay - 1);
    }

    esam_698_power_supply_ctrl(instance, pipeline);
    
    if (((&((stategrid_context_t *)instance)->time)->tm_sec == 35) && (((&((stategrid_context_t *)instance)->time)->tm_min%15) == 2)) 
    {
        esam_self_check(instance, pipeline);
    }

}


