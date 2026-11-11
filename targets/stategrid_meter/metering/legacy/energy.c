
#include "nidavellir.h"


#define Max_tou_fee 12

#define  ADD_POS    0x80
#define  DEC_POS    0x40
#define  ADD_NEG    0x20
#define  DEC_NEG    0x10
#include "targets/stategrid_meter/metering_energy_adapter.h"
#include "domain/metering/legacy/metering_applications.h"
#include "infra/kernel/resource_blocks.h"
#include "kernel/legacy_control_block.h"

static uint32_t ec_pluse_cnt = 0;


//计算电能校验和
// type:0 电量   1 用电量
uint32_t __cal_EC_checksum(struct instance_t* instance, uint8_t type)
{
    uint8_t *buff;
    uint16_t len;
    struct mbase_control_block_t* mbase_cb = (struct mbase_control_block_t*)get_pipeline_ctx(instance, pid_meter_base);

    switch(type)
    {
        case 0:
            buff =  (uint8_t *)&mbase_cb->active_p[0];
            len = (uint16_t)offsetof(struct mbase_control_block_t, Energy_chksum) - offsetof(struct mbase_control_block_t, active_p[0]);       
            break;

        case 1:
            buff =  (uint8_t *)&mbase_cb->MonthEnegery_dec;
            len = (uint16_t)offsetof(struct mbase_control_block_t, UseEnergy_chksum) - offsetof(struct mbase_control_block_t, MonthEnegery_dec);
            break;

        default:
            return 0;
            break;
    }

    return do_checksum(buff, len);
}

// 判断电能校验和             
// 正确返回1，错误返回-1
// type:0 电量   1 用电量
int judge_EC_checksum(struct instance_t* instance, uint8_t type)
{
    struct mbase_control_block_t* mbase_cb = (struct mbase_control_block_t*)get_pipeline_ctx(instance, pid_meter_base);
    uint32_t cs = 0;
    
    switch(type)
    {
        case 0:
            cs = mbase_cb->Energy_chksum;
            break;

        case 1:
            cs = mbase_cb->UseEnergy_chksum;
            break;

        default:
            return 0;
            break;
    }

    if (cs != __cal_EC_checksum(instance, type))
    {
        return -1;
    }

    return 1;
}


// 更新电能校验和             
// type:0 电量   1 用电量
int updata_EC_checksum(struct instance_t* instance, uint8_t type)
{
    struct mbase_control_block_t* mbase_cb = (struct mbase_control_block_t*)get_pipeline_ctx(instance, pid_meter_base);
    uint32_t *cs = NULL;
    
    switch(type)
    {
        case 0:
            cs = &mbase_cb->Energy_chksum;
            break;

        case 1:
            cs = &mbase_cb->UseEnergy_chksum;
            break;

        default:
            return 0;
            break;
    }

    *cs = __cal_EC_checksum(instance, type);

    return 1;
}


//写双备份区
//type :0 电量   1 用电量
int16_t Save_EC2(struct instance_t* instance, uint8_t type)
{
    struct mbase_control_block_t* mbase_cb = (struct mbase_control_block_t*)get_pipeline_ctx(instance, pid_meter_base);
    uint16_t len_tmp, energy_len =  (offsetof(struct mbase_control_block_t, Energy_chksum) - offsetof(struct mbase_control_block_t, active_p[0]));
    uint16_t use_energy_len =  (offsetof(struct mbase_control_block_t, UseEnergy_chksum) - offsetof(struct mbase_control_block_t, MonthEnegery_dec));
    uint32_t s_index;
    uint8_t *p_tmp = (uint8_t*)&mbase_cb->active_p;
    uint16_t ID = Energy_block;
    int ret;

    switch(type)
    {
        case 0:
            ID = Energy_block;
            p_tmp = (uint8_t*)&mbase_cb->active_p;
            len_tmp = energy_len + sizeof(mbase_cb->Energy_chksum);
            break;

        case 1:
            ID = UseEnergy_block;
            p_tmp = (uint8_t*)&mbase_cb->MonthEnegery_dec;
            len_tmp = use_energy_len + sizeof(mbase_cb->UseEnergy_chksum);
            break;

        default:
            return -1;
            break;
    } 

    s_index = (uint32_t)(RES_DEV_EEPROM << 24) + ((uint32_t)mbase_block_parameter_1 << 16) + ID;
    ret = nd_set_index(instance, s_index, p_tmp, len_tmp); 
    if (ret < 0) //无效 暂不处理
    {
        return -1;
    }

    return 1;

}


//电能的 校验恢复 主入口
//type :0 电量   1 用电量
//mode :0 上电校验恢复   1 运行期校验恢复
int16_t Check_EC_recover(struct instance_t* instance, uint8_t type, uint8_t mode)
{
    struct mbase_control_block_t* mbase_cb = (struct mbase_control_block_t*)get_pipeline_ctx(instance, pid_meter_base);
    uint32_t check_sum[2] = {0,};
    uint32_t addr = 0x00,s_index;
    uint16_t i, len_tmp, energy_len =  (offsetof(struct mbase_control_block_t, Energy_chksum) - offsetof(struct mbase_control_block_t, active_p[0]));
    uint16_t use_energy_len =  (offsetof(struct mbase_control_block_t, UseEnergy_chksum) - offsetof(struct mbase_control_block_t, MonthEnegery_dec));
    uint16_t block_len = (offsetof(struct mbase_control_block_t, persistent_energy_EC_label) - offsetof(struct mbase_control_block_t, active_p[0]));
    uint8_t *p_block = (uint8_t*)&mbase_cb->active_p;
    uint8_t *p_tmp = (uint8_t*)&mbase_cb->active_p;
    uint16_t ID = Energy_block;
    int ret = 0;

    
    //EC0 有效则退出
    ret = judge_EC_checksum(instance, type);
    if (ret > 0)
    {
        return 1;
    }


    switch(type)
    {
        case 0:
            ID = Energy_block;
            p_tmp = (uint8_t*)&mbase_cb->active_p;
            len_tmp = energy_len + sizeof(mbase_cb->Energy_chksum);
            break;

        case 1:
            ID = UseEnergy_block;
            p_tmp = (uint8_t*)&mbase_cb->MonthEnegery_dec;
            len_tmp = use_energy_len + sizeof(mbase_cb->UseEnergy_chksum);
            break;

        default:
            return 0;
            break;
    }


    if (mode == 0) 
    {
        //读EC1
        if (mbase_cb->ec_save_success == 0x5AA5)
        {
            //EC block 从active_p开始
            p_block = (uint8_t*)&mbase_cb->active_p;
            s_index = ((uint32_t)(RES_DEV_EEPROM << 24) + ((uint32_t)mbase_block_persistent_eprom << 16) + \
                    offsetof(struct mbase_control_block_t, active_p) -  offsetof(struct mbase_control_block_t, persistent_section_start));
            nd_get_offset(instance, s_index, p_block, block_len);

            // EC1 只使用一次   // 需清标志      
            mbase_cb->ec_save_success = 0;
            s_index = ((uint32_t)(RES_DEV_EEPROM << 24) + ((uint32_t)mbase_block_persistent_eprom << 16) + \
                    offsetof(struct mbase_control_block_t, ec_save_success)  -  offsetof(struct mbase_control_block_t, persistent_section_start));
            nd_set_offset(instance, s_index, (uint8_t*)&mbase_cb->ec_save_success, sizeof(mbase_cb->ec_save_success));

            ret = judge_EC_checksum(instance, type);

            if (ret > 0) //EC1 有效    完成恢复退出
            {
                for(i = 0; i < 2; i++) //保存所有至 EC2
                {
                    updata_EC_checksum(instance, i); 
                    Save_EC2(instance, i);
                }
                return 1;
            }
        }
    
    }


    //读EC2 
    s_index = (uint32_t)(RES_DEV_EEPROM << 24) + ((uint32_t)mbase_block_parameter_1 << 16) + ID;
    ret = nd_get_index(instance, s_index, p_tmp, len_tmp); 
    if (ret < 0) //无效 暂不处理
    {
        return -1;
    }

    ret = judge_EC_checksum(instance, type); 
    if (ret < 0) //无效 暂不处理
    {
        return -1;
    }


    return 1;
}



static void merge_update(nd_energy_update_t *total, nd_energy_update_t part)
{
    total->energy_changed |= part.energy_changed;
    total->month_changed |= part.month_changed;
    total->energy_save_due |= part.energy_save_due;
    total->month_save_due |= part.month_save_due;
}

void Energy_Meter(struct instance_t* instance, struct pipeline_t* pipeline)
{
    struct mbase_control_block_t* mbase_cb = (struct mbase_control_block_t*)get_pipeline_ctx(instance, pid_meter_base);
    nd_energy_update_t update = {0};
    nd_energy_update_t part;

    if ((mbase_cb->meter_const / 100) == 0)
    {
        return;
    }
    if ((mbase_cb->EC_SaveDiff < 30) || (mbase_cb->EC_SaveDiff > 1000))
    {
        mbase_cb->EC_SaveDiff = 200;
    }

    Check_EC_recover(instance, 0, 1);
    Check_EC_recover(instance, 1, 1);

    part = metering_energy_add(metering_energy_ledger_from_instance(instance), ND_ENERGY_FORWARD, mbase_cb->p_pluse);
    merge_update(&update, part);
    mbase_cb->p_pluse = 0;

    part = metering_energy_add(metering_energy_ledger_from_instance(instance), ND_ENERGY_REVERSE, mbase_cb->n_pluse);
    merge_update(&update, part);
    mbase_cb->n_pluse = 0;

    if (update.energy_changed)
    {
        updata_EC_checksum(instance, 0);
    }
    if (update.month_changed)
    {
        updata_EC_checksum(instance, 1);
    }
    if (update.energy_save_due)
    {
        Save_EC2(instance, 0);
    }
    if (update.month_save_due)
    {
        Save_EC2(instance, 1);
    }
}

void Energy_Meter_PowerON(struct instance_t* instance, struct pipeline_t* pipeline)
{
    uint32_t s_index;
    int ret = 0;
    
    struct mbase_control_block_t* mbase_cb = (struct mbase_control_block_t*)get_pipeline_ctx(instance, pid_meter_base);

    ec_pluse_cnt = 0;
    Check_EC_recover(instance, 0, 0);
    Check_EC_recover(instance, 1, 0);

    //完成上电      清标志
    if(mbase_cb->ec_save_success == 0x5AA5)
    {
        mbase_cb->ec_save_success = 0;
        s_index = ((uint32_t)(RES_DEV_EEPROM << 24) + ((uint32_t)mbase_block_persistent_eprom << 16) + \
                offsetof(struct mbase_control_block_t, ec_save_success)  -  offsetof(struct mbase_control_block_t, persistent_section_start));
        nd_set_offset(instance, s_index, (uint8_t*)&mbase_cb->ec_save_success, sizeof(mbase_cb->ec_save_success));
    }

    //电量保存阈值 读取
    s_index = ((RES_DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + EC_SaveDiff_E);
    ret = nd_get_index(instance, s_index, (uint8_t*)&mbase_cb->EC_SaveDiff, 2);
    if(ret < 0)
    {
        mbase_cb->EC_SaveDiff = 200; //默认2度一存。
    }

}


//停电处理 刷新脉冲尾数
void Energy_Meter_PowerOFF(struct instance_t* instance, struct pipeline_t* pipeline)
{
    struct mbase_control_block_t* mbase_cb = (struct mbase_control_block_t*)get_pipeline_ctx(instance, pid_meter_base);
    nd_energy_update_t update = {0};
    nd_energy_update_t part;
    uint8_t i = 0;
    int ret = 0;

    mbase_cb->ec_save_success = 0;
    for(i = 0; i < 2; i++)
    {
        ret = judge_EC_checksum(instance, i);
        if (ret < 0)
        {
            return;
        }
    }

    Energy_Pluse_Count(instance, pipeline);

    part = metering_energy_add(metering_energy_ledger_from_instance(instance), ND_ENERGY_FORWARD, mbase_cb->p_pluse);
    merge_update(&update, part);
    mbase_cb->p_pluse = 0;

    part = metering_energy_add(metering_energy_ledger_from_instance(instance), ND_ENERGY_REVERSE, mbase_cb->n_pluse);
    merge_update(&update, part);
    mbase_cb->n_pluse = 0;

    if (update.energy_changed)
    {
        updata_EC_checksum(instance, 0);
    }
    if (update.month_changed)
    {
        updata_EC_checksum(instance, 1);
    }
}

int32_t Get_Cal_Active_Energy(struct mbase_control_block_t* mbase_cb, uint8_t index , uint8_t type)
{
    int32_t energy_kwh = 0;
    int32_t energy_pulse = 0;
    uint8_t word = mbase_cb->active_energy_cal_word;
    
    if((mbase_cb->meter_const==0) || (index>Max_tou_fee))
    {
        return 0;
    }
    if(word & ADD_POS)
    {
        energy_kwh += mbase_cb->active_p[index];
        energy_pulse += mbase_cb->active_p_dec[index];
    }
    if(word & DEC_POS)
    {
        energy_kwh -= mbase_cb->active_p[index];
        energy_pulse -= mbase_cb->active_p_dec[index];
    }
    if(word & ADD_NEG)
    {
        energy_kwh += mbase_cb->active_n[index];
        energy_pulse += mbase_cb->active_n_dec[index];
    }
    if(word & DEC_NEG)
    {
        energy_kwh -= mbase_cb->active_n[index];
        energy_pulse -= mbase_cb->active_n_dec[index];
    }
    
    if(type == 1)
    {
        if(energy_pulse < 0)    
        {   
            energy_pulse = ~energy_pulse+1;
            energy_kwh = energy_pulse*10000/mbase_cb->meter_const;
            energy_kwh = -energy_kwh;
        }
        else
        {
            energy_kwh = energy_pulse*10000/mbase_cb->meter_const;//0.0001kwh
        }
    }
    else
    {
        energy_kwh = energy_kwh*100;//0.01kwh
    }
    return energy_kwh;
}


int32_t Get_Active_Energy(struct mbase_control_block_t* mbase_cb, uint8_t index , uint8_t type , uint8_t pn)
{
    int32_t energy_kwh = 0;
    int32_t energy_pulse = 0;
    
    if((mbase_cb->meter_const==0) || (index>Max_tou_fee))
    {
        return 0;
    }
    if(pn ==0)
    {
        energy_kwh += mbase_cb->active_p[index];
        energy_pulse += mbase_cb->active_p_dec[index];
    }
    else
    {
        energy_kwh += mbase_cb->active_n[index];
        energy_pulse += mbase_cb->active_n_dec[index];
    }

    if(type == 1)
    {
        energy_kwh = energy_pulse*10000 / mbase_cb->meter_const;//0.0001kwh
    }
    else
    {
        energy_kwh = energy_kwh*100;//0.01kwh
    }
    
    return energy_kwh;
}



//有功 电能获取
//phase: 0/1/2/3 : t/a/b/c
//FeeNo: 0:总,  1-12: F1-F12
//type: 0:4字节hex(x.xx), 1:8字节hex(x.xxxx)
//pn:   0:正,   1:反
//有功 电能获取
//phase: 0/1/2/3 : t/a/b/c
//FeeNo: 0:总,  1-12: F1-F12
//type: 0:4字节hex(x.xx), 1:8字节hex(x.xxxx)
//pn:   0:正,   1:反
int64_t Get_Active_Energy_TABC(struct mbase_control_block_t* mbase_cb, uint8_t phase, uint8_t FeeNo , uint8_t type , uint8_t pn)
{
    if((mbase_cb->meter_const == 0) || (FeeNo > Max_tou_fee) || (phase != 0))
    {
        return 0;
    }

    return metering_energy_read(metering_energy_ledger_from_mbase(mbase_cb),
                                pn ? ND_ENERGY_REVERSE : ND_ENERGY_FORWARD,
                                FeeNo,
                                type ? ND_ENERGY_RES_0_0001_KWH : ND_ENERGY_RES_0_01_KWH);
}
//组合有功 电能获取
//FeeNo: 0:总,  1-12: F1-F12
//type: 0:4字节hex(x.xx), 1:8字节hex(x.xxxx)
int64_t Get_Cal_Active_Energy_T(struct mbase_control_block_t* mbase_cb, uint8_t FeeNo , uint8_t type)
{
    if((mbase_cb->meter_const == 0) || (FeeNo > Max_tou_fee))
    {
        return 0;
    }

    return metering_energy_read_combined(
        metering_energy_ledger_from_mbase(mbase_cb), FeeNo,
        type ? ND_ENERGY_RES_0_0001_KWH : ND_ENERGY_RES_0_01_KWH);
}
void Energy_Pluse_Count(struct instance_t* instance, struct pipeline_t* pipeline)
{
    struct mbase_control_block_t* mbase_cb = (struct mbase_control_block_t*)get_pipeline_ctx(instance, pid_meter_base);
    
    //DISABLE_ALL_INT();
    if((ec_pluse_cnt < 64) && (ec_pluse_cnt > 0))
    {
        if(mbase_cb->power_dir == 0)
        {
            mbase_cb->p_pluse += ec_pluse_cnt;
        }
        else
        {
            mbase_cb->n_pluse += ec_pluse_cnt;
        }
        ec_pluse_cnt = 0;
    }
    //ENABLE_ALL_INT();
}

void Energy_Pluse_Add(void)
{
    ec_pluse_cnt++;
}



void Energy_clr(struct instance_t* instance)
{
    uint32_t s_index;
    struct mbase_control_block_t* mbase_cb = (struct mbase_control_block_t*)get_pipeline_ctx(instance, pid_meter_base);
    uint16_t block_len = (offsetof(struct mbase_control_block_t, persistent_energy_EC_label) - offsetof(struct mbase_control_block_t, active_p[0]));

    metering_energy_clear(metering_energy_ledger_from_instance(instance));

    updata_EC_checksum(instance, 0);
    updata_EC_checksum(instance, 1);

    Save_EC2(instance, 0);
    Save_EC2(instance, 1);
    //清 EC1
    s_index = ((uint32_t)(RES_DEV_EEPROM << 24) + ((uint32_t)mbase_block_persistent_eprom << 16) + \
    offsetof(struct mbase_control_block_t, active_p) -  offsetof(struct mbase_control_block_t, persistent_section_start));
    nd_set_offset(instance, s_index, (uint8_t*)&mbase_cb->active_p, block_len);
}

void Energy_Set(struct instance_t* instance, uint32_t basedata, uint8_t dir)
{
    uint32_t s_index;
    struct mbase_control_block_t* mbase_cb = (struct mbase_control_block_t*)get_pipeline_ctx(instance, pid_meter_base);
    uint16_t block_len = (offsetof(struct mbase_control_block_t, persistent_energy_EC_label) - offsetof(struct mbase_control_block_t, active_p[0]));

    if(mbase_cb->factor_mode == false)  return;

    metering_energy_set_total(metering_energy_ledger_from_instance(instance),
                              dir == 0 ? ND_ENERGY_FORWARD : ND_ENERGY_REVERSE,
                              basedata);

    updata_EC_checksum(instance, 0);
    updata_EC_checksum(instance, 1);

    Save_EC2(instance, 0);
    Save_EC2(instance, 1);
    //清 EC1
    s_index = ((uint32_t)(RES_DEV_EEPROM << 24) + ((uint32_t)mbase_block_persistent_eprom << 16) + \
    offsetof(struct mbase_control_block_t, active_p) -  offsetof(struct mbase_control_block_t, persistent_section_start));
    nd_set_offset(instance, s_index, (uint8_t*)&mbase_cb->active_p, block_len);
}
