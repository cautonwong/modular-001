
#include <string.h>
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
#define avg_activepower_cnt (stategrid_board_root()->app.avg_activepower_cnt)
#define avg_activepower_sum (stategrid_board_root()->app.avg_activepower_sum)
#define adj_std_source (stategrid_board_root()->app.adj_std)
#define emu_voltage_adj (stategrid_board_root()->app.emu_voltage_adj)
#define adj_poffset (stategrid_board_root()->app.adj_poffset)

#define	lock_voltage_compensate	0xa5
#define	compensate_end			0x00
#define	compensate_start		0x01

#define EE_BASE ((uint32_t)(DEV_EEPROM << 24) + (uint32_t)(mbase_block_parameter_1 << 16))
#define EE_DESC(id, len, off, mode) \
    ((uint32_t)(id) | ((uint32_t)(len) << 12) | ((uint32_t)(off) << 18) \
     | ((uint32_t)(mode) << 23))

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
    return (int32_t)v.u <= 0;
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
        return (int16_t)(int32_t)(err * 32768);
    }
    return (int16_t)(int32_t)(65535 + err * 32768);
}

static float nd_rel_err(uint32_t calc, uint32_t corr);
static __attribute__((noinline)) float nd_rel_err(uint32_t calc, uint32_t corr)
{
    float cf = (float)corr;

    return ((float)calc - cf) / cf;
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
    for (int i = 0; i < 4; i++) {
        y = 0.5f * (y + x / y);
    }
    return y;
}

static float nd_asinf(float x)
{
    static const float c[] = {
        0.16666667f, 0.075f, 0.044642857f, 0.030381944f,
        0.022372159f, 0.017352764f, 0.013964844f, 0.0115518f,
    };
    union { float f; uint32_t u; } v;
    int neg;
    float ax;
    int swap;
    float y;
    float y2;
    float p;

    v.f = x;
    neg = (v.u & 0x80000000u) != 0u;
    ax = neg ? -x : x;
    v.f = ax;
    swap = v.u > 0x3f000000u;
    y = swap ? nd_sqrtf_pos((1.0f - ax) * 0.5f) : ax;
    y2 = y * y;
    p = c[7];
    if (v.u >= 0x3f800000u) {
        return neg ? -1.5707963f : 1.5707963f;
    }
    for (int i = 6; i >= 0; i--) {
        p = p * y2 + c[i];
    }
    p = y + (y * y2) * p;
    if (swap) {
        p = 1.5707963f - 2.0f * p;
    }
    return neg ? -p : p;
}

static __attribute__((noinline)) float nd_phase_angle(float err)
{
    return nd_asinf(-err/1.732f)*100.0f*57.29578f;
}

static uint8_t adj_phase_offset(float err, int signed_rule);
static __attribute__((noinline)) uint8_t adj_phase_offset(float err, int signed_rule)
{
    int16_t ph;

    err = nd_phase_angle(err);
    if (signed_rule) {
        ph = nd_f_le0(err) ? (int16_t)(int32_t)(err) : (int16_t)(int32_t)(512 + err);
        return (uint8_t)((ph / 2) & 0xFF);
    }
    if (nd_f_ge0(err)) {
        return (uint8_t)(nd_f2u(err) >> 1);
    }
    return (uint8_t)(nd_f2u(512 + err) >> 1);
}

static nd_rn8209_t *rn8209_dev(void *instance)
{
    return board_rn8209(stategrid_context_board(instance));
}

static __attribute__((noinline)) int32_t rn8209_read_val(nd_rn8209_t *dev,
                                                         uint8_t reg,
                                                         uint8_t len)
{
    int32_t value = 0;
    nd_rn8209_read(dev, reg, &value, len);
    return value;
}

static __attribute__((noinline)) void rn8209_write_heat_cmp(nd_rn8209_t *dev, const void *data)
{
    static const uint8_t seq[4] = { 0x02, 0xBA, 0x7F, 0x5C };

    for (uint8_t i = 0; i < 4; i++) {
        nd_rn8209_command(dev, seq[i]);
    }
    nd_rn8209_write_raw(dev, ND_RN8209_HEAT_CMP, data, 2);
}

static __attribute__((noinline)) void ee_rmw(void *port, uint8_t *buf,
                                             uint32_t desc, uint16_t val)
{
    uint32_t addr = EE_BASE + (desc & 0xFFFu);
    uint8_t len = (uint8_t)((desc >> 12) & 0x3Fu);
    uint8_t off = (uint8_t)((desc >> 18) & 0x1Fu);
    uint8_t mode = (uint8_t)(desc >> 23);

    nd_get_index_port(port, addr, buf, len);
    if (mode != 0u) {
        buf[off] = (uint8_t)val;
        if (mode > 1u) {
            buf[off + 1] = (uint8_t)(val >> 8);
        }
    }
    nd_set_index_port(port, addr, buf, len);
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

static __attribute__((noinline)) uint32_t rn8209_read24(nd_rn8209_t *dev, uint8_t reg, uint8_t *valid)
{
    uint32_t value = 0;

    nd_rn8209_read(dev, reg, &value, 3);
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

static __attribute__((noinline)) void delay_10x(uint16_t us)
{
    for (uint8_t j = 0; j < 10; j++) {
        mcu_delay_us(us);
        mcu_clear_watchdog();
    }
}

static __attribute__((noinline)) void store_adj_k(void *port)
{
    nd_set_index_port(port, EE_BASE + ADJ_K, (uint8_t *)&Rn8209Adj_K.u, 16);
}

static void eeprom_store_gain(void *port, int16_t Pgain, uint8_t *adj_buf)
{
    uint32_t addr = EE_BASE + ADJ_Pgain0;

    nd_get_index_port(port, addr, adj_buf, 8);
    adj_buf[0] = (uint8_t)Pgain;
    adj_buf[1] = (uint8_t)((uint16_t)Pgain >> 8);
    nd_set_index_port(port, addr, adj_buf, 8);
    store_adj_k(port);
}

static float adj_apply_gain(void *instance, void *port, float err, uint8_t *adj_buf)
{
    int16_t Pgain;

    err = -err / (1 + err);
    Pgain = nd_pgain_from_err(err);
    eeprom_store_gain(port, Pgain, adj_buf);
    nd_rn8209_write(rn8209_dev(instance), ND_RN8209_GPQA, &Pgain, 2);
    return err;
}

static float adj_gain_calibrate(void *instance, uint32_t su, uint32_t si,
                                const uint32_t raw[3], int float_calc,
                                uint8_t *adj_buf)
{
    uint32_t corr = nd_f2u(((float)su*(float)si/100000)/Rn8209Adj_K.p);
    uint32_t calc = float_calc
        ? nd_f2u(((float)raw[0]*(float)raw[1])/32768)
        : (uint32_t)(((uint64_t)raw[0]*raw[1])/32768u);

    Rn8209Adj_K.u = (float)su/raw[0];
    Rn8209Adj_K.il = (float)si/raw[1];
    return adj_apply_gain(instance, instance, nd_rel_err(calc, corr), adj_buf);
}

static int rn8209_apply_adjustment(nd_rn8209_t *dev, void *instance,
                                   const struct Rn8209AdjSet_t *set)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    uint16_t emucon2 = 0;
    uint32_t data = 0;

    static const struct {
        uint8_t reg;
        uint8_t len;
        uint8_t off;
    } writes[4] = {
        { ND_RN8209_GPQA, 2, offsetof(struct Rn8209AdjSet_t, Gpq) },
        { ND_RN8209_PHSA, 1, offsetof(struct Rn8209AdjSet_t, Phs) },
        { ND_RN8209_APOSA, 2, offsetof(struct Rn8209AdjSet_t, Apos) },
        { ND_RN8209_IARMSOS, 2, offsetof(struct Rn8209AdjSet_t, Irmsos) },
    };

    nd_rn8209_command(dev, ND_RN8209_CMD_WR_EN);
    /* The old adjustment sequence waited an extra 10 ms before the first
     * write; the chip needs the write-enable command to settle. */
    nd_rn8209_delay_us(dev, 10000);
    for (uint8_t i = 0; i < 4; i++) {
        if (nd_rn8209_write(dev, writes[i].reg,
                            (const uint8_t *)set + writes[i].off,
                            writes[i].len) != 0) {
            return -1;
        }
    }
    if (nd_rn8209_read(dev, ND_RN8209_EMUCON2, &emucon2, 2) != 0) {
        return -1;
    }
    emucon2 = (uint16_t)((emucon2 & (uint16_t)~0x0100u)
                         | (set->Phs & 0x0100u));
    if (nd_rn8209_write(dev, ND_RN8209_EMUCON2, &emucon2, 2) != 0) {
        return -1;
    }

    if ((nd_meter_status_metertype(instance) & F_Compen_En) == F_Compen_En) {
        nd_get_index_port(port, EE_BASE + Heat_Cmp_Value, (uint8_t *)&data, 2);
        {
            uint32_t delta = (uint16_t)data - 0x3E40u;
            if ((delta > 0x0808u) || ((delta & 0xFFu) != (delta >> 8))) {
                data = 0x4244;
            }
        }
        rn8209_write_heat_cmp(dev, &data);
    }

    nd_rn8209_command(dev, ND_RN8209_CMD_WR_DIS);
    return 0;
}

static uint16_t nd_or_default(uint16_t v, uint16_t def)
{
    return (uint16_t)(v - 1u) >= 0xFFFEu ? def : v;
}

static __attribute__((noinline)) uint16_t rn8209_read_adj_other(void *port, uint16_t *pstart)
{
    uint16_t raw[2];

    nd_get_index_port(port, EE_BASE + ADJ_Other, (uint8_t *)raw, 4);
    if (pstart != NULL) {
        *pstart = nd_or_default(raw[0], Pstart_default);
    }
    return nd_or_default(raw[1], Hfconst_default);
}

static __attribute__((noinline)) void rn8209_read_adj_set(void *port, struct Rn8209AdjSet_t *set)
{
    nd_get_index_port(port, EE_BASE + ADJ_Pgain0, (uint8_t *)set, sizeof(*set));
}

static int rn8209_chip_start(void *instance)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    nd_rn8209_control_param_t param;
    struct Rn8209AdjSet_t set;
    nd_rn8209_t *dev;

    param.hfconst = rn8209_read_adj_other(port, &param.pstart);
    param.gain = 0;
    dev = rn8209_dev(instance);

    if (nd_rn8209_control(dev, ND_RN8209_CONTROL_POWER_ON, &param) != 0) {
        nd_meter_status_emu_error_set(instance, 1);
        return -1;
    }

    rn8209_read_adj_set(port, &set);
    (void)rn8209_apply_adjustment(dev, instance, &set);
    nd_meter_status_emu_error_set(instance, 0);
    return 0;
}

int rn8209_target_power(void *instance, int power_on)
{
    if (!power_on) {
        return nd_rn8209_control(rn8209_dev(instance), ND_RN8209_CONTROL_POWER_OFF,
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

    return nd_rn8209_control(rn8209_dev(instance), ND_RN8209_CONTROL_CHECK, &param);
}

/*自热补偿函数*/
/* 电压影响量补偿 */
void voltage_compensate(void *instance, void *pipeline, uint8_t mode)
{
    (void)pipeline;
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint16_t tmp = 0;

    if (mode == compensate_start)    //开始
    {
        static const uint16_t th[4] = { 2520, 2410, 1970, 1750 };
        uint32_t voltage = nd_mbase_voltage_ac(nd_mb_mbase(instance));
        uint16_t value = 0;
        const uint16_t *adj = &emu_voltage_adj.un80_offset;
        nd_rn8209_t *dev;

        nd_get_index_port(port, EE_BASE + Un_Cmp_Value,
                          (uint8_t *)adj, 8);
        for (uint8_t i = 0; i < 4; i++) {
            if (voltage > th[i]) {
                tmp = adj[3 - i];
                break;
            }
        }
        dev = rn8209_dev(instance);
        nd_rn8209_read(dev, ND_RN8209_APOSA, &value, 2);

        if (tmp != value) {
            nd_rn8209_command(dev, ND_RN8209_CMD_WR_EN);
            nd_rn8209_write(dev, ND_RN8209_APOSA, &tmp, 2);
            adj_std_source.lock |= lock_voltage_compensate;
            nd_rn8209_command(dev, ND_RN8209_CMD_WR_DIS);
        }
    }
    else    //结束
    {
        if ((adj_std_source.lock & lock_voltage_compensate)
            == lock_voltage_compensate) {
            uint8_t buf[8];
            nd_rn8209_t *dev = rn8209_dev(instance);

            nd_rn8209_command(dev, ND_RN8209_CMD_WR_EN);
            nd_get_index_port(port, EE_BASE + ADJ_Pgain0, buf, 8);
            tmp = (uint16_t)(buf[2] | ((uint16_t)buf[3] << 8));
            nd_rn8209_write(dev, ND_RN8209_APOSA, &tmp, 2);
            adj_std_source.lock &= ~lock_voltage_compensate;
            nd_rn8209_command(dev, ND_RN8209_CMD_WR_DIS);
        }
    }
}

void emu_calibration_clear(void *instance)
{
    uint32_t zero = 0;
    nd_rn8209_t *dev = rn8209_dev(instance);

    Rn8209Adj_K.u = REAL_K_U_INIT;
    Rn8209Adj_K.il = REAL_K_I_INIT;
    Rn8209Adj_K.p = REAL_K_P_INIT;

    nd_rn8209_command(dev, ND_RN8209_CMD_WR_EN);
    nd_rn8209_write(dev, ND_RN8209_GPQA, &zero, 2);
    nd_rn8209_write(dev, ND_RN8209_PHSA, &zero, 1);
    nd_rn8209_command(dev, ND_RN8209_CMD_WR_DIS);
}

static __attribute__((noinline)) void get_uip(nd_rn8209_t *dev, uint32_t out[3])
{
    uint32_t P_value = 0;
    uint32_t TempUrms = 0, TempIrms = 0, TempPw = 0;

    for (uint8_t i = 0; i < 3; i++) {
        TempUrms += rn8209_read24(dev, ND_RN8209_URMS, NULL);
        TempIrms += rn8209_read24(dev, ND_RN8209_IARMS, NULL);

        nd_rn8209_read(dev, ND_RN8209_POWERPA, &P_value, 4);
        if (P_value >= 0x80000000) {
            P_value = ~P_value;
        }
        TempPw += P_value;

        delay_10x(50000);
    }
    out[0] = TempUrms / 3;
    out[1] = TempIrms / 3;
    out[2] = TempPw / 3;
}

/***************************** 0.5L 100%Ib 增益，相位修正 *********************************/
void meterchip_adj_self(void *instance , struct factor_adj_meter_t *adj_data)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    unsigned char Tofst, adj_buf[8];
    uint32_t raw[3];
    unsigned long CalcPw, Corretion_Pw, I2_value = 0;
    float err = 0;

    if (adj_data == 0) {
        return;
    }

    if (adj_data->adjflag & F_ALadj) {
        nd_rn8209_t *dev = rn8209_dev(instance);
        get_uip(dev, raw);

        if ((adj_data->Ua | adj_data->Ia | (unsigned long)adj_data->Pa) != 0) {
            nd_rn8209_command(dev, ND_RN8209_CMD_WR_EN);

            err = adj_gain_calibrate(instance, adj_data->Ua, adj_data->Ia,
                                     raw, 1, adj_buf);
            CalcPw = nd_f2u((float)raw[2] * (1 + err));
            Corretion_Pw = nd_f2u(((float)adj_data->Pa / 10) / Rn8209Adj_K.p);
            err = (float)(CalcPw - Corretion_Pw) / (Corretion_Pw);
            Tofst = adj_phase_offset(err, 0);
            nd_rn8209_write(dev, ND_RN8209_PHSA, &Tofst, 1);

            adj_buf[6] = Tofst;
            nd_set_index_port(port, EE_BASE + ADJ_Pgain0, adj_buf, 8);

            nd_rn8209_command(dev, ND_RN8209_CMD_WR_DIS);
        }
    }
    if (adj_data->adjflag & F_ANadj) {
        if (adj_data->Ian != 0) {
            nd_rn8209_t *dev = rn8209_dev(instance);
            I2_value = (unsigned long)rn8209_read_val(dev, ND_RN8209_IBRMS, 3);
            Rn8209Adj_K.in = (float)adj_data->Ian / 10 / I2_value;

            store_adj_k(port);
        }
    }
}

//取6次平均值
unsigned long Get_Aver(void *instance, unsigned char Reg_Addr)
{
    unsigned long Temp_B32 = 0, SPIOpData;
    unsigned char Cnt = 0;
    uint8_t valid;
    nd_rn8209_t *dev = rn8209_dev(instance);

    for (unsigned char i = 0; i < 6; i++) {
        SPIOpData = rn8209_read24(dev, Reg_Addr, &valid);
        if (valid) {
            Cnt++;
        }
        Temp_B32 += SPIOpData;

        delay_10x(5000);
    }
    if (Cnt == 0) {
        Cnt = 1;
    }
    return Temp_B32 / Cnt;
}

//电流A/B有效值偏置修正(220V,I=0,1.0)
unsigned char IxRMSOS_Adjust(void *instance, unsigned char CH)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    unsigned long SPIOpData;
    int valid_ch = (CH >= 1) && (CH <= 2);
    uint32_t s_index = EE_BASE + (valid_ch ? (ADJ_Pgain0 + CH - 1) : 0);
    unsigned char temp_buffer[8] = {0,};
    nd_rn8209_t *dev;

    nd_get_index_port(port, s_index, temp_buffer, 8);

    SPIOpData = Get_Aver(instance, (CH == 1) ? 0x22 : 0x23);

    SPIOpData = SPIOpData * SPIOpData;		//平方

    SPIOpData = ~SPIOpData + 1;
    SPIOpData = (SPIOpData & 0x00FFFF00);					//取中间4位

    temp_buffer[4] = (unsigned char)(SPIOpData >> 8);
    temp_buffer[5] = (unsigned char)(SPIOpData >> 16);

    nd_set_index_port(port, s_index, temp_buffer, 8);

    dev = rn8209_dev(instance);
    nd_rn8209_command(dev, ND_RN8209_CMD_WR_EN);
    if (valid_ch) {
        nd_rn8209_write(dev, (uint8_t)(ND_RN8209_IARMSOS + CH - 1),
                        &temp_buffer[4], 2);
    }
    nd_rn8209_command(dev, ND_RN8209_CMD_WR_DIS);
    return 0;
}

/************************************ 5%Ib 功率偏移修正 *******************************/
void Poffset_adj_oneself(void *instance)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct ADJ_POFFSET_T *po = &adj_poffset;
    struct Rn8209AdjK_t *k = &Rn8209Adj_K;

    int32_t Gpqa, Aposa;
    float temp2;
    uint8_t buffer[8];
    uint16_t tmp[4];

    if (po->flag != 0xA55AA55A) return;

    if (po->tick < 10) {
        po->tick++;
        po->power_avg += nd_mbase_active_power(nd_mb_mbase(instance));//获取功率
        if (po->tick == 10) {
            nd_rn8209_t *dev;
            if (po->power_avg < 0) po->power_avg = ~po->power_avg + 1;
            po->power_avg = po->power_avg / 10;//留1位小数
            po->ps = po->ps / 10; //留1位小数
            nd_get_index_port(port, EE_BASE + ADJ_Pgain0, buffer, 8);
            Gpqa = (int16_t)(uint16_t)(buffer[0] | ((uint16_t)buffer[1] << 8));   //取增益
            temp2 = (float)Gpqa / 32768;
            Aposa = (int32_t)((po->ps / k->p - po->power_avg / k->p) / (1 + temp2));

            if (Aposa < 0) {
                Aposa += 65535;
            }
            dev = rn8209_dev(instance);
            nd_rn8209_command(dev, ND_RN8209_CMD_WR_EN);
            nd_rn8209_write(dev, ND_RN8209_APOSA, &Aposa, 2);
            nd_rn8209_command(dev, ND_RN8209_CMD_WR_DIS);

            buffer[2] = (uint8_t)Aposa;
            buffer[3] = (uint8_t)((uint32_t)Aposa >> 8);
            nd_set_index_port(port, EE_BASE + ADJ_Pgain0, buffer, 8);

            //写电压影响量补偿
            {
                uint16_t aposa16 = (uint16_t)Aposa;
                tmp[0] = aposa16;
                tmp[1] = aposa16;
                tmp[2] = aposa16;
                tmp[3] = aposa16;
            }
            nd_set_index_port(port, EE_BASE + Un_Cmp_Value, (uint8_t *)tmp, 8);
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
    uint8_t addr = *p_rx;
    uint8_t lenth;
    int16_t temp[15];
    uint32_t data = 0;
    uint8_t slot;
    uint16_t table;
    int kind;

    *p_tx = addr;
    p_tx[1] = 0;
    p_tx[2] = 0;
    p_tx[3] = 0;
    p_tx[4] = 0;

    kind = meter_slot_decode(addr, &slot, &table);
    if (kind < 0) return false;
    if (kind > 0) {
        uint8_t len = (kind == 1) ? 30u : 8u;
        nd_get_index_port(port, EE_BASE + table, (uint8_t *)temp, len);
        p_tx[1] = (uint8_t)temp[slot];
        p_tx[2] = (uint8_t)((uint16_t)temp[slot] >> 8);
        return 2;
    }
    if (addr <= 0x17) {
        lenth = ((addr == 0x07) || (addr == 0x08)) ? 1 : 2;
        data = (uint32_t)rn8209_read_val(rn8209_dev(instance), addr, lenth);
        if (addr == 0x17) {
            data = data >> 8;
        }
        p_tx[1] = (uint8_t)data;
        if (lenth > 1) {
            p_tx[2] = (uint8_t)(data >> 8);
        }
        return lenth;
    }
    for (uint8_t i = 0; i < 9; i++) {
        if (addr == Mtable[i].address) {
            data = (uint32_t)rn8209_read_val(rn8209_dev(instance), addr,
                                             Mtable[i].len);
            memcpy(p_tx + 1, (uint8_t *)&data, Mtable[i].len);
            return Mtable[i].len;
        }
    }
    return false;
}

int rn8209c_set( void *instance, uint8_t *p_rx )
{
    static const uint8_t pgain_map[24] = {
        [0x05] = 0x40, [0x07] = 0x26, [0x0A] = 0x42,
        [0x0E] = 0x44, [0x17] = 0xA7,
    };
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t addr = p_rx[4];
    uint16_t data = (uint16_t)(p_rx[0] | ((uint16_t)p_rx[1] << 8));
    uint8_t lenth = ((addr == 0x07) || (addr == 0x08)) ? 1 : 2;
    int16_t temp[15];

    if (addr <= 0x17) {//00~17H,需要效验
        nd_rn8209_t *dev = rn8209_dev(instance);
        uint8_t map = pgain_map[addr];
        uint8_t off = 0, mode = 0;

        nd_rn8209_command(dev, ND_RN8209_CMD_WR_EN);
        if (addr == 0x17) {
            int16_t emucon = (int16_t)rn8209_read_val(dev, ND_RN8209_EMUCON2, 2);
            if (data == 0x01) {
                data = (uint16_t)(emucon | 0x0100);
            } else {
                data = (uint16_t)(emucon & 0xFEFF);
            }
        }
        nd_rn8209_write(dev, addr, (uint8_t *)&data, lenth);
        nd_rn8209_command(dev, ND_RN8209_CMD_WR_DIS);

        ee_rmw(port, (uint8_t *)temp,
               EE_DESC(ADJ_Pgain0, 8, map & 0x1Fu, (map >> 5) & 3u),
               (uint16_t)((map & 0x80u) ? (data >> 8) : data));
        if (addr == 0x0A) {
            ee_rmw(port, (uint8_t *)temp,
                   EE_DESC(Un_Cmp_Value, 8, 2, 2), data);
        }
        if ((uint8_t)(addr - 2u) <= 1u) {
            off = (addr == 0x03) ? 0u : 2u;
            mode = 2;
        }
        ee_rmw(port, (uint8_t *)temp,
               EE_DESC(ADJ_Other, 4, off, mode), data);
    }
    else if (addr >= 0x80) {
        uint8_t slot;
        uint16_t table;
        int kind = meter_slot_decode(addr, &slot, &table);
        if (kind <= 0) return false;
        uint8_t len = (kind == 1) ? 30u : 8u;
        ee_rmw(port, (uint8_t *)temp,
               EE_DESC(table, len, (uint8_t)(slot * 2), 2), data);
    }
    else if (addr == 0x51)   //自热补偿（硬件）
    {
        nd_rn8209_t *dev;
        nd_set_index_port(port, EE_BASE + Heat_Cmp_Value,
                          (uint8_t *)&data, 2);
        dev = rn8209_dev(instance);
        nd_rn8209_command(dev, ND_RN8209_CMD_WR_EN);
        rn8209_write_heat_cmp(dev, &data);
        nd_rn8209_command(dev, ND_RN8209_CMD_WR_DIS);
    }
    return true;
}

void meteric_para_clr(void *instance, uint8_t *p_rx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    static const uint8_t zero8[8] = {0};

    uint16_t pstart = Pstart_default, hfconst = Hfconst_default;
    uint16_t buf[2];
    float kp = 0;

    nd_set_index_port(port, EE_BASE + ADJ_Pgain0, (uint8_t *)zero8, 8);
    nd_set_index_port(port, EE_BASE + ADJ_Pgain1, (uint8_t *)zero8, 8);

    if (p_rx != 0) {
        hfconst = (uint16_t)load_le(p_rx + 3, 2);
        kp = 7500.7556f / ((float)hfconst * (float)IMP);
        pstart = nd_f2u(0.1375f / kp);
    }
    buf[0] = pstart;
    buf[1] = hfconst;

    nd_set_index_port(port, EE_BASE + ADJ_Other, (uint8_t *)buf, 4);

    Rn8209Adj_K.u = REAL_K_U_INIT;
    Rn8209Adj_K.il = REAL_K_I_INIT;
    Rn8209Adj_K.in = 0;
    Rn8209Adj_K.p = (p_rx == 0) ? REAL_K_P_INIT : kp;

    store_adj_k(port);

    if ((nd_mbase_metertype(nd_mb_mbase(instance)) & F_Compen_En) == F_Compen_En)    //开启补偿功能
    {
        nd_set_index_port(port, EE_BASE + Un_Cmp_Value, (uint8_t *)zero8, 8);
        nd_set_index_port(port, EE_BASE + Heat_Cmp_Value, (uint8_t *)zero8, 2);
    }
}


static uint8_t adj_run(void *instance, uint8_t *p_rx, uint8_t phase)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    uint32_t raw[3], std_u, std_i, std_p;
    uint8_t adj_buf[8];
    nd_rn8209_t *dev = rn8209_dev(instance);
    float err;

    get_uip(dev, raw);

    std_u = long_bcd_tohex(load_le(p_rx+2, 3) >> 4);
    std_i = long_bcd_tohex(load_le(p_rx+6, 2)) * 10;
    std_p = long_bcd_tohex(load_le(p_rx+9, 4) >> 4);

    if ((std_u == 0) || (std_i == 0) || (std_p == 0)) return 0;

    nd_rn8209_command(dev, ND_RN8209_CMD_WR_EN);

    if (!phase) {
        (void)adj_gain_calibrate(instance, std_u, std_i, raw, 0, adj_buf);
    } else {
        uint32_t CalcPw = nd_f2u(Rn8209Adj_K.p * raw[2] * 10);
        uint8_t Ph;

        err = nd_rel_err(CalcPw, std_p);//台体功率
        Ph = adj_phase_offset(err, 1);
        ee_rmw(port, adj_buf, EE_DESC(ADJ_Pgain0, 8, 6, 2), Ph);

        nd_rn8209_write(dev, ND_RN8209_PHSA, &Ph, 1);
    }

    nd_rn8209_command(dev, ND_RN8209_CMD_WR_DIS);

    return phase ? 0 : 1;
}

unsigned char ft_adj_meter(void *instance, uint8_t *p_rx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t code = p_rx[-1];
    uint8_t cmd = p_rx[0];

    if (code == 0x07) {
        if (load_le(p_rx, 3) == 0x02FC01) {
            meteric_para_clr(instance, p_rx);
            rn8209_target_power(instance, 1);
        }
        return 0;
    }
    if (code != 0x11) {
        return 0;
    }
    switch (cmd) {
    case 0x11:
        adj_run(instance, p_rx, 0);
        break;
    case 0x15:
        adj_run(instance, p_rx, 1);
        break;
    case 0x31:
        adj_poffset.tick = 0;
        adj_poffset.flag = 0xA55AA55A;
        adj_poffset.power_avg = (int32_t)load_le(p_rx+9, 4);
        adj_poffset.ps = long_bcd_tohex(adj_poffset.power_avg)/10;
        adj_poffset.power_avg = 0;
        break;
    case 0xC0:
        IxRMSOS_Adjust(instance, 1);
        IxRMSOS_Adjust(instance, 2);
        break;
    case 0x51: {
        uint32_t value = load_le(p_rx + 6, 4);
        uint32_t in = long_bcd_tohex(value);
        uint32_t i2 = (uint32_t)rn8209_read_val(rn8209_dev(instance),
                                                ND_RN8209_IBRMS, 3);
        Rn8209Adj_K.in = (float)in / i2;
        store_adj_k(port);
        break;
    }
    default:
        return 1;
    }
    return 0;
}

void Electrical_measurement(void *instance, void *pipeline)
{
    struct mbase_control_block_t *mb = nd_mb_mbase(instance);
    nd_rn8209_t *dev;
    int32_t temp = 0;
    float pf, pa, u, i;
    int32_t active;
    int32_t abs_active;
    int32_t current_n;
    int32_t current_l;
    uint32_t voltage;
    uint32_t apparent;
    uint8_t start_cnt;

    start_cnt = nd_mbase_meter_start_cnt(mb);
    if (start_cnt > 0) {
        nd_mbase_meter_start_cnt(mb) = --start_cnt;
    }
    if (start_cnt == 1) {
        start_emu_signal_pro();
    }

    dev = rn8209_dev(instance);
    temp = rn8209_read_val(dev, ND_RN8209_DEVICEID, 3);
    if (temp != 0x00820900) {
        nd_mbase_EmuErrS_status(mb) = EVENT_SET;
        return;
    }
    nd_mbase_EmuErrS_status(mb) = EVENT_RESET;

    //读计量芯片电压
    temp = rn8209_read_val(dev, ND_RN8209_URMS, 3);
    voltage = nd_f2u(Rn8209Adj_K.u * temp) / 10;
    if (voltage > MAX_VOLTAGE) {
        voltage = UN_VOLTAGE;
    }
    if (voltage < MIN_VOLTAGE) {
        voltage = 0;
    }
    nd_mbase_voltage_ac(mb) = voltage;

    //读计量芯片电流
    temp = rn8209_read_val(dev, ND_RN8209_IARMS, 3);
    current_l = (int32_t)(Rn8209Adj_K.il * temp) / 10;
    nd_mbase_current_l(mb) = current_l;

    //视在功率
    apparent = (uint32_t)current_l * voltage / 1000;
    nd_mbase_apparent_power(mb) = apparent;

    //读计量芯片功率
    temp = rn8209_read_val(dev, ND_RN8209_POWERPA, 4);
    active = (int32_t)(Rn8209Adj_K.p * temp);
    nd_mbase_active_power(mb) = active;

    if (nd_mbase_no_filt(mb) != 0xAA) {   //0xAA关闭启动一下过滤功能，用于调试工频
        if (abs(current_l) < nd_mbase_curt_33(mb)) {
            current_l = 0;
            active = 0;
            apparent = 0;
            nd_mbase_current_l(mb) = 0;
            nd_mbase_active_power(mb) = 0;
            nd_mbase_apparent_power(mb) = 0;
        }
        if (abs(active) < nd_mbase_power_33(mb)) {
            active = 0;
            nd_mbase_active_power(mb) = 0;
        }
    }

    abs_active = abs(active);
    if (abs_active > apparent) { //有功大于视在时   视在等于有功 为何有功会大于视在？
        apparent = (uint32_t)abs_active;
        nd_mbase_apparent_power(mb) = apparent;
    }

    if (nd_mbase_avg_cal_start_flag(mb) < 60) { //前60s 赋值当前瞬时值
        nd_mbase_avg_cal_start_flag(mb)++;
        nd_mbase_active_avg_power(mb) = active;
    }

    if (avg_activepower_cnt < 60) {
        avg_activepower_sum += active;
        avg_activepower_cnt++;
    } else {
        nd_mbase_active_avg_power(mb) = avg_activepower_sum / avg_activepower_cnt;
        avg_activepower_cnt = 0;
        avg_activepower_sum = 0;
    }

    nd_mbase_power_dir(mb) = active < 0 ? 1 : 0;

    over_Imax = abs(current_l) > 70000 ? 0x55 : 0;

    //读计量芯片频率
    temp = rn8209_read_val(dev, ND_RN8209_UFREQ, 2);
    nd_mbase_frequency(mb) = nd_f2u((44744312.5f / temp) * Fr_K);

    //读计量芯片零线电流
    temp = rn8209_read_val(dev, ND_RN8209_IBRMS, 3);
    current_n = (int32_t)(Rn8209Adj_K.in * temp);
    //读计量芯片零线电流功率
    temp = rn8209_read_val(dev, ND_RN8209_POWERPB, 4);
    if (temp < 0) {
        current_n = -current_n;
    }
    if (abs(current_n) < MIN_CURRENT) {
        current_n = 0;
    }
    nd_mbase_current_n(mb) = current_n;

    //計算功率因數
    if ((voltage != 0) && (current_l != 0)) {
        u = (float)voltage / 10;
        i = (float)current_l / 1000;
        pa = (float)active / 10;
        pf = pa / (u * i);
        if (nd_f_gt(pf, 1.0f)) pf = 1;
        if (nd_f_lt(pf, -1.0f)) pf = -1;
        nd_mbase_power_factor(mb) = (int32_t)(pf * 1000);
    } else {
        nd_mbase_power_factor(mb) = 1000;
    }

    if (active < 0) {
        current_l = -current_l;
        nd_mbase_current_l(mb) = current_l;
    }

    /****************** 补偿功能 ******************/
    if ((nd_mbase_metertype(mb) & F_Compen_En) == F_Compen_En) {
        if ((voltage < 19900) || (voltage > 23900)) {
            voltage_compensate(instance, pipeline, compensate_start);
        } else {
            voltage_compensate(instance, pipeline, compensate_end);
        }
    }

    /****************** 温度采样 ******************/
    if (nd_metering_input_read(stategrid_metering_input_port(instance),
                               ND_METERING_INPUT_TEMPERATURE, &temp)) {
        nd_mbase_temperature(mb) = temp / 100;
    }

    /****************** 电池采样 ******************/
    if (nd_metering_input_read(stategrid_metering_input_port(instance),
                               ND_METERING_INPUT_BATTERY, &temp)) {
        nd_mbase_voltage_battery(mb) = temp < 26000 ? 0u : (uint32_t)(temp / 100);
    }
}


void Electrical_measurement_poweron(void *instance, void *pipeline)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *mb = nd_mb_mbase(instance);

    (void)pipeline;
    nd_mbase_voltage_ac(mb) = 0;
    nd_mbase_current_l(mb) = 0;
    nd_mbase_active_power(mb) = 0;
    nd_mbase_current_n(mb) = 0;
    nd_mbase_frequency(mb) = 0;
    nd_mbase_power_factor(mb) = 1000;

    nd_mbase_p_pluse(mb) = 0;
    nd_mbase_n_pluse(mb) = 0;

    nd_get_index_port(port, EE_BASE + ADJ_K, (uint8_t *)&Rn8209Adj_K.u, 16);

    rn8209_target_power(instance, 1);

    nd_mbase_meter_start_cnt(mb) = 3;

    /********* 自热 *********/
    adj_std_source.countstart = 0;
    adj_std_source.countend = 0;
    adj_std_source.lock = 0;

    /********* 电压补偿 *********/
    emu_voltage_adj.un80_offset = 0;
    emu_voltage_adj.un90_offset = 0;
    emu_voltage_adj.un110_offset = 0;
    emu_voltage_adj.un115_offset = 0;

    avg_activepower_cnt = 0;
    avg_activepower_sum = 0;
    nd_mbase_active_avg_power(mb) = 0;
    nd_mbase_avg_cal_start_flag(mb) = 0;

    /********* 各类门限 *********/
    nd_mbase_volt_60(mb) = (AS_Un * 60u) / 100u;   //60%电压
    nd_mbase_volt_78(mb) = (AS_Un * 78u) / 100u;   //78%电压
    nd_mbase_volt_120(mb) = (AS_Un * 120u) / 100u;  //120%电压

    nd_mbase_curt_33(mb) = nd_f2u(AS_Ib * 0.0033);  //0.3%电流
    nd_mbase_power_33(mb) = nd_f2u(AS_P * 0.0033);  //启动功率0.33%*P
}



