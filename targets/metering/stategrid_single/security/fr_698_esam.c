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

typedef struct esam_698_input_t esam_in_t;
typedef struct esam_698_output_t esam_out_t;
typedef struct esam_698_data_t esam_data_t;

enum verification_choice_e
{
   verification_choice_SID_MAC,
   verification_choice_RN,
   verification_choice_RN_MAC,
   verification_choice_SID,
};

static __attribute__((noinline)) int esam_call(void *instance, int request,
                     esam_in_t *in, esam_out_t *out)
{
    esam_data_t param = { in, out };

    return esam_pro_handle(instance, 0, request, &param);
}

static int esam_call_cache(void *instance, int request,
                           esam_in_t *in, esam_out_t *out)
{
    in->data_buf = ((stategrid_context_t *)instance)->apdu_cache;
    in->data_buf_len = cache_max;
    return esam_call(instance, request, in, out);
}

uint16_t software_esam_check(void *instance, uint8_t *key, uint8_t *rn, uint8_t *data, uint8_t p2, uint16_t datalen, uint8_t *outbuf)
{
    esam_in_t  input = {0};
    esam_out_t output= {0};

    input.cmd_type      = p2;
    input.Dispersion_factor = key;
    input.Dispersion_factor_len = 8;
    input.RN_Data       = rn;
    input.RN_Data_len   = 16;
    input.data          = data;
    input.data_len      = datalen;
    output.data         = outbuf;

    esam_call_cache(instance, esam_type_softwarecheck_cmd, &input, &output);

    if(output.esam_err_no == 0x9000){
        return output.data_len;
    }

    return 0;
}

int write_esam(void *instance, uint32_t addr, uint8_t *buf, uint16_t len)
{
    esam_in_t  input;
    esam_out_t output;
    int ret;

    input.data      = buf;
    input.data_len  = len;
    input.sid_id    = addr;
    input.MAC_len   = 0;
    input.AttachData_len = 0;
    output.data = buf;
    output.data_len = 0;
    ret = esam_call_cache(instance, esam_type_write_cmd, &input, &output);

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
    esam_in_t  input = {0};
    esam_out_t output= {0};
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
    if ((uint32_t)offset + 5u > len) {
        return -1;
    }
    mem_swap_cpy((uint8_t*)&addr, buf + offset + 1, 4);
    input.sid_id    = addr;
    offset = (uint16_t)(offset + 5u);

    if ((uint32_t)offset + 1u > len) {
        return -1;
    }
    input.AttachData_len = buf[offset];
    if ((uint32_t)offset + 1u + input.AttachData_len > len) {
        return -1;
    }
    input.AttachData = buf + offset + 1;
    offset = (uint16_t)(offset + 1u + input.AttachData_len);

    if ((uint32_t)offset + 5u > len) {
        return -1;
    }
    input.MAC_data = buf + offset + 1;
    input.MAC_len = 4;
    offset = (uint16_t)(offset + 5u);
    output.data = buf;

    esam_call_cache(instance, esam_type_write_cmd, &input, &output);

    if(output.esam_err_no == 0x9000){
        return offset;
    }
    return -1;
}

static int read_esam_info_common(void *instance, int request,
                                uint8_t *esam_info, uint16_t capacity,
                                uint8_t index)
{
    esam_in_t  input;
    esam_out_t output;
    uint8_t tmpbuf[64];
    int ret;

    input.cmd_type = index;
    input.data_buf = tmpbuf;
    input.data_buf_len = 64;
    input.MAC_len = 0;
    input.AttachData_len = 0;
    output.data = esam_info;
    output.data_len = capacity;
    output.esam_chip_abnormal = 0;
    ret = esam_call(instance, request, &input, &output);
    nd_esam_status_chip_abnormal_set(instance, output.esam_chip_abnormal);
    if (ret < 0)
    {
        return ret;
    }
    return output.data_len;
}

int read_esam_no(void *instance, uint8_t *esam_info, uint16_t capacity)
{
    return read_esam_info_common(instance, esam_type_read_esam_no_cmd,
                                 esam_info, capacity, 0u);
}

int read_esam_data(void *instance, uint32_t addr, uint8_t *buf, uint16_t len)
{
    esam_in_t  input = {0};
    esam_out_t output = {0};
    uint8_t tmpbuf[164] = {0};
    int ret = 0;

    input.data      = buf;
    input.data_len  = len;
    input.sid_id    = addr;

    input.data_buf      = tmpbuf;
    input.data_buf_len  = 164;

    output.data = buf;
    output.data_len = len;
    ret = esam_call(instance, esam_type_read_esam_data_cmd, &input, &output);
    nd_esam_status_chip_abnormal_set(instance, output.esam_chip_abnormal);

    if (ret < 0)
    {
        return ret;
    }

    return output.data_len;
}

int read_esam_random(void *instance,uint8_t read_num,  uint8_t *read_buf)
{
    int rxlen = 0;
    uint16_t txlen = 0;
    uint32_t addr = 0x80040000;

    addr |= read_num;
    rxlen = write_esam(instance, addr , read_buf , txlen);
    return rxlen;
}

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
    esam_in_t  input = {0};
    esam_out_t output= {0};
    int ret = 0;

    input.cmd_type = cmd;
    input.data     = p;
    input.data_len = 32;
    input.MAC_data = p + 32 + 1;
    input.MAC_len  = 4;

    output.data     = p;
    if(cmd == 1){
        output.MAC_data = p+64;
    }else{
        output.MAC_data = p+48;
    }

    ret = esam_call_cache(instance, esam_type_meet_consult_cmd, &input, &output);
    if (ret < 0)
    {
        return ret;
    }

    return (output.data_len + output.MAC_len) ;
}

int read_esam_info(void *instance, uint8_t *esam_info, uint16_t capacity,
                   uint8_t index)
{
    return read_esam_info_common(instance, esam_type_get_esam_p2_info_cmd,
                                 esam_info, capacity, index);
}

uint8_t get_key_status(void *instance)
{
    uint8_t Buf[16] = {0};
    read_esam_info(instance, Buf, sizeof(Buf), 0X04);
    uint32_t keystate = buf_to_uint32_lsb(Buf);

    if( (keystate >= 0x7FFFFFFF) && (Buf[4] >= 0xF0) )
        return false;
    else
        return true;
}

void esam_698_init(void *instance, uint8_t power_mode)
{
    esam_data_t param = {0};

    if(power_mode == ND_WIRE_POWER_ON)
    {
        esam_pro_handle(instance, 0, esam_type_poweron_cmd, (void *)&param);
    }
}

void esam_698_power_on(void *instance)
{
    uint8_t esam_inf[45] = {0};
    int ret = 0;

    nd_esam_status_key_state_set(instance, get_key_status(instance));

    ret = read_esam_info(instance, esam_inf, sizeof(esam_inf), 8);
    if (ret < 0)
    {
        esam_inf[0] = 0;
    }
    nd_esam_status_auth_on_set(instance, esam_inf[0]);

    memset(esam_inf, 0, sizeof(esam_inf));
    ret = read_esam_no(instance, esam_inf, sizeof(esam_inf));
    if (ret > 0)
    {
        nd_esam_status_meter_no_update(instance, &esam_inf[7]);
    }
    nd_meter_status_esam_close_delay_set(instance, 2);
}

void esam_698_power_supply_ctrl(void *instance, void *pipeline)
{
    esam_data_t param = {0};

    (void)pipeline;

    if (nd_meter_status_esam_power(instance) == 0)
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

    esam_pro_handle(instance, 0, esam_type_poweroff_cmd, (void *)&param);
    nd_meter_status_esam_power_set(instance, 0,
                                   nd_meter_status_esam_close_delay(instance));
}

int esam_self_check(void *instance, void *pipeline)
{
    int result = 0;
    uint8_t temp[42] = {0};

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
    esam_in_t *in = (esam_in_t *)p_input;
    esam_out_t *out = (esam_out_t *)p_output;
    int request = 0;
    uint8_t cmd = in->cmd_type;
    uint8_t ver = in->verification_choice;
    uint8_t sec = in->security_choice;

    if (ver <= verification_choice_SID) {
        int sid = (ver == verification_choice_SID_MAC
                   || ver == verification_choice_SID);
        if (cmd == 0) {
            static const uint8_t cmd_plain[4] = { 1, 1, 1, 0 };
            static const uint8_t cmd_cipher[4] = { 3, 2, 3, 2 };
            request = sid ? esam_type_sid_mac_cmd : esam_type_rn_mac_cmd;
            if (sec == SECURITY_CHOICE_0_Plaintext) {
                cmd = cmd_plain[ver];
            } else if (sec == SECURITY_CHOICE_1_Ciphertext
                       || ver == verification_choice_RN
                       || ver == verification_choice_RN_MAC) {
                cmd = cmd_cipher[ver];
            } else {
                cmd = 0;
            }
        } else if (sid) {
            request = esam_type_ver_sid_mac_cmd;
            if (sec == SECURITY_CHOICE_1_Ciphertext) {
                cmd = 1;
            }
        } else {
            request = esam_type_rn_mac_cmd;
            if (sec == SECURITY_CHOICE_0_Plaintext) {
                cmd = 1;
            }
        }
    }
    in->cmd_type = cmd;
    int ret = esam_call(instance, request, in, out);
    if (ret != 0) {
        out->esam_err_no = 0;
    }
    return ret;
}

uint8_t get_upreport_esam_rn_mac(void *instance, uint8_t *apdu, uint16_t apdu_len , uint8_t *dst)
{
    esam_in_t  input = {0};
    esam_out_t output= {0};
    int ret = 0;

    input.data = apdu;
    input.data_len = apdu_len;
    output.data = dst;

    ret = esam_call_cache(instance, esam_type_upreport_cmd, &input, &output);
    nd_meter_status_esam_close_delay_set(instance, 15);
    return ret;
}

int check_upreport_esam_rn_mac(void *instance, struct esam_698_input_t *p_input, struct esam_698_output_t *p_output)
{
    esam_in_t *in = (esam_in_t *)p_input;
    esam_out_t *out = (esam_out_t *)p_output;

    (void)esam_call(instance, esam_type_upreportcheck_cmd, in, out);

    if((0x9000 == out->esam_err_no)){
        return 1;
    }
    else
    {
        return -1;
    }
}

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
