#ifndef __FR_698_ESAM_H__
#define __FR_698_ESAM_H__

#include <stdint.h>
/* Pin the ESAM wire structs explicitly so every consumer agrees on the
 * layout; on ARM32 the packed and default layouts are identical. */
struct esam_698_input_t
{
    uint8_t cmd_type;           //区分请求类型 
    uint8_t security_choice;    //明文 密文
    uint8_t verification_choice;//验证方式选择
    uint8_t MAC_len;
    
    uint8_t *data;              //明文/密文/协商...
    uint16_t data_len;
    uint16_t AttachData_len;

    uint32_t sid_id;
    uint8_t *AttachData;
    uint8_t *MAC_data;
    uint8_t *RN_Data;
    uint8_t *Dispersion_factor;
    uint8_t *data_buf;      //临时缓冲区
    uint16_t RN_Data_len;
    uint16_t data_buf_len;  //临时缓冲长度
    uint16_t Dispersion_factor_len;
    uint8_t from_type;
};

struct esam_698_output_t
{
    int     esam_err_no;        //返回esam  负错误码 
    uint8_t security_choice;
    uint8_t verification_choice;
    uint16_t data_len;
    uint8_t *data;
    uint8_t *MAC_data;
    uint8_t MAC_len;
    uint8_t esam_chip_abnormal; //硬件故障
};

struct esam_698_security_t
{
    uint8_t verification_choice;    
    uint8_t security_choice;
    uint8_t esam_req_cmd;
    uint8_t esam_sub_cmd;
};

struct esam_698_data_t
{
    struct esam_698_input_t  *input;
    struct esam_698_output_t *output;

};

struct esam_data_t
{
    struct esam_698_input_t  *input;
    struct esam_698_output_t *output;
    uint8_t *head;
    uint16_t len;
    uint16_t sw;
};


int fr_698_handle_esam(void *instance, struct esam_698_input_t *p_input, struct esam_698_output_t *p_output);

#ifdef __arm__
int read_esam_data_arm(uint32_t addr, uint8_t *buf, uint16_t len);
int write_esam_arm(uint32_t addr, uint8_t *buf, uint16_t len);
int read_esam_info_arm(uint8_t *esam_info, uint16_t capacity, uint8_t index);
int esam_key_updata_arm(uint8_t *buf, uint16_t len);
uint8_t get_key_status_arm(void);
#define read_esam_data(inst, addr, buf, len) ((void)(inst), read_esam_data_arm((addr), (buf), (len)))
#define write_esam(inst, addr, buf, len) ((void)(inst), write_esam_arm((addr), (buf), (len)))
#define read_esam_info(inst, info, cap, idx) ((void)(inst), read_esam_info_arm((info), (cap), (idx)))
#define esam_key_updata(inst, buf, len) ((void)(inst), esam_key_updata_arm((buf), (len)))
#define get_key_status(inst) ((void)(inst), get_key_status_arm())
#else
int read_esam_data(void *instance, uint32_t addr, uint8_t *buf, uint16_t len);
int write_esam(void *instance, uint32_t addr, uint8_t *buf, uint16_t len);
int read_esam_info(void *instance, uint8_t *esam_info, uint16_t capacity,
                   uint8_t index);
int esam_key_updata(void *instance, uint8_t *buf, uint16_t len);
uint8_t get_key_status(void *instance);
#endif
int read_esam_no(void *instance, uint8_t *esam_info, uint16_t capacity);
int esam_consult_key(void *instance, uint8_t cmd, uint8_t *p);
uint16_t software_esam_check(void *instance, uint8_t *key, uint8_t *rn, uint8_t *data, uint8_t p2, uint16_t datalen, uint8_t *outbuf);
void esam_698_init(void *instance, uint8_t power_mode);
uint32_t fr_698_current_esam_timeout_get(void * instance, void * pipeline, uint8_t client_index);
int security_mode_word_check(void * instance, void * pipeline, uint8_t cmd, uint32_t oad);
struct esam_698_input_t;
struct esam_698_output_t;
int check_upreport_esam_rn_mac(void *instance, struct esam_698_input_t *p_input, struct esam_698_output_t *p_output);
#endif //__FR_698_ESAM_H__