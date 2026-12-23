
#include <stdbool.h>
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include <stddef.h>
#include <stdint.h>
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/include/meter_flags.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "cpu_surport.h"
#include <math.h>
#include "targets/metering/stategrid_single/board/board_rn8209.h"
#include "targets/metering/stategrid_single/board/meter_status.h"
#include "targets/metering/stategrid_single/app/metering/rn8209_target.h"
#include "infra/soc/v85xxp/v8500/v85xxp_system.h"
#include "components/core/utils/utils.h"
#include "domains/metering/metering_input.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "targets/metering/stategrid_single/app/metering/metering_applications.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"

/* Calibration state is owned by the board aggregate; these aliases keep the
 * metrology code's spelling. */
#define over_Imax (stategrid_board_root()->app.over_Imax)
#define Rn8209Adj_K (stategrid_board_root()->app.rn8209_adj_k)
#define Buffer (stategrid_board_root()->app.measurement_buffer)
#define avg_activepower_cnt (stategrid_board_root()->app.avg_activepower_cnt)
#define avg_activepower_sum (stategrid_board_root()->app.avg_activepower_sum)
#define adj_std_source (stategrid_board_root()->app.adj_std)
#define emu_voltage_adj (stategrid_board_root()->app.emu_voltage_adj)
#define adj_poffset (stategrid_board_root()->app.adj_poffset)

#define	lock_voltage_compensate	0xa5
#define	compensate_end			0x00
#define	compensate_start		0x01

/* Compact single-precision asin for the factory phase correction. Keeps the
 * ARM image off libm's large asinf/sqrtf pair; error is under 1e-5 rad. */
static uint32_t nd_fbits2u(uint32_t u)
{
    uint32_t exp = (u >> 23) & 0xFFu;
    uint32_t mant;

    if ((u & 0x80000000u) != 0u || exp < 127u) {
        return 0u;
    }
    if (exp > 158u) {
        return 0xFFFFFFFFu;
    }
    mant = (u & 0x7FFFFFu) | 0x800000u;
    if (exp > 150u) {
        return mant << (exp - 150u);
    }
    return mant >> (150u - exp);
}

static uint32_t nd_f2u(float x)
{
    union { float f; uint32_t u; } v;

    v.f = x;
    return nd_fbits2u(v.u);
}

static int32_t nd_f2i(float x)
{
    union { float f; uint32_t u; } v;
    uint32_t mag;

    v.f = x;
    mag = nd_fbits2u(v.u & 0x7FFFFFFFu);
    if ((v.u & 0x80000000u) != 0u) {
        return mag >= 0x80000000u ? INT32_MIN : -(int32_t)mag;
    }
    return (int32_t)mag;
}

static uint32_t nd_fkey(float f)
{
    union { float f; uint32_t u; } v;

    v.f = f;
    return (v.u & 0x80000000u) ? ~v.u : (v.u | 0x80000000u);
}

static int nd_f_gt(float a, float b)
{
    return nd_fkey(a) > nd_fkey(b);
}

static int nd_f_lt(float a, float b)
{
    return nd_fkey(a) < nd_fkey(b);
}

static int nd_f_ge0(float x)
{
    union { float f; uint32_t u; } v;

    v.f = x;
    return (v.u & 0x80000000u) == 0u || (v.u & 0x7fffffffu) == 0u;
}

static int nd_f_le0(float x)
{
    union { float f; uint32_t u; } v;

    v.f = x;
    return (v.u & 0x80000000u) != 0u || (v.u & 0x7fffffffu) == 0u;
}

static uint32_t load_le(const uint8_t *p, uint8_t count)
{
    uint32_t v = 0;

    while (count != 0) {
        count--;
        v = (v << 8) | p[count];
    }
    return v;
}

static int16_t nd_pgain_from_err(float err)
{
    if (nd_f_ge0(err)) {
        return (int16_t)nd_f2i(err * 32768);
    }
    return (int16_t)nd_f2i(65535 + err * 32768);
}

static float nd_rel_err(uint32_t calc, uint32_t corr)
{
    if (calc > corr) {
        return (calc - (float)corr) / (float)corr;
    }
    return -((corr - (float)calc) / (float)corr);
}

static float nd_sqrtf_pos(float x)
{
    union { float f; uint32_t u; } v;
    float y;

    v.f = x;
    if ((v.u & 0x80000000u) != 0u || (v.u & 0x7fffffffu) == 0u) {
        return 0.0f;
    }
    v.u = (v.u >> 1) + 0x1fc00000u;
    y = v.f;
    y = 0.5f * (y + x / y);
    y = 0.5f * (y + x / y);
    y = 0.5f * (y + x / y);
    y = 0.5f * (y + x / y);
    return y;
}

static float nd_asinf(float x)
{
    static const float c[] = {
        0.16666667f, 0.075f, 0.044642857f, 0.030381944f,
        0.022372159f, 0.017352764f, 0.013964844f, 0.0115518f,
    };
    int neg = nd_f_lt(x, 0.0f);
    float sign = neg ? -1.0f : 1.0f;
    float ax = neg ? -x : x;
    int swap = nd_f_gt(ax, 0.5f);
    float y = swap ? nd_sqrtf_pos((1.0f - ax) * 0.5f) : ax;
    float y2 = y * y;
    float p = c[7];

    if (nd_fkey(ax) >= 0xbf800000u) {
        return sign * 1.5707963f;
    }
    for (int i = 6; i >= 0; i--) {
        p = p * y2 + c[i];
    }
    p = y + (y * y2) * p;
    if (swap) {
        p = 1.5707963f - 2.0f * p;
    }
    return sign * p;
}

static __attribute__((noinline)) float nd_phase_angle(float err)
{
    return nd_asinf(-err/1.732f)*100.0f*57.29578f;
}

static int rn8209_read(void *instance, uint8_t reg, void *buf,
                       uint8_t len)
{
    return nd_rn8209_read(board_rn8209(stategrid_context_board(instance)), reg, buf, len);
}

static int rn8209_write(void *instance, uint8_t reg, const void *buf,
                        uint8_t len)
{
    return nd_rn8209_write(board_rn8209(stategrid_context_board(instance)), reg, buf, len);
}

static int rn8209_write_raw(void *instance, uint8_t reg,
                            const void *buf, uint8_t len)
{
    return nd_rn8209_write_raw(board_rn8209(stategrid_context_board(instance)), reg, buf, len);
}

static int rn8209_command(void *instance, uint8_t command)
{
    return nd_rn8209_command(board_rn8209(stategrid_context_board(instance)), command);
}

static void rn8209_write_heat_cmp(void *instance, const void *data)
{
    rn8209_command(instance, 0x02);
    rn8209_command(instance, 0xBA);
    rn8209_command(instance, 0x7F);
    rn8209_command(instance, 0x5C);
    rn8209_write_raw(instance, ND_RN8209_HEAT_CMP, data, 2);
}

static int meter_slot_decode(uint8_t addr, uint8_t *slot, uint16_t *table)
{
    if (addr < 0x80u) {
        return 0;
    }
    if (addr >= 0x90u) {
        if (addr >= 0xA0u) {
            *slot = (uint8_t)(addr - 0xA0u);
            *table = Heat_Value_05L;
        } else {
            if (addr >= 0x9Fu) {
                return -1;
            }
            *slot = (uint8_t)(addr - 0x90u);
            *table = Heat_Value_10L;
        }
        return *slot < 15u ? 1 : -1;
    }
    *slot = (uint8_t)(addr - 0x80u);
    *table = Un_Cmp_Value;
    return *slot > 3u ? -1 : 2;
}

static uint32_t rn8209_read24(void *instance, uint8_t reg, uint8_t *valid)
{
    uint32_t value = 0;

    rn8209_read(instance, reg, &value, 3);
    if ((value & 0x00800000u) != 0u) {
        if (valid != NULL) {
            *valid = 0;
        }
        return 0;
    }
    if (valid != NULL) {
        *valid = 1;
    }
    return value & 0x00FFFFFFu;
}

static void delay_10x(uint16_t us)
{
    for (uint8_t j = 0; j < 10; j++) {
        mcu_delay_us(us);
        mcu_clear_watchdog();
    }
}

static void eeprom_store_gain(void *port, int16_t Pgain, uint8_t *adj_buf)
{
    uint32_t addr = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + ADJ_Pgain0);

    nd_get_index_port(port, addr, adj_buf, 8);
    memcpy(adj_buf, &Pgain, 2);
    nd_set_index_port(port, addr, adj_buf, 8);
    addr = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + ADJ_K);
    nd_set_index_port(port, addr, (uint8_t *)&Rn8209Adj_K.u, 16);
}

static int rn8209_apply_adjustment(void *instance,
                                   const struct Rn8209AdjSet_t *set)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    static const uint16_t heat_defaults[9] = {
        0x3E40, 0x3F41, 0x4042, 0x4143, 0x4244,
        0x4345, 0x4446, 0x4547, 0x4648,
    };
    uint16_t emucon2 = 0;
    uint32_t data = 0;
    uint32_t addr;
    uint8_t i;

    rn8209_command(instance, ND_RN8209_CMD_WR_EN);
    /* The old adjustment sequence waited an extra 10 ms before the first
     * write; the chip needs the write-enable command to settle. */
    nd_rn8209_delay_us(board_rn8209(stategrid_context_board(instance)), 10000);
    if (rn8209_write(instance, ND_RN8209_GPQA, &set->Gpq, 2) != 0
        || rn8209_write(instance, ND_RN8209_PHSA, &set->Phs, 1) != 0
        || rn8209_write(instance, ND_RN8209_APOSA, &set->Apos, 2) != 0
        || rn8209_write(instance, ND_RN8209_IARMSOS, &set->Irmsos, 2) != 0) {
        return -1;
    }
    if (rn8209_read(instance, ND_RN8209_EMUCON2, &emucon2, 2) != 0) {
        return -1;
    }
    if ((set->Phs & 0x0100u) == 0x0100u) {
        emucon2 |= 0x0100u;
    } else {
        emucon2 &= (uint16_t)~0x0100u;
    }
    if (rn8209_write(instance, ND_RN8209_EMUCON2, &emucon2, 2) != 0) {
        return -1;
    }

    if ((nd_meter_status_metertype(instance) & F_Compen_En) == F_Compen_En) {
        addr = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16)
                + Heat_Cmp_Value);
        nd_get_index_port(port, addr, (uint8_t *)&data, 2);
        for (i = 0; i < 9; i++) {
            if (data == heat_defaults[i]) {
                break;
            }
        }
        if (i >= 9) {
            data = 0x4244;
        }
        rn8209_write_heat_cmp(instance, &data);
    }

    rn8209_command(instance, ND_RN8209_CMD_WR_DIS);
    return 0;
}

static __attribute__((noinline)) uint16_t rn8209_read_adj_other(void *port, uint16_t *pstart)
{
    uint32_t temp = 0;
    uint32_t addr = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + ADJ_Other);

    nd_get_index_port(port, addr, (uint8_t *)&temp, 4);
    if (pstart != NULL) {
        uint16_t ps = (uint16_t)temp;
        if (ps == 0 || ps == 0xFFFFu) {
            ps = Pstart_default;
        }
        *pstart = ps;
    }
    {
        uint16_t hf = (uint16_t)(temp >> 16);
        if (hf == 0 || hf == 0xFFFFu) {
            hf = Hfconst_default;
        }
        return hf;
    }
}

static __attribute__((noinline)) void rn8209_read_adj_set(void *port, struct Rn8209AdjSet_t *set)
{
    uint8_t adj_buf[8];
    uint32_t addr = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + ADJ_Pgain0);

    nd_get_index_port(port, addr, adj_buf, 8);
    memcpy(set, adj_buf, sizeof(*set));
}

static int rn8209_chip_start(void *instance)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    nd_rn8209_control_param_t param;
    struct Rn8209AdjSet_t set;

    param.hfconst = rn8209_read_adj_other(port, &param.pstart);
    param.gain = 0;

    if (nd_rn8209_control(board_rn8209(stategrid_context_board(instance)), ND_RN8209_CONTROL_POWER_ON,
                          &param) != 0) {
        nd_meter_status_emu_error_set(instance, 1);
        return -1;
    }

    rn8209_read_adj_set(port, &set);
    (void)rn8209_apply_adjustment(instance, &set);
    nd_meter_status_emu_error_set(instance, 0);
    return 0;
}

int rn8209_target_power(void *instance, int power_on)
{
    if (!power_on) {
        return nd_rn8209_control(board_rn8209(stategrid_context_board(instance)), ND_RN8209_CONTROL_POWER_OFF,
                                 NULL);
    }
    return rn8209_chip_start(instance);
}

int rn8209_target_check(void *instance)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    nd_rn8209_control_param_t param;
    struct Rn8209AdjSet_t set;

    param.hfconst = rn8209_read_adj_other(port, NULL);
    param.pstart = 0;
    rn8209_read_adj_set(port, &set);
    param.gain = set.Gpq;

    return nd_rn8209_control(board_rn8209(stategrid_context_board(instance)), ND_RN8209_CONTROL_CHECK, &param);
}

unsigned int cal_pstart(float k)
{
    unsigned int p_start = nd_f2u(0.1375f / k);
    return p_start;
}

float cal_kp(unsigned int hfcst)
{
    float K = 7500.7556f / ((float)hfcst * (float)IMP);
    return K;
}

/*自热补偿函数*/
/* 电压影响量补偿 */
void voltage_compensate(void *instance, void *pipeline, uint8_t mode)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

	uint16_t value=0,tmp=0;
    uint32_t s_index=0;
    uint8_t buf[8];
	
	if(mode == compensate_start)    //开始
	{
        uint32_t voltage = nd_mbase_voltage_ac(nd_mb_mbase(instance));

        s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + Un_Cmp_Value);
        nd_get_index_port(port, s_index, (uint8_t *)&emu_voltage_adj.un80_offset, 8);

		if(voltage > 2520)
		{
			tmp = emu_voltage_adj.un115_offset;
		}
		else if(voltage > 2410)
		{
			tmp = emu_voltage_adj.un110_offset;
		}
		else if(voltage > 1970)
		{
			tmp = emu_voltage_adj.un90_offset;
		}
		else if(voltage > 1750)
		{
			tmp = emu_voltage_adj.un80_offset;
		}
        rn8209_read(instance, ND_RN8209_APOSA, &value, 2);   //读取计量芯片寄存器功率偏移
        
        if(tmp != value)
        {
            rn8209_command(instance, ND_RN8209_CMD_WR_EN);
            rn8209_write(instance, ND_RN8209_APOSA, &tmp, 2);
            adj_std_source.lock |= lock_voltage_compensate;
            rn8209_command(instance, ND_RN8209_CMD_WR_DIS);
        }
	}
	else//结束
	{
		if((adj_std_source.lock & lock_voltage_compensate) == lock_voltage_compensate)
		{
            rn8209_command(instance, ND_RN8209_CMD_WR_EN);
			s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + ADJ_Pgain0);
            nd_get_index_port(port, s_index, (uint8_t *)&buf[0], 8);

            memcpy(&tmp, (uint8_t *)&buf[2], 2);//功率偏移
            rn8209_write(instance, ND_RN8209_APOSA, &tmp, 2);
            adj_std_source.lock &= ~lock_voltage_compensate;
            rn8209_command(instance, ND_RN8209_CMD_WR_DIS);
		}
	}
}

void emu_calibration_clear(void *instance)
{
    signed short Pgain = 0;
    unsigned char Tofst = 0;
    
    Rn8209Adj_K.u = REAL_K_U_INIT;
    Rn8209Adj_K.il = REAL_K_I_INIT;
    Rn8209Adj_K.p = REAL_K_P_INIT;
    
    rn8209_command(instance, ND_RN8209_CMD_WR_EN);
    rn8209_write(instance, ND_RN8209_GPQA, &Pgain, 2);
    rn8209_write(instance, ND_RN8209_PHSA, &Tofst, 1);
    rn8209_command(instance, ND_RN8209_CMD_WR_DIS);
    
}

uint8_t get_uip(void *instance, uint8_t *Tu, uint8_t *Ti, uint8_t *Tp, uint8_t cnt )
{
    uint8_t i=0;
    uint32_t P_value=0;
    uint32_t TempUrms = 0, TempIrms = 0, TempPw = 0;
    
    for (i = 0; i < cnt; i++)
    {
        //获取电压
        TempUrms += rn8209_read24(instance, ND_RN8209_URMS, NULL);
        //获取电流
        TempIrms += rn8209_read24(instance, ND_RN8209_IARMS, NULL);

        //获取功率
        rn8209_read(instance, ND_RN8209_POWERPA, &P_value, 4);
        if(P_value >= 0x80000000)
            P_value=~P_value;
        TempPw += P_value;

        delay_10x(50000);
    }
    TempUrms = TempUrms/3;
    TempIrms = TempIrms/3;
    TempPw   = TempPw/3;
    memcpy(Tu, (uint8_t*)&TempUrms, 4);
    memcpy(Ti, (uint8_t*)&TempIrms, 4);
    memcpy(Tp, (uint8_t*)&TempPw, 4);
    return 0;
}

/***************************** 0.5L 100%Ib 增益，相位修正 *********************************/
void meterchip_adj_self(void *instance , struct factor_adj_meter_t *adj_data)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    unsigned char Tofst, adj_buf[8];
    signed short Pgain;
    unsigned long TempUrms, TempIrms, TempPw, CalcPw, Corretion_Pw, I2_value=0;
    unsigned long BaseErr=0,addr=0;
    float err=0;
    memset((unsigned char*)Buffer,0x00,16);

    if(adj_data == 0)
    {
        return;
    }
    BaseErr = 0;

    if (adj_data->adjflag & F_ALadj)
    {
        get_uip(instance, (uint8_t*)&TempUrms, (uint8_t*)&TempIrms, (uint8_t*)&TempPw, 3);

        if (mem_compare( &adj_data->Ua, Buffer, 12 ) != 0)
        {
            rn8209_command(instance, ND_RN8209_CMD_WR_EN);
            
            Corretion_Pw = nd_f2u(((float)adj_data->Ua*(float)adj_data->Ia/100000)/Rn8209Adj_K.p);//台体视在功率
            CalcPw = nd_f2u(((float)TempUrms * (float)TempIrms)/32768); //表视在功率

            Rn8209Adj_K.u = (float)adj_data->Ua/TempUrms;
            Rn8209Adj_K.il = (float)adj_data->Ia/TempIrms;

            err = (CalcPw - (float)Corretion_Pw)/(float)Corretion_Pw;
            err = err + (float)BaseErr*0.01f;
            err = (-err/(1+err));
            Pgain = nd_pgain_from_err(err);

            eeprom_store_gain(port, Pgain, adj_buf);
            
            rn8209_write(instance, ND_RN8209_GPQA, &Pgain, 2);
            CalcPw = nd_f2u((float)TempPw*(1+err));
            Corretion_Pw = nd_f2u(((float)adj_data->Pa/10)/Rn8209Adj_K.p);
            err = (float)(CalcPw - Corretion_Pw)/(Corretion_Pw);
            err = nd_phase_angle(err);
            if (nd_f_ge0(err))
        	{
        		Tofst = (unsigned char)(nd_f2u(err)>>1);
        	}
        	else
        	{
        		Tofst = (unsigned char)(nd_f2u(512+err)>>1);
        	}
            rn8209_write(instance, ND_RN8209_PHSA, &Tofst, 1);
            
            addr = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + ADJ_Pgain0);
            adj_buf[6] = Tofst;
            nd_set_index_port(port, addr, (uint8_t*)adj_buf, 8);
            
            rn8209_command(instance, ND_RN8209_CMD_WR_DIS);
            
        }
    }
    if (adj_data->adjflag & F_ANadj)
    {
        if (mem_compare( &adj_data->Ian, Buffer, 4 ) != 0)
        {
            rn8209_read(instance, ND_RN8209_IBRMS, &I2_value, 3);
            Rn8209Adj_K.in = (float)adj_data->Ian/10/I2_value;
            
            addr = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + ADJ_K);
            nd_set_index_port(port, addr, (uint8_t*)&Rn8209Adj_K.u, 16);
        }
    }
}

//取6次平均值
unsigned long Get_Aver(void *instance, unsigned char Reg_Addr)
{
    unsigned long Temp_B32, SPIOpData;
	unsigned char i, Cnt, Num = 6;
    uint8_t valid;
	
	Temp_B32 = 0;
	Cnt = 0;
	for(i=0; i<Num; i++)
	{
        SPIOpData = rn8209_read24(instance, Reg_Addr, &valid);
        if(valid)
        {
            Cnt++;
        }
        Temp_B32 += SPIOpData;

        delay_10x(5000);
	}
	if( Cnt == 0 ) Cnt = 1;
	SPIOpData = Temp_B32/Cnt;
	
	return (SPIOpData);
}

//电流A/B有效值偏置修正(220V,I=0,1.0)
unsigned char IxRMSOS_Adjust(void *instance, unsigned char CH)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    unsigned long SPIOpData;
    uint32_t index = (CH == 1) ? ADJ_Pgain0 : (CH == 2) ? ADJ_Pgain1 : 0;
    uint32_t s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + index);
    unsigned char temp_buffer[8]={0,};
    int32_t offset = 0;
    
    nd_get_index_port(port, s_index, temp_buffer, 8);
    
	if(CH == 1) SPIOpData = Get_Aver(instance, 0X22);
	else SPIOpData = Get_Aver(instance, 0X23);

	SPIOpData = SPIOpData * SPIOpData;		//平方

	SPIOpData = ~SPIOpData+1;
	SPIOpData = (SPIOpData & 0x00FFFF00);					//取中间4位

    temp_buffer[4] = (unsigned char)(SPIOpData>>8);
    temp_buffer[5] = (unsigned char)(SPIOpData>>16);
    
    nd_set_index_port(port, s_index, temp_buffer, 8);

    memcpy((uint8_t*)&offset, (uint8_t*)&temp_buffer[4], 2);
    
    rn8209_command(instance, ND_RN8209_CMD_WR_EN);
    if(CH == 1)
        rn8209_write(instance, ND_RN8209_IARMSOS, (uint8_t *)&offset, 2);
    else if(CH == 2)
        rn8209_write(instance, ND_RN8209_IBRMSOS, (uint8_t *)&offset, 2);
    rn8209_command(instance, ND_RN8209_CMD_WR_DIS);
	return 0;
}

/************************************ 5%Ib 功率偏移修正 *******************************/
void Poffset_adj_oneself(void *instance)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    int32_t Gpqa, Aposa;
    uint32_t s_index = 0;
    float temp2;
    uint8_t buffer[8],tmp[8];
    
    if(adj_poffset.flag != 0xA55AA55A)  return;
    
    if(adj_poffset.tick < 10)
    {
        adj_poffset.tick ++;
        adj_poffset.power_avg += nd_mbase_active_power(nd_mb_mbase(instance));//获取功率
        if(adj_poffset.tick == 10)
        {
            if(adj_poffset.power_avg < 0)   adj_poffset.power_avg = ~adj_poffset.power_avg+1;
            adj_poffset.power_avg = adj_poffset.power_avg/10;//留1位小数
            adj_poffset.ps = adj_poffset.ps/10; //留1位小数
            s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + ADJ_Pgain0);    
            nd_get_index_port(port, s_index, buffer, 8);
            memcpy(&Gpqa, &buffer[0], 2);   //取增益
            
            if(Gpqa & 0x8000)
            {
                Gpqa -= 65536;
            }
            temp2 = (float)Gpqa / 32768;
            Aposa = nd_f2i((adj_poffset.ps/Rn8209Adj_K.p - adj_poffset.power_avg/Rn8209Adj_K.p)/(1 + temp2));
                
            if(Aposa <0)
            {
                Aposa += 65535;
            }
            rn8209_command(instance, ND_RN8209_CMD_WR_EN);
            rn8209_write(instance, ND_RN8209_APOSA, (uint8_t *)&Aposa, 2);
            rn8209_command(instance, ND_RN8209_CMD_WR_DIS);
             
            memcpy(&buffer[2] , &Aposa , 2);
            nd_set_index_port(port, s_index, buffer, 8);

            //写电压影响量补偿
            {
                uint32_t aposa16 = (uint16_t)Aposa;
                uint32_t aposa_pair = aposa16 | (aposa16 << 16);
                memcpy(tmp, &aposa_pair, 4);
                memcpy(tmp + 4, &aposa_pair, 4);
            }
            s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + Un_Cmp_Value);
            nd_set_index_port(port, s_index, (uint8_t *)tmp, 8);
        }
    }
}

typedef struct 
{
    uint8_t address;
    uint8_t len;
}meterchip;

const  meterchip  Mtable[9]=
{
    0x20,   2,  //快速有功脉冲计数器
    0x22,   3,  //通道A电流的有效值
    0x23,   3,  //通道B电流的有效值
    0x24,   3,  //电压有效值
    0x26,   4,  //有功功率A
    0x27,   4,  //有功功率B
    0x28,   4,  //无功功率
    0x2d,   3,  //计量状态及校验和寄存器
    0x50,   2,  //自热补偿寄存器
};


uint8_t rn8209c_get( void *instance, uint8_t *p_rx, uint8_t* p_tx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    uint8_t addr=0,lenth=0,i;
    int16_t tmp[15];
    uint32_t s_index=0,data=0;
    //uint8_t* buf = p_tx;
    
    addr = *p_rx;
    *p_tx = addr;
    memset( p_tx+1,0x00,4);
    {
        uint8_t slot;
        uint16_t table;
        int kind = meter_slot_decode(addr, &slot, &table);
        if (kind < 0) return false;
        if (kind > 0) {
            uint8_t len = (kind == 1) ? 30u : 8u;
            s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + table);
            nd_get_index_port(port, s_index, (uint8_t *)&tmp[0], len);
            memcpy(p_tx + 1, (uint8_t *)&tmp[slot], 2);
            return 2;
        }
    }
    if(addr <= 0x17)
    {
        if((addr==0x07)||(addr == 0x08))
            lenth = 1;
        else
            lenth = 2;
        rn8209_read(instance, addr, &data, lenth);
        
        if(addr == 0x17)
        {
            data = data>>8;
        }
        memcpy( p_tx+1, (uint8_t*)&data, lenth);
        
        return lenth;
    }
    else
    {
        for(i=0; i<9; i++)
        {
            if(addr == Mtable[i].address)
            {
                rn8209_read(instance, addr, &data, Mtable[i].len);
                memcpy( p_tx+1, (uint8_t*)&data, Mtable[i].len);
                return Mtable[i].len;
            }
        }
    }
    return false;
}

int rn8209c_set( void *instance, uint8_t *p_rx )
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    uint8_t addr=0,lenth=0,temp_buffer[8];
    int16_t tmp,temp[15];
    uint32_t s_index=0,data=0;
    uint8_t* buf = p_rx;
    
    addr = *(buf+4);//地址
    memcpy((uint8_t*)&data, buf, 2);//数据
    
    if((addr==0x07)||(addr==0x08))//相位寄存器
        lenth = 1;
    else
        lenth = 2;
    
    if(addr<=0x17)//00~17H,需要效验
    {
        rn8209_command(instance, ND_RN8209_CMD_WR_EN);
        if(addr == 0x17)
        {
            rn8209_read(instance, ND_RN8209_EMUCON2, &tmp, 2);
            if(data == 0x01)
            {
                data = tmp | 0x0100;
            }
            else
            {
                data = tmp & 0xFEFF;
            }
        }
        rn8209_write(instance, addr, (uint8_t *)&data, lenth);
        memcpy((uint8_t*)&tmp, (uint8_t*)&data, lenth);
        rn8209_command(instance, ND_RN8209_CMD_WR_DIS);
        
        s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + ADJ_Pgain0);    //火线增益、相位
        nd_get_index_port(port, s_index, temp_buffer, 8);
        if (addr == 0x05 || addr == 0x0A || addr == 0x0E)//存入EEPROM
        {
            uint8_t off = (addr == 0x05) ? 0u : (addr == 0x0A) ? 2u : 4u;
            temp_buffer[off] = (uint8_t)data;
            temp_buffer[off + 1] = (uint8_t)(data>>8);
        }
        else if (addr == 0x07)//相位
        {
            temp_buffer[6] = (uint8_t)data;
        }
        else if (addr == 0x17)//相位微调
        {
            temp_buffer[7] = (uint8_t)(data>>8);
        }
        nd_set_index_port(port, s_index, temp_buffer, 8);
        if(addr == 0x0A)    //功率偏置设置时刷新电压影响量参数
        {
            s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + Un_Cmp_Value);
            nd_get_index_port(port, s_index, (uint8_t *)&temp_buffer, 8);
            temp_buffer[2] = (uint8_t)data;
            temp_buffer[3] = (uint8_t)(data>>8);
            nd_set_index_port(port, s_index, (uint8_t *)&temp_buffer, 8);
        }
          
        s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + ADJ_Other);    
        nd_get_index_port(port, s_index, temp_buffer, 4);
        if (addr == 0x03 || addr == 0x02)
        {
            uint8_t off = (addr == 0x03) ? 0u : 2u;
            temp_buffer[off] = (uint8_t)data;
            temp_buffer[off + 1] = (uint8_t)(data>>8);
        }
        nd_set_index_port(port, s_index, temp_buffer, 4);
    }
    else if (addr >= 0x80)
    {
        uint8_t slot;
        uint16_t table;
        int kind = meter_slot_decode(addr, &slot, &table);
        if (kind <= 0) return false;
        uint8_t len = (kind == 1) ? 30u : 8u;
        s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + table);
        nd_get_index_port(port, s_index, (uint8_t *)&temp[0], len);
        memcpy((uint8_t *)&temp[slot], buf, 2);
        nd_set_index_port(port, s_index, (uint8_t *)&temp[0], len);
    }
    else if(addr == 0x51)   //自热补偿（硬件）
    {
        s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + Heat_Cmp_Value);
        nd_set_index_port(port, s_index, (uint8_t*)&data, 2);
        
        rn8209_command(instance, ND_RN8209_CMD_WR_EN);
        rn8209_write_heat_cmp(instance, &data);
        rn8209_command(instance, ND_RN8209_CMD_WR_DIS);
    }
    return true;
}


void meteric_para_clr(void *instance, uint8_t *p_rx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    uint32_t s_index=0;
    uint16_t pstart = Pstart_default, hfconst = Hfconst_default;
    uint8_t buf[8];
    float kp=0;
    
    memset(buf, 0x00, 8);
    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + ADJ_Pgain0);    //火线增益、相位
    nd_set_index_port(port, s_index, buf, 8);
    
    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + ADJ_Pgain1);    //零线增益、相位
    nd_set_index_port(port, s_index, buf, 8);
    
    if(p_rx != 0)
    {
        memcpy((uint8_t*)&hfconst, p_rx+3, 2);
        kp = cal_kp(hfconst);           //计算功率K系数
        pstart = cal_pstart(kp);        //计算启动阈值
    }
    memcpy(buf, (uint8_t*)&pstart, 2);
    memcpy((uint8_t*)&buf[2], (uint8_t*)&hfconst, 2);//写入脉冲速率
        
    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + ADJ_Other);
    nd_set_index_port(port, s_index, buf, 4);
    
    Rn8209Adj_K.u = REAL_K_U_INIT;
    Rn8209Adj_K.il = REAL_K_I_INIT;
    Rn8209Adj_K.in = 0;
    Rn8209Adj_K.p = (p_rx == 0) ? REAL_K_P_INIT : kp;
    
    s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + ADJ_K);
    nd_set_index_port(port, s_index, (uint8_t*)&Rn8209Adj_K.u, 16);
    
    if((nd_mbase_metertype(nd_mb_mbase(instance)) & F_Compen_En) == F_Compen_En)    //开启补偿功能
    {
        memset(buf, 0x00, 8);
        s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + Un_Cmp_Value);
        nd_set_index_port(port, s_index, (uint8_t*)&buf[0], 8);
        
        s_index = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + Heat_Cmp_Value);
        nd_set_index_port(port, s_index, (uint8_t*)&buf[0], 2);
    }
}

void get_std_uip(uint8_t *Tu, uint8_t *Ti, uint8_t *Tp, uint8_t *p_rx)
{
    uint32_t std_u, std_i, std_p;
    
    std_u = long_bcd_tohex(load_le(p_rx+2, 3) >> 4);
    std_i = long_bcd_tohex(load_le(p_rx+6, 2)) * 10;
    std_p = long_bcd_tohex(load_le(p_rx+9, 4) >> 4);
    
    memcpy(Tu, (uint8_t*)&std_u, 4);
    memcpy(Ti, (uint8_t*)&std_i, 4);
    memcpy(Tp, (uint8_t*)&std_p, 4);
}

uint8_t adj_10L(void *instance , uint8_t *p_rx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    uint32_t TempUrms, TempIrms, TempPw, std_u, std_i, std_p, Corretion_Pw;
    uint32_t CalcPw;
    uint8_t adj_buf[8];
    float err;
    signed short Pgain;
    
    get_uip(instance, (uint8_t*)&TempUrms, (uint8_t*)&TempIrms, (uint8_t*)&TempPw, 3);
    
    get_std_uip((uint8_t*)&std_u, (uint8_t*)&std_i, (uint8_t*)&std_p, p_rx);
    
    if((std_u == 0) || (std_i == 0) || (std_p == 0))    return 0;
    
    rn8209_command(instance, ND_RN8209_CMD_WR_EN);
    
    Corretion_Pw = nd_f2u(((float)std_u*(float)std_i/100000)/Rn8209Adj_K.p);//台体视在功率
    CalcPw = (uint32_t)(((uint64_t)TempUrms * TempIrms) / 32768u);//表视在功率

    Rn8209Adj_K.u = (float)std_u/TempUrms;
    Rn8209Adj_K.il = (float)std_i/TempIrms;
    
    err = nd_rel_err(CalcPw, Corretion_Pw);
    
    err = (-err/(1+err));
    Pgain = nd_pgain_from_err(err);
    
    eeprom_store_gain(port, Pgain, adj_buf);
    
    rn8209_write(instance, ND_RN8209_GPQA, &Pgain, 2);
    
    rn8209_command(instance, ND_RN8209_CMD_WR_DIS);
    
    
    return 1;
}

uint8_t adj_05L(void *instance , uint8_t *p_rx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    uint32_t TempUrms, TempIrms, TempPw, std_u, std_i, std_p, Corretion_Pw;
    uint32_t CalcPw, addr;
    uint8_t adj_buf[8];
    float err;
    signed short Ph;
    
    get_uip(instance, (uint8_t*)&TempUrms, (uint8_t*)&TempIrms, (uint8_t*)&TempPw, 3);
    
    get_std_uip((uint8_t*)&std_u, (uint8_t*)&std_i, (uint8_t*)&std_p, p_rx);
    
    if((std_u == 0) || (std_i == 0) || (std_p == 0))    return 0;
    
    rn8209_command(instance, ND_RN8209_CMD_WR_EN);
    
    TempPw = nd_f2u(Rn8209Adj_K.p * TempPw * 10);
    
    Corretion_Pw = std_p;//台体功率
    CalcPw = TempPw;//表功率
    
    err = nd_rel_err(CalcPw, Corretion_Pw);
    
    err = nd_phase_angle(err);
    
	if (nd_f_le0(err))
	{
		Ph = (int16_t)nd_f2i(err) / 2;
	}
	else
	{
		Ph = (int16_t)nd_f2i(512+err) / 2;
	}
	Ph &= 0x00FF;
    
    addr = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + ADJ_Pgain0);
    nd_get_index_port(port, addr, (uint8_t*)&adj_buf[0], 8);
    memcpy((uint8_t*)&adj_buf[6], (uint8_t*)&Ph, 2);
    nd_set_index_port(port, addr, (uint8_t*)&adj_buf[0], 8);
    
    rn8209_write(instance, ND_RN8209_PHSA, &Ph, 1);
    
    rn8209_command(instance, ND_RN8209_CMD_WR_DIS);
    
    
    return 0;
}

unsigned char ft_adj_meter(void *instance, uint8_t *p_rx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    uint32_t id=0,I2_value=0,in=0,addr=0;
    uint8_t cmd = 0;
    
    cmd = *p_rx;
    switch(*(p_rx-1))
    {
        case 0x07://校表初始化
            id = load_le(p_rx, 3);
            if(id == 0x02FC01)
            {
                meteric_para_clr(instance, p_rx);
                rn8209_target_power(instance, 1);
            }
            break;
        case 0x11://校表
            switch(cmd)
            {
                case 0x11://1.0L增益，A相电流
                  adj_10L(instance , p_rx);
                  break;
                  
                case 0x15://0.5L相位
                  adj_05L(instance , p_rx);
                  break;
                  
                case 0x31://小信号修正
                  adj_poffset.tick = 0;
                  adj_poffset.flag = 0xA55AA55A;
                  memcpy((uint8_t*)&adj_poffset.power_avg, p_rx+9, 4);
                  adj_poffset.ps = long_bcd_tohex(adj_poffset.power_avg)/10;
                  adj_poffset.power_avg = 0;
                  break;
                  
                case 0xC0://有效值偏移修正
                  IxRMSOS_Adjust(instance, 1);
                  IxRMSOS_Adjust(instance, 2);
                  break;
                case 0x51://零线电流系数
                  I2_value = load_le(p_rx+6, 4);
                  in = long_bcd_tohex(I2_value);
                  I2_value = 0;
                  rn8209_read(instance, ND_RN8209_IBRMS, &I2_value, 3);
                  Rn8209Adj_K.in = (float)in/I2_value;
                  addr = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + ADJ_K);
                  nd_set_index_port(port, addr, (uint8_t*)&Rn8209Adj_K.u, 16);
                  break;
                  
                default:
                  return 1;
                  break;
            }
            break;
        default:
            break;
    }
    return 0;
    
}

void Electrical_measurement(void *instance, void *pipeline)
{
    struct mbase_control_block_t *mb = nd_mb_mbase(instance);
    int32_t temp = 0;
    float pf, pa, u, i;
    int32_t active;
    int32_t abs_active;
    int32_t current_n;

    if (nd_mbase_meter_start_cnt(mb) > 0)
    {
        nd_mbase_meter_start_cnt(mb)--;
    }
    
    if (nd_mbase_meter_start_cnt(mb) == 1)
    {
       start_emu_signal_pro();
    }
    
    rn8209_read(instance, ND_RN8209_DEVICEID, &temp, 3);
    if (temp != 0x00820900)
    {
        nd_mbase_EmuErrS_status(mb) = EVENT_SET;
        return;
    }
    nd_mbase_EmuErrS_status(mb) = EVENT_RESET;
   
    
    //读计量芯片电压
    temp = 0;
    rn8209_read(instance, ND_RN8209_URMS, &temp, 3);
    
    nd_mbase_voltage_ac(mb) = nd_f2u(Rn8209Adj_K.u * temp)/10;
    if (nd_mbase_voltage_ac(mb) > MAX_VOLTAGE)
    {
        nd_mbase_voltage_ac(mb) = UN_VOLTAGE;
    }
    if (nd_mbase_voltage_ac(mb) < MIN_VOLTAGE)
    {
        nd_mbase_voltage_ac(mb) = 0;
    }
    
    //读计量芯片电流
    temp = 0;
    rn8209_read(instance, ND_RN8209_IARMS, &temp, 3);
    nd_mbase_current_l(mb) = nd_f2i(Rn8209Adj_K.il * temp)/10;
    
    //视在功率
    nd_mbase_apparent_power(mb) = nd_mbase_current_l(mb) * nd_mbase_voltage_ac(mb)/1000;
    
    //读计量芯片功率
    temp = 0;
    rn8209_read(instance, ND_RN8209_POWERPA, &temp, 4);
    nd_mbase_active_power(mb) = nd_f2i(Rn8209Adj_K.p * temp);
    
    if (nd_mbase_no_filt(mb) != 0xAA)   //0xAA关闭启动一下过滤功能，用于调试工频
    {
        if (abs(nd_mbase_current_l(mb)) < nd_mbase_curt_33(mb))
        {
            nd_mbase_current_l(mb) = 0;
            nd_mbase_active_power(mb) = 0;
            nd_mbase_apparent_power(mb) = 0;
        }
        
        if (abs(nd_mbase_active_power(mb)) < nd_mbase_power_33(mb))
        {
            nd_mbase_active_power(mb) = 0;
        }
    }

    active = nd_mbase_active_power(mb);
    abs_active = abs(active);
    if (abs_active > nd_mbase_apparent_power(mb)) //有功大于视在时   视在等于有功 为何有功会大于视在？
    {
        nd_mbase_apparent_power(mb) = abs_active;
    }

    if (nd_mbase_avg_cal_start_flag(mb) < 60)  //前60s 赋值当前瞬时值
    {
        nd_mbase_avg_cal_start_flag(mb)++;
        nd_mbase_active_avg_power(mb) = active;
    } 

    if (avg_activepower_cnt < 60)
    {
        avg_activepower_sum += active;
        avg_activepower_cnt++;
    }
    else
    {
        nd_mbase_active_avg_power(mb) = avg_activepower_sum/avg_activepower_cnt;
        avg_activepower_cnt = 0;
        avg_activepower_sum = 0;
    }

    
    if (nd_mbase_apparent_power(mb) < abs_active)    //视在功率小于有功功率，视在=有功
    {
       nd_mbase_apparent_power(mb) = abs_active;
    }

    nd_mbase_power_dir(mb) = active < 0 ? 1 : 0;
    
    over_Imax = abs(nd_mbase_current_l(mb)) > 70000 ? 0x55 : 0;
    
    //读计量芯片频率 
    temp = 0;
    rn8209_read(instance, ND_RN8209_UFREQ, &temp, 2);
    nd_mbase_frequency(mb) = nd_f2u((44744312.5f/temp)*Fr_K);
    
    //读计量芯片零线电流
    temp = 0;
    rn8209_read(instance, ND_RN8209_IBRMS, &temp, 3);
    current_n = nd_f2i(Rn8209Adj_K.in * temp);
    //读计量芯片零线电流功率
    temp = 0;
    rn8209_read(instance, ND_RN8209_POWERPB, &temp, 4);
    if (temp < 0)
    {
        current_n = -current_n;
    }
    if (abs(current_n) < MIN_CURRENT)
    {
        current_n = 0;
    }
    nd_mbase_current_n(mb) = current_n;
    //計算功率因數
    if ((nd_mbase_voltage_ac(mb) != 0) && (nd_mbase_current_l(mb) != 0))
    {
        u = (float)nd_mbase_voltage_ac(mb)/10;
        i = (float)nd_mbase_current_l(mb)/1000;
        pa = (float)active/10;
        pf = pa / (u*i);
        if (nd_f_gt(pf, 1.0f)) pf = 1;
        if (nd_f_lt(pf, -1.0f)) pf = -1;
        nd_mbase_power_factor(mb) = nd_f2i(pf * 1000);
    }
    else
    {
        nd_mbase_power_factor(mb) = 1000;
    }
    
    if (nd_mbase_power_dir(mb) == 1)
    {
        nd_mbase_current_l(mb) = -nd_mbase_current_l(mb);
    }
    
    /****************** 补偿功能 ******************/
    if ((nd_mbase_metertype(mb) & F_Compen_En) == F_Compen_En)
    {
        //heat_compensate(instance, pipeline);    //自热补偿
        uint32_t voltage = nd_mbase_voltage_ac(mb);
        if ((voltage < 19900) || (voltage > 23900))
        {
            voltage_compensate(instance, pipeline, compensate_start);
        }
        else
        {
            voltage_compensate(instance, pipeline, compensate_end);
        }
    }
    
    /****************** 温度采样 ******************/
    temp = 0;
    if (nd_metering_input_read(stategrid_metering_input_port(instance),
                               ND_METERING_INPUT_TEMPERATURE, &temp))
    {
        nd_mbase_temperature(mb) = temp/100;
    }
    
    /****************** 电池采样 ******************/
    temp = 0;
    if (nd_metering_input_read(stategrid_metering_input_port(instance),
                               ND_METERING_INPUT_BATTERY, &temp))
    {
        nd_mbase_voltage_battery(mb) = temp/100;
        if (temp < 26000)
        {
            nd_mbase_voltage_battery(mb) = 0;
        }
    }    

}


void Electrical_measurement_poweron(void *instance, void *pipeline)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *mb = nd_mb_mbase(instance);

    unsigned long addr=0;
    
    nd_mbase_voltage_ac(mb) = 0;
    nd_mbase_current_l(mb) = 0;
    nd_mbase_active_power(mb) = 0;
    nd_mbase_current_n(mb) = 0;
    nd_mbase_frequency(mb) = 0;
    nd_mbase_power_factor(mb) = 1000;
    
    nd_mbase_p_pluse(mb) = 0;
    nd_mbase_n_pluse(mb) = 0;
    
    
    addr = ((DEV_EEPROM << 24) + (mbase_block_parameter_1 << 16) + ADJ_K);
    nd_get_index_port(port, addr, (uint8_t*)&Rn8209Adj_K.u, 16);

    rn8209_target_power(instance, 1);
    
    nd_mbase_meter_start_cnt(mb) = 3;
    
    /********* 自热 *********/
    adj_std_source.countstart = 0;
    adj_std_source.countend = 0;
    adj_std_source.lock = 0;
    
    /********* 电压补偿 *********/
    memset((uint8_t*)&emu_voltage_adj.un80_offset, 0x00, 8);
    
    avg_activepower_cnt = 0;
    avg_activepower_sum = 0;
    nd_mbase_active_avg_power(mb) = 0;
    nd_mbase_avg_cal_start_flag(mb) = 0;
    
    /********* 各类门限 *********/
    nd_mbase_volt_60(mb) = (AS_Un * 60u) / 100u;   //60%电压
    nd_mbase_volt_78(mb) = (AS_Un * 78u) / 100u;   //78%电压
    nd_mbase_volt_120(mb) = (AS_Un * 120u) / 100u;  //120%电压
    
    nd_mbase_curt_33(mb) = nd_f2u(AS_Ib*0.0033);  //0.3%电流
    nd_mbase_power_33(mb) = nd_f2u(AS_P*0.0033);  //启动功率0.33%*P
}



