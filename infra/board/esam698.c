#include "type_def.h"
#include "nidavellir.h"
#include "cpu_surport.h"
#include "time_link.h"
#include "infra/board/stategrid_meter/board_io.h"
#include "fr_698_esam.h"
#include "io_type.h"

#define   ESAM698_MAX_BUF_SIZE    2000

extern const struct bus_ops_t mcu_spi_ops;

extern void power_off_special_hook(void *ptr);

struct io_hal_t
{
     void *gpio; 
     uint32_t pin;
     uint8_t  dir_mode;
     uint8_t open_state;
};

struct esam_hal_t
{
    const struct io_hal_t *power;
    const struct io_hal_t *cs;
    uint8_t      spi_NO;
};



struct esam_error_apdu_t
{
    uint8  apdu[6];
    uint16 sw;
};

struct esam_error_apdu_t esam_error_apdu;






/*���Խ׶��ݲ����д���ľ���ͺϲ�*/

static uint8 tx_esam(uint8 *tx_apdu , uint8 *tx_data , uint16 len , const struct esam_hal_t *esam_hal)
{
    uint8 value = 0;
    uint8 len1 , len2;
    uint8 lrc1 = 0;
    uint16 i;

    
    nd_board_esam_cs_set(0);
    
    len1 = (uint8)(len>>8);
    len2 = (uint8)len;
    mcu_delay_us(120);
    mcu_clear_watchdog();

    DISABLE_ALL_INT();
    
    mcu_spi_ops.tx(0x55 , 0);

    lrc1 = tx_apdu[0] ^ tx_apdu[1] ^ tx_apdu[2] ^ tx_apdu[3];
    for(i=0;i<4;i++)
    {
        value += *tx_apdu;
        mcu_spi_ops.tx(*tx_apdu , 0);
        tx_apdu++;
    }
    lrc1 ^= len1;
    lrc1 ^= len2;

    value += len1;
    value += len2;
    mcu_spi_ops.tx(len1 , 0);
    mcu_spi_ops.tx(len2 , 0);
    
    for(i=0;i<len;i++)
    {
        value += *tx_data;
        lrc1 ^= *tx_data;
        mcu_spi_ops.tx(*tx_data , 0);
        tx_data++;
    }
    mcu_spi_ops.tx(~lrc1 , 0);
    ENABLE_ALL_INT();

    mcu_delay_us(15);
    nd_board_esam_cs_set(1);
    mcu_delay_us(55);

    return true;
}



static uint16 rx_esam(uint8 *rx_data , uint16 *len , const struct esam_hal_t *esam_hal , uint16_t *sw)
{
    uint8  busy = 0,lrc1 = 0;
    uint8  err,ret[4] = {0},cnt = 0;
    uint16 i,rcv_len;
    int16  timeout;
    uint8  tmp;
    do
    {
        cnt++;
        err     = true;
        timeout = 2000;//1000;
        
        nd_board_esam_cs_set(0);
        
        mcu_delay_us(120);
        //��Ҫѭ��������                       int (*rx)(uint8_t* byte , size_t index )
        while((busy != 0x55)&&(timeout--))
        {
            //��Ҫѭ��������
            mcu_clear_watchdog();
            mcu_spi_ops.rx(&busy , 0);
            
            if(0x55 == busy)
            {
                DISABLE_ALL_INT();
                for(i=0;i<4;i++)
                {
                    mcu_spi_ops.rx(&ret[i] , 0);
                }
                ENABLE_ALL_INT();
                if ((0x90 == ret[0])&&(0x00 == ret[1]))
                {
                    lrc1 = ret[0] ^ ret[1] ^ ret[2] ^ ret[3];
                    rcv_len = ((uint16)ret[2]<<8) + ret[3];
                    if(rcv_len > ESAM698_MAX_BUF_SIZE)
                    {
                        rcv_len = ESAM698_MAX_BUF_SIZE;
                    }
                    *len = rcv_len;

                    DISABLE_ALL_INT();
                    for(i=0;i<rcv_len;i++)
                    {
                        mcu_spi_ops.rx(rx_data , 0);
                        lrc1 ^= *rx_data++;
                    }
                    ENABLE_ALL_INT();
                    lrc1 = ~lrc1;
                    DISABLE_ALL_INT();
                    mcu_spi_ops.rx(&tmp , 0);
                    if(lrc1 == tmp)
                    {
                        err = false;
                    }
                    else
                    {
                        err = true;
                    }
                    ENABLE_ALL_INT();
                    break;
                }
            }
            mcu_delay_us(120);
        }
        
        nd_board_esam_cs_set(1);
        mcu_delay_us(50);
    }while((cnt <= 3)&&(err));
    *sw = ((uint16)ret[0]<<8) + ret[1];
    if(cnt < 3)
    {
        return true;
    }
    else
    {
        return false;
    }
}




int16_t f_esam_type_get_esam_all_info1(struct esam_698_output_t *esam_out , const struct esam_hal_t *esam_hal)
{
    uint8_t head[4] = {0x80, 0x36, 0x00, 0xff};
    uint8_t tx_data;
    uint16_t len , sw;
    int16_t ret;
    
    tx_esam(head , &tx_data , 0 , esam_hal);

    ret = rx_esam(esam_out->data , &len , esam_hal , &sw);
	esam_out->data_len = len;	
    esam_out->esam_err_no = sw;
    return ret;
}

int16_t f_esam_type_get_esam_all_info2(struct esam_698_output_t *esam_out , const struct esam_hal_t *esam_hal)
{
    uint8_t head[4] = {0x80, 0x36, 0x00, 0xfe};
    uint8_t tx_data;
    uint16_t len , sw;
    int16_t ret;
    
    tx_esam(head , &tx_data , 0 , esam_hal);

    ret = rx_esam(esam_out->data , &len , esam_hal , &sw);
	esam_out->data_len = len;	
    esam_out->esam_err_no = sw;
    return ret;
}

int16_t f_esam_type_get_esam_p2_info2(struct esam_698_input_t *esam_in , struct esam_698_output_t *esam_out , const struct esam_hal_t *esam_hal)
{
    uint8_t head[4] = {0x80, 0x36, 0x00, 0x00};
    uint8_t tx_data;
    uint16_t len , sw;
    int16_t ret;
    
    head[3] = esam_in->cmd_type;
    tx_esam(head , &tx_data , 0 , esam_hal);

    ret = rx_esam(esam_out->data , &len , esam_hal , &sw);
	esam_out->data_len = len;	
    esam_out->esam_err_no = sw;
    return ret;
}

int16_t f_esam_type_meet_consult(uint8_t type , struct esam_698_input_t *esam_in , struct esam_698_output_t *esam_out , const struct esam_hal_t *esam_hal)
{
    uint8_t head[4] = {0x81, 0x02, 0x00, 0x00};
    uint8_t com_data[68];
    uint16_t len , sw;
    int16_t ret;
    
    if(type == 1)//�ն˻Ự
    {
	head[0] = 0x82;
    }
		
    memcpy(com_data , esam_in->data , 32);
    memcpy(&com_data[32] , esam_in->MAC_data , 4);
		
    tx_esam(head , com_data , 36 , esam_hal);

    ret = rx_esam(com_data , &len , esam_hal , &sw);
    if(sw == 0x9000){
        if(type == 1)//�ն˻Ự
        {
            memcpy(esam_out->data, com_data , 64);
            esam_out->data_len = 64;
            memcpy(esam_out->MAC_data, &com_data[64]  , 4);
        }
        else
        {
            memcpy(esam_out->data, com_data , 48);
            esam_out->data_len = 48;
            memcpy(esam_out->MAC_data, &com_data[48]  , 4);
        }
        esam_out->MAC_len = 4;
    }
    esam_out->esam_err_no = sw;
    return ret;
}



int16_t f_esam_type_read_meter(uint8_t type , struct esam_698_input_t *esam_in , struct esam_698_output_t *esam_out , const struct esam_hal_t *esam_hal)
{
    uint8_t head[4] = {0x80, 0x0E, 0x40, 0x02};
    uint16_t len , sw;
    int16_t ret;
    uint16_t offset = 0;
    if(type == 0)
    {
        head[1] = 0x0E;  //�����������+MAC
        if(esam_in->RN_Data_len){
            memcpy(esam_in->data_buf , esam_in->RN_Data , esam_in->RN_Data_len);
            offset += esam_in->RN_Data_len;
        }
        
        if(esam_in->data_len){
            memcpy(esam_in->data_buf+offset , esam_in->data , esam_in->data_len);
            offset += esam_in->data_len;
        }
    }
    else if(type == 1)
    {
	head[1] = 0x0A;  //�����������
    }
    else
    {
	head[1] = 0x10;  //�����������+MAC
    }

    tx_esam(head , esam_in->data_buf , offset , esam_hal);

    ret = rx_esam(esam_in->data_buf , &len , esam_hal , &sw);
    if(sw == 0x9000){
        if(type == 0)
        {
            memcpy(esam_out->MAC_data, esam_in->data_buf , 4); //�����������+MAC
            esam_out->MAC_len = 4;
        }
        else if(type == 1)
        {
            memcpy(esam_out->data, esam_in->data_buf , len); //�����������
            esam_out->data_len = len;
        }
        else
        {
            memcpy(esam_out->data, esam_in->data_buf , len-4); //�����������
            esam_out->data_len = len - 4;
            memcpy(esam_out->MAC_data, &esam_in->data_buf[len-4] , 4); //�����������+MAC
            esam_out->MAC_len = 4;
        }
    }
    esam_out->esam_err_no = sw;
    return ret;
}

int16_t f_esam_type_broadcast(struct esam_698_input_t *esam_in , struct esam_698_output_t *esam_out , const struct esam_hal_t *esam_hal)
{
    uint8_t head[4];
    uint16_t len = 0 , sw = 0;
    int16_t ret = 0;
	
    memcpy(head , (uint8_t *)&esam_in->sid_id , 4);
    memcpy(esam_in->data_buf , (uint8_t *)esam_in->AttachData , esam_in->AttachData_len);
    len = esam_in->AttachData_len;
    memcpy(&esam_in->data_buf[len] , (uint8_t *)esam_in->data , esam_in->data_len);
    len += esam_in->data_len;
    memcpy(&esam_in->data_buf[len] , (uint8_t *)esam_in->MAC_data , esam_in->MAC_len);
    len += esam_in->MAC_len;
    tx_esam(head , esam_in->data_buf , len , esam_hal);
    ret = rx_esam(esam_in->data_buf , &len , esam_hal , &sw);
    if(sw == 0x9000)
    {
        memcpy(esam_out->data , esam_in->data_buf , len);    
    }
    esam_out->data_len = len;
    esam_out->esam_err_no = sw;
    return ret;
}


int16_t f_esam_type_point_get_data2(uint8_t type , struct esam_698_input_t *esam_in , struct esam_698_output_t *esam_out , const struct esam_hal_t *esam_hal)
{
    uint8_t head[4];
    uint16_t len = 0 , sw = 0;
    int16_t ret = 0;
	
    mem_swap_cpy(head, (uint8_t *)&esam_in->sid_id , 4);
    memcpy(esam_in->data_buf , esam_in->AttachData , esam_in->AttachData_len);
    len = esam_in->AttachData_len;
    memcpy(&esam_in->data_buf[len] , esam_in->data , esam_in->data_len);
    len += esam_in->data_len;
    if(esam_in->cmd_type == 1)//������֤��ϢΪSID_MAC
    {
        memcpy(&esam_in->data_buf[len] , esam_in->MAC_data , esam_in->MAC_len);
        len += esam_in->MAC_len;
    }
    tx_esam(head , esam_in->data_buf , len , esam_hal);
    ret = rx_esam(esam_in->data_buf , &len , esam_hal , &sw);
    if(sw == 0x9000)
    {
        memcpy(esam_out->data , esam_in->data_buf , len);
    }
    esam_out->data_len = len;
    esam_out->esam_err_no = sw;
    return ret;
}

#define HES_PLAINTEXT_MAC     0x11
#define HES_CIPHERTEXT        0xA6
#define HES_CIPHERTEXT_MAC    0xA7

int16_t f_esam_hes_point_get_data4(struct esam_698_input_t *esam_in , struct esam_698_output_t *esam_out , const struct esam_hal_t *esam_hal)
{
    uint8_t head[4] = {0x81,0x1c,0x00,0x00};
    uint16_t len = 0 , sw = 0;
    int16_t ret = 0;

	
    head[3] = esam_in->cmd_type;
    memcpy(esam_in->data_buf , (uint8_t *)esam_in->data , esam_in->data_len);
    len = esam_in->data_len;
    tx_esam(head , esam_in->data_buf , len , esam_hal);
    ret = rx_esam(esam_in->data_buf , &len , esam_hal , &sw);
    if(sw == 0x9000)
    {
        memcpy(esam_out->data , esam_in->data_buf , len);
    }
    esam_out->data_len = len;
    esam_out->esam_err_no = sw;
    return ret;
}


int16_t f_esam_type_read_esam_data(struct esam_698_input_t *esam_in , struct esam_698_output_t *esam_out , const struct esam_hal_t *esam_hal)
{
    uint8_t head[4];
    uint16_t len = 0 , sw = 0;
    int16_t ret = 0;
    
    memcpy(head , (uint8_t *)&esam_in->sid_id , 4);
    memcpy(esam_in->data_buf , (uint8_t *)esam_in->AttachData , esam_in->AttachData_len);
    len = esam_in->AttachData_len;
    tx_esam(head , esam_in->data_buf , len , esam_hal);
    ret = rx_esam(esam_in->data_buf , &len , esam_hal , &sw);
    if(sw == 0x9000)
    {
        memcpy(esam_out->data , esam_in->data_buf , len);
    }
    esam_out->data_len = len;
    esam_out->esam_err_no = sw;
    return ret;
}

int16_t f_esam_type_read_esam_no(struct esam_698_input_t *esam_in , struct esam_698_output_t *esam_out , const struct esam_hal_t *esam_hal)
{
    uint8_t head[4] = {0x80, 0x2C, 0x00, 0x01};
    uint8_t tx_data[7] = { 0, 5, 0, 0, 0, 0, 0x0D };
    
    uint16_t len = 0 , sw = 0;
    int16_t ret = 0;
    
    tx_esam(head , tx_data , 7 , esam_hal);

    ret = rx_esam(esam_out->data , &len , esam_hal , &sw);

    esam_out->data_len = len;
    return ret;
}


uint8_t f_esam_type_key_updata(struct esam_698_input_t *esam_in , struct esam_698_output_t *esam_out , const struct esam_hal_t *esam_hal)
{
    uint8_t *ptr;
    uint8_t head[4];
    uint16_t len = 0 , sw = 0;
    uint8_t ret = 0;
    /*
    ptr = esam_in->data_buf;
    memcpy(ptr , (uint8_t *)&esam_in->sid_id , 4);
    ptr += 4;
    memcpy(ptr , (uint8_t *)esam_in->AttachData , esam_in->AttachData_len);
    ptr += esam_in->AttachData_len;
    memcpy(ptr , (uint8_t *)esam_in->Endata1 , esam_in->Endata1_len);
    ptr += esam_in->Endata1_len;
    memcpy(ptr , (uint8_t *)esam_in->MAC_data , esam_in->MAC_len);
    tx_esam(head , esam_in->data_buf , len , esam_hal);
    ret = rx_esam(esam_in->data_buf , &len , esam_hal , &sw);
    if(sw == 0x9000)
    {
        memcpy(esam_out->data , esam_in->data_buf , len);
    }
    esam_out->data_len = len;
    */
    return ret;
}

static void esam_698_power_ctrl(uint8_t power)
{
    if(power)
    {
        nd_board_esam_cs_set(1);
        nd_board_esam_power_set(1);
        mcu_spi_ops.ctrl(START , 0);
        mcu_spi_ops.init(0);
        
    }
    else
    {
        nd_board_esam_power_set(0);
        mcu_spi_ops.ctrl(STOP , 0); 
        
    }
}



enum verification_choice_e
{
   verification_choice_SID_MAC,
   verification_choice_RN,
   verification_choice_RN_MAC,
   verification_choice_SID,
};

enum sec
{
    SECURITY_CHOICE_0_Plaintext  = 0,    //�������ݵ�Ԫ
    SECURITY_CHOICE_1_Ciphertext = 1,    //�������ݵ�Ԫ
};



int openM_ioctl(int fd, int request, void *param)
{
    struct esam_698_data_t *esam_698_data = (struct esam_698_data_t *)param;
    switch(request)
    {
         case esam_type_poweron:
              esam_698_power_ctrl(1);
              break;
         case esam_type_poweroff:
              esam_698_power_ctrl(0);
              break;
         case esam_type_get_esam_all_info1:
              f_esam_type_get_esam_all_info1(esam_698_data->output , 0);
              break;
         case esam_type_get_esam_all_info2:
              f_esam_type_get_esam_all_info2(esam_698_data->output , 0);
              break;
         case esam_type_get_esam_p2_info:
              f_esam_type_get_esam_p2_info2(esam_698_data->input , esam_698_data->output , 0);
              break;
         case esam_type_hes_meet_consult:
              f_esam_type_meet_consult(0 , esam_698_data->input , esam_698_data->output , 0);
              break;
         case esam_type_terminal_meet_consult:
              f_esam_type_meet_consult(1 , esam_698_data->input , esam_698_data->output , 0);
              break;
         case esam_type_plaintext_mac:
              f_esam_type_read_meter(0 , esam_698_data->input , esam_698_data->output , 0);
              break;
         case esam_type_ciphertext:
              f_esam_type_read_meter(1 , esam_698_data->input , esam_698_data->output , 0);
              break;
         case esam_type_ciphertext_mac:
              f_esam_type_read_meter(2 , esam_698_data->input , esam_698_data->output , 0);
              break;
         case esam_type_hes_broadcast:
         case esam_type_terminal_broadcast:
              f_esam_type_broadcast(esam_698_data->input , esam_698_data->output , 0);
              break;
         case esam_type_hes_point_get_data2:
              f_esam_type_point_get_data2(0 , esam_698_data->input , esam_698_data->output , 0);
              break;
         case esam_type_hes_point_get_data4:
              f_esam_hes_point_get_data4(esam_698_data->input , esam_698_data->output , 0);
              break;
         case esam_type_read_esam_data:
              f_esam_type_read_esam_data(esam_698_data->input , esam_698_data->output , 0);
              break;
              
         case esam_type_read_esam_no:
              f_esam_type_read_esam_no(esam_698_data->input , esam_698_data->output , 0);
              break;
         case esam_type_key_updata:
              f_esam_type_key_updata(esam_698_data->input , esam_698_data->output , 0);
              break;              
         default:
              break;
    }
  return 1;
}



