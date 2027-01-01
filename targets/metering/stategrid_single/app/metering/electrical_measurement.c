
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
#include "domains/common/calendar.h"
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

#define EE_DESC(id, len, off, mode) \
    ((uint32_t)(id) | ((uint32_t)(len) << 12) | ((uint32_t)(off) << 18) \
     | ((uint32_t)(mode) << 23))

_Static_assert(offsetof(struct Rn8209AdjK_t, il) ==
                   offsetof(struct Rn8209AdjK_t, u) + sizeof(int32_t) &&
               offsetof(struct Rn8209AdjK_t, in) ==
                   offsetof(struct Rn8209AdjK_t, il) + sizeof(int32_t) &&
               offsetof(struct Rn8209AdjK_t, p) ==
                   offsetof(struct Rn8209AdjK_t, in) + sizeof(int32_t),
               "ADJ_K fields must stay contiguous");

/* Q24 fixed-point helpers replace the Cortex-M0 softfloat calls while the
 * EEPROM ADJ_K block keeps its IEEE-754 single layout. */
static int32_t nd_bits_to_q24(uint32_t u)
{
    int32_t exp = (int32_t)((u >> 23) & 0xFFu);
    uint32_t m = (u & 0x7FFFFFu) | 0x800000u;
    int32_t sh = exp - 126;
    uint32_t mag = exp >= 134 ? 0x7FFFFFFFu
        : sh >= 0 ? (m << sh) : (-sh >= 32 ? 0u : (m >> -sh));

    return (u & 0x80000000u) ? -(int32_t)mag : (int32_t)mag;
}

static uint32_t nd_q24_to_bits(int32_t value)
{
    uint32_t sign = value < 0 ? 0x80000000u : 0u;
    uint32_t sig = value < 0 ? 0u - (uint32_t)value : (uint32_t)value;
    int32_t exp = 126;

    if (sig == 0u) {
        return 0u;
    }
    while (sig >= 0x1000000u) {
        sig >>= 1;
        exp++;
    }
    while (sig < 0x800000u) {
        sig <<= 1;
        exp--;
    }
    return sign | ((uint32_t)exp << 23) | (sig & 0x7FFFFFu);
}

static __attribute__((noinline)) int32_t q24_mul(int32_t a, int32_t b)
{
    return (int32_t)(((int64_t)a * b) >> 24);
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

static int32_t nd_rel_err(uint32_t calc, uint32_t corr)
{
    if (corr == 0u) {
        return 0;
    }
    return (int32_t)nd_div_s64_u32(
        ((int64_t)calc - (int64_t)corr) * 65536, corr);
}

static int16_t nd_pgain_from_err(int32_t err_q16)
{
    int32_t half = err_q16 / 2;

    return (int16_t)(half - (half < 0));
}

static int32_t nd_phase_angle(int32_t err_q16)
{
    int32_t x = -(int32_t)(((int64_t)err_q16 * 37838) >> 16);
    uint32_t ax;
    int32_t x2;
    int32_t factor;
    int32_t xa;

    if (x > 65536) x = 65536;
    if (x < -65536) x = -65536;
    ax = x < 0 ? (uint32_t)(-x) : (uint32_t)x;
    if (ax == 65536u) {
        x2 = 65536;
    } else {
        x2 = (int32_t)((ax * ax) >> 16);
    }
    factor = 65536 + (int32_t)(((uint32_t)x2 * 10923u) >> 16);
    xa = x * 5729;
    return (int32_t)(((int64_t)xa * factor) >> 32);
}

static __attribute__((noinline)) uint8_t adj_phase_offset(int32_t err_q16,
                                                           int signed_rule)
{
    int32_t angle = nd_phase_angle(err_q16);
    int32_t v = angle <= 0 ? angle : 512 + angle;

    if (signed_rule) {
        return (uint8_t)((int16_t)v / 2);
    }
    if (angle >= 0) {
        return (uint8_t)(angle >> 1);
    }
    return (uint8_t)((512 + angle) >> 1);
}

#ifdef __arm__
static inline nd_rn8209_t *rn8209_dev_arm(void)
{
    return board_rn8209(stategrid_board_root());
}
static __attribute__((noinline)) int rn_cmd_arm(uint8_t cmd)
{
    return nd_rn8209_command(rn8209_dev_arm(), cmd);
}
static __attribute__((noinline)) int rn_wr_arm(uint8_t reg, const void *buf, uint8_t len)
{
    return nd_rn8209_write(rn8209_dev_arm(), reg, buf, len);
}
static __attribute__((noinline)) int rn_rd_arm(uint8_t reg, void *buf, uint8_t len)
{
    return nd_rn8209_read(rn8209_dev_arm(), reg, buf, len);
}
#define nd_rn8209_command(dev, cmd) ((void)(dev), rn_cmd_arm((cmd)))
#define nd_rn8209_write(dev, reg, buf, len) ((void)(dev), rn_wr_arm((reg), (buf), (len)))
#define nd_rn8209_read(dev, reg, buf, len) ((void)(dev), rn_rd_arm((reg), (buf), (len)))
static __attribute__((noinline)) int16_t ee_read_arm(uint16_t id, void *buf, uint16_t len)
{
    return sg_param1_io(NULL, id, buf, len, 0u);
}
static __attribute__((noinline)) int16_t ee_write_arm(uint16_t id, void *buf, uint16_t len)
{
    return sg_param1_io(NULL, id, buf, len, 1u);
}
#define rn8209_dev(inst) ((void)(inst), rn8209_dev_arm())
#define ee_read(port, id, buf, len) ((void)(port), ee_read_arm((id), (buf), (len)))
#define ee_write(port, id, buf, len) ((void)(port), ee_write_arm((id), (buf), (len)))
#else
static __attribute__((noinline)) nd_rn8209_t *rn8209_dev(void *instance)
{
    return board_rn8209(stategrid_context_board(instance));
}

static __attribute__((noinline)) int16_t ee_read(void *port, uint16_t id,
                                                  void *buf, uint16_t len)
{
    return sg_param1_io(port, id, buf, len, 0u);
}

static __attribute__((noinline)) int16_t ee_write(void *port, uint16_t id,
                                                   void *buf, uint16_t len)
{
    return sg_param1_io(port, id, buf, len, 1u);
}
#endif

static void rn8209_write_reg(nd_rn8209_t *dev, uint8_t reg, const void *buf,
                             uint8_t len)
{
    nd_rn8209_command(dev, ND_RN8209_CMD_WR_EN);
    (void)nd_rn8209_write(dev, reg, buf, len);
    nd_rn8209_command(dev, ND_RN8209_CMD_WR_DIS);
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
    uint16_t id = (uint16_t)(desc & 0xFFFu);
    uint8_t len = (uint8_t)((desc >> 12) & 0x3Fu);
    uint8_t off = (uint8_t)((desc >> 18) & 0x1Fu);
    uint8_t mode = (uint8_t)(desc >> 23);

    ee_read(port, id, buf, len);
    if (mode != 0u) {
        buf[off] = (uint8_t)val;
        if (mode > 1u) {
            buf[off + 1] = (uint8_t)(val >> 8);
        }
    }
    ee_write(port, id, buf, len);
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
    uint32_t raw[4];

    raw[0] = nd_q24_to_bits(Rn8209Adj_K.u);
    raw[1] = nd_q24_to_bits(Rn8209Adj_K.il);
    raw[2] = nd_q24_to_bits(Rn8209Adj_K.in);
    raw[3] = nd_q24_to_bits(Rn8209Adj_K.p);
    sg_param1_io(port, (uint16_t)(ADJ_K), (uint8_t *)raw, 16, 1);
}

static void load_adj_k(void *port)
{
    uint32_t raw[4];
    int32_t *k = &Rn8209Adj_K.u;

    ee_read(port, (uint16_t)(ADJ_K), raw, 16);
    for (uint8_t i = 0u; i < 4u; i++) {
        k[i] = nd_bits_to_q24(raw[i]);
    }
}

static void eeprom_store_gain(void *port, int16_t Pgain, uint8_t *adj_buf)
{
    ee_read(port, ADJ_Pgain0, adj_buf, 8);
    adj_buf[0] = (uint8_t)Pgain;
    adj_buf[1] = (uint8_t)((uint16_t)Pgain >> 8);
    ee_write(port, ADJ_Pgain0, adj_buf, 8);
    store_adj_k(port);
}

static void adj_update_in(void *instance, void *port, uint32_t target,
                          uint8_t div10)
{
    uint32_t i2 = (uint32_t)rn8209_read_val(rn8209_dev(instance),
                                            ND_RN8209_IBRMS, 3);
    int64_t num = (int64_t)target << 24;

    if (i2 != 0u && div10 != 0u) {
        num = nd_div_s64_u32(num, 10u);
    }
    Rn8209Adj_K.in = (i2 != 0u) ? (int32_t)nd_div_s64_u32(num, i2) : 0;
    store_adj_k(port);
}

static int32_t adj_apply_gain(void *instance, void *port, int32_t err_q16,
                              uint8_t *adj_buf)
{
    int16_t Pgain;
    int32_t denom = 65536 + err_q16;

    if (denom <= 0) {
        err_q16 = 0;
    } else {
        err_q16 = (int32_t)nd_div_s64_u32(-(int64_t)err_q16 * 65536,
                                           (uint32_t)denom);
    }
    Pgain = nd_pgain_from_err(err_q16);
    eeprom_store_gain(port, Pgain, adj_buf);
    nd_rn8209_write(rn8209_dev(instance), ND_RN8209_GPQA, &Pgain, 2);
    return err_q16;
}

static int32_t adj_gain_calibrate(void *instance, uint32_t su, uint32_t si,
                                  const uint32_t raw[3],
                                  uint8_t *adj_buf)
{
    uint32_t corr = 0;
    uint32_t calc;
    int32_t kp = Rn8209Adj_K.p;

    if (kp > 0) {
        uint64_t q = nd_div_u64_u32((uint64_t)su * si, 100000u);
        corr = (uint32_t)nd_div_u64_u32(q << 24, (uint32_t)kp);
    }
    calc = (uint32_t)(((uint64_t)raw[0] * raw[1]) / 32768u);
    Rn8209Adj_K.u = (raw[0] != 0u)
        ? (int32_t)nd_div_s64_u32((int64_t)su << 24, raw[0]) : 0;
    Rn8209Adj_K.il = (raw[1] != 0u)
        ? (int32_t)nd_div_s64_u32((int64_t)si << 24, raw[1]) : 0;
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
        ee_read(port, (uint16_t)(Heat_Cmp_Value), &data, 2);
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

    sg_param1_io(port, (uint16_t)(ADJ_Other), (uint8_t *)raw, 4, 0);
    if (pstart != NULL) {
        *pstart = nd_or_default(raw[0], Pstart_default);
    }
    return nd_or_default(raw[1], Hfconst_default);
}

static void rn8209_read_adj_set(void *port, struct Rn8209AdjSet_t *set)
{
    ee_read(port, (uint16_t)(ADJ_Pgain0), set, (uint16_t)sizeof(*set));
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
    nd_rn8209_t *dev = rn8209_dev(instance);
    uint16_t tmp = 0;

    if (mode == compensate_start) {
        static const uint16_t th[4] = { 2520, 2410, 1970, 1750 };
        uint32_t voltage = nd_mbase_voltage_ac(sg_mbase(instance));
        uint16_t value = 0;
        uint16_t *adj = &emu_voltage_adj.un80_offset;

        ee_read(port, (uint16_t)(Un_Cmp_Value), adj, 8);
        for (uint8_t i = 0; i < 4; i++) {
            if (voltage > th[i]) {
                tmp = adj[3 - i];
                break;
            }
        }
        nd_rn8209_read(dev, ND_RN8209_APOSA, &value, 2);
        if (tmp != value) {
            rn8209_write_reg(dev, ND_RN8209_APOSA, &tmp, 2);
            adj_std_source.lock |= lock_voltage_compensate;
        }
    } else if ((adj_std_source.lock & lock_voltage_compensate)
               == lock_voltage_compensate) {
        uint8_t buf[8];

        ee_read(port, (uint16_t)(ADJ_Pgain0), buf, 8);
        tmp = (uint16_t)(buf[2] | ((uint16_t)buf[3] << 8));
        rn8209_write_reg(dev, ND_RN8209_APOSA, &tmp, 2);
        adj_std_source.lock &= ~lock_voltage_compensate;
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
    uint8_t Tofst, adj_buf[8];
    uint32_t raw[3], CalcPw, Corretion_Pw;
    int32_t err;

    if (adj_data == NULL) return;
    if (adj_data->adjflag & F_ALadj) {
        nd_rn8209_t *dev = rn8209_dev(instance);
        get_uip(dev, raw);
        if ((adj_data->Ua | adj_data->Ia | (unsigned long)adj_data->Pa) != 0) {
            err = adj_gain_calibrate(instance, adj_data->Ua, adj_data->Ia,
                                     raw, adj_buf);
            CalcPw = (uint32_t)(((int64_t)raw[2] * (65536 + err)) >> 16);
            Corretion_Pw = 0;
            if (Rn8209Adj_K.p > 0) {
                int64_t q = nd_div_s64_u32((int64_t)adj_data->Pa << 24, 10u);
                Corretion_Pw = (uint32_t)nd_div_s64_u32(q, (uint32_t)Rn8209Adj_K.p);
            }
            Tofst = adj_phase_offset(nd_rel_err(CalcPw, Corretion_Pw), 0);
            rn8209_write_reg(dev, ND_RN8209_PHSA, &Tofst, 1);
            adj_buf[6] = Tofst;
            ee_write(port, (uint16_t)(ADJ_Pgain0), adj_buf, 8);
        }
    }
    if ((adj_data->adjflag & F_ANadj) && adj_data->Ian != 0) {
        adj_update_in(instance, port, (uint32_t)adj_data->Ian, 1u);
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
    unsigned long v;
    int valid_ch = (CH >= 1) && (CH <= 2);
    uint16_t s_index = (uint16_t)(valid_ch ? (ADJ_Pgain0 + CH - 1) : 0);
    uint32_t temp_words[2];
    uint8_t *temp_buffer = (uint8_t *)temp_words;
    nd_rn8209_t *dev;

    temp_words[0] = 0u;
    temp_words[1] = 0u;
    ee_read(port, s_index, temp_buffer, 8);
    v = Get_Aver(instance, (CH == 1) ? 0x22 : 0x23);
    v = ~(v * v) + 1;
    v &= 0x00FFFF00;
    temp_buffer[4] = (uint8_t)(v >> 8);
    temp_buffer[5] = (uint8_t)(v >> 16);
    ee_write(port, s_index, temp_buffer, 8);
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
    uint8_t buffer[8];
    uint32_t tmp[2];

    if (po->flag != 0xA55AA55A || po->tick >= 10) return;
    po->tick++;
    po->power_avg += nd_mbase_active_power(sg_mbase(instance));
    if (po->tick != 10) return;
    if (po->power_avg < 0) po->power_avg = ~po->power_avg + 1;
    po->power_avg /= 10;
    po->ps /= 10;
    ee_read(port, (uint16_t)(ADJ_Pgain0), buffer, 8);
    Gpqa = (int16_t)(uint16_t)(buffer[0] | ((uint16_t)buffer[1] << 8));
    Aposa = 0;
    if (k->p != 0 && (32768 + Gpqa) != 0) {
        int64_t d = nd_div_s64_u32(((int64_t)po->ps - po->power_avg) << 24,
                                   (uint32_t)k->p);
        Aposa = (int32_t)nd_div_s64_u32(d * 32768, (uint32_t)(32768 + Gpqa));
    }
    if (Aposa < 0) Aposa += 65535;
    rn8209_write_reg(rn8209_dev(instance), ND_RN8209_APOSA, &Aposa, 2);
    buffer[2] = (uint8_t)Aposa;
    buffer[3] = (uint8_t)((uint32_t)Aposa >> 8);
    ee_write(port, (uint16_t)(ADJ_Pgain0), buffer, 8);
    tmp[0] = (uint32_t)(uint16_t)Aposa * 0x00010001u;
    tmp[1] = tmp[0];
    ee_write(port, (uint16_t)(Un_Cmp_Value), tmp, 8);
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


static uint8_t rn8209_reg_len(uint8_t addr)
{
    if (addr <= 0x17u) {
        return ((uint8_t)(addr - 7u) <= 1u) ? 1u : 2u;
    }
    for (uint8_t i = 0u; i < 9u; i++) {
        if (addr == Mtable[i].address) {
            return Mtable[i].len;
        }
    }
    return 0u;
}

uint8_t rn8209c_get( void *instance, uint8_t *p_rx, uint8_t* p_tx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t addr = *p_rx;
    uint8_t buf[30];
    uint32_t data;
    uint8_t lenth;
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
        ee_read(port, table, buf, len);
        p_tx[1] = buf[slot * 2u];
        p_tx[2] = buf[slot * 2u + 1u];
        return 2;
    }
    lenth = rn8209_reg_len(addr);
    if (lenth == 0u) return false;
    data = (uint32_t)rn8209_read_val(rn8209_dev(instance), addr, lenth);
    if (addr == 0x17u) {
        data >>= 8;
    }
    p_tx[1] = (uint8_t)data;
    p_tx[2] = (uint8_t)(data >> 8);
    p_tx[3] = (uint8_t)(data >> 16);
    p_tx[4] = (uint8_t)(data >> 24);
    return lenth;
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
    uint8_t buf[30];

    if (addr <= 0x17u) {//00~17H,需要效验
        nd_rn8209_t *dev = rn8209_dev(instance);
        uint8_t map = pgain_map[addr];
        uint8_t lenth = ((uint8_t)(addr - 7u) <= 1u) ? 1u : 2u;
        uint8_t off = 0, mode = 0;
        uint32_t desc;

        if (addr == 0x17u) {
            int16_t emucon = (int16_t)rn8209_read_val(dev, ND_RN8209_EMUCON2, 2);
            data = (data == 0x01) ? (uint16_t)(emucon | 0x0100)
                                  : (uint16_t)(emucon & 0xFEFF);
        }
        rn8209_write_reg(dev, addr, &data, lenth);

        desc = EE_DESC(ADJ_Pgain0, 8, 0, 0)
             | ((uint32_t)(map & 0x7Fu) << 18);
        ee_rmw(port, buf, desc,
               (uint16_t)((map & 0x80u) ? (data >> 8) : data));
        if (addr == 0x0Au) {
            ee_rmw(port, buf, EE_DESC(Un_Cmp_Value, 8, 2, 2), data);
        }
        if ((uint8_t)(addr - 2u) <= 1u) {
            off = (addr == 0x03u) ? 0u : 2u;
            mode = 2u;
        }
        ee_rmw(port, buf, EE_DESC(ADJ_Other, 4, off, mode), data);
        return true;
    }
    if (addr >= 0x80u) {
        uint8_t slot;
        uint16_t table;
        int kind = meter_slot_decode(addr, &slot, &table);
        if (kind <= 0) return false;
        uint8_t len = (kind == 1) ? 30u : 8u;
        ee_rmw(port, buf,
               EE_DESC(table, len, (uint8_t)(slot * 2u), 2), data);
        return true;
    }
    if (addr == 0x51u)   //自热补偿（硬件）
    {
        nd_rn8209_t *dev;
        ee_write(port, (uint16_t)(Heat_Cmp_Value), &data, 2);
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
    static const uint8_t zero8[8] = { 0 };
    uint16_t pstart = Pstart_default, hfconst = Hfconst_default;
    uint16_t buf[2];
    int32_t kp = REAL_K_P_INIT;

    for (uint8_t i = 0u; i < 2u; i++) {
        ee_write(port, (uint16_t)(ADJ_Pgain0 + i), (uint8_t *)zero8, 8);
    }
    if (p_rx != NULL) {
        hfconst = (uint16_t)load_le(p_rx + 3, 2);
        if (hfconst != 0) {
            kp = (int32_t)(62920898u / hfconst);
            pstart = (uint16_t)((uint32_t)hfconst * 275u / 7501u);
        }
    }
    buf[0] = pstart;
    buf[1] = hfconst;
    ee_write(port, (uint16_t)(ADJ_Other), buf, 4);
    Rn8209Adj_K.u = REAL_K_U_INIT;
    Rn8209Adj_K.il = REAL_K_I_INIT;
    Rn8209Adj_K.in = 0;
    Rn8209Adj_K.p = (p_rx == NULL) ? REAL_K_P_INIT : kp;
    store_adj_k(port);
    if ((nd_mbase_metertype(sg_mbase(instance)) & F_Compen_En) == F_Compen_En) {
        ee_write(port, (uint16_t)(Un_Cmp_Value), (uint8_t *)zero8, 8);
        ee_write(port, (uint16_t)(Heat_Cmp_Value), (uint8_t *)zero8, 2);
    }
}

static uint8_t adj_run(void *instance, uint8_t *p_rx, uint8_t phase)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);

    uint32_t raw[3], std_u, std_i, std_p;
    uint8_t adj_buf[8];
    nd_rn8209_t *dev = rn8209_dev(instance);
    int32_t err;

    get_uip(dev, raw);

    std_u = long_bcd_tohex(load_le(p_rx+2, 3) >> 4);
    std_i = long_bcd_tohex(load_le(p_rx+6, 2)) * 10;
    std_p = long_bcd_tohex(load_le(p_rx+9, 4) >> 4);

    if ((std_u == 0) || (std_i == 0) || (std_p == 0)) return 0;

    nd_rn8209_command(dev, ND_RN8209_CMD_WR_EN);

    if (!phase) {
        (void)adj_gain_calibrate(instance, std_u, std_i, raw, adj_buf);
    } else {
        uint32_t CalcPw = (uint32_t)q24_mul(Rn8209Adj_K.p, (int32_t)raw[2]) * 10u;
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

    if (code == 0x07) {
        if (load_le(p_rx, 3) == 0x02FC01) {
            meteric_para_clr(instance, p_rx);
            rn8209_target_power(instance, 1);
        }
        return 0;
    }
    if (code != 0x11) return 0;
    switch (p_rx[0]) {
    case 0x11:
        adj_run(instance, p_rx, 0);
        break;
    case 0x15:
        adj_run(instance, p_rx, 1);
        break;
    case 0x31:
        adj_poffset.tick = 0;
        adj_poffset.flag = 0xA55AA55A;
        adj_poffset.power_avg = (int32_t)load_le(p_rx + 9, 4);
        adj_poffset.ps = long_bcd_tohex(adj_poffset.power_avg) / 10;
        adj_poffset.power_avg = 0;
        break;
    case 0xC0:
        IxRMSOS_Adjust(instance, 1);
        IxRMSOS_Adjust(instance, 2);
        break;
    case 0x51: {
        uint32_t in = long_bcd_tohex(load_le(p_rx + 6, 4));
        adj_update_in(instance, port, in, 0u);
        break;
    }
    default:
        return 1;
    }
    return 0;
}

__attribute__((noinline))
void Electrical_measurement(void *instance, void *pipeline)
{
    struct mbase_control_block_t *mb = sg_mbase(instance);
    nd_rn8209_t *dev;
    int32_t temp;
    int32_t active;
    int32_t abs_active;
    int32_t current_n;
    int32_t current_l;
    int32_t cur_abs;
    int32_t input_value;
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
    voltage = (uint32_t)q24_mul(Rn8209Adj_K.u, temp) / 10u;
    if (voltage > MAX_VOLTAGE) {
        voltage = UN_VOLTAGE;
    }
    if (voltage < MIN_VOLTAGE) {
        voltage = 0;
    }
    nd_mbase_voltage_ac(mb) = voltage;

    //读计量芯片电流
    temp = rn8209_read_val(dev, ND_RN8209_IARMS, 3);
    current_l = q24_mul(Rn8209Adj_K.il, temp) / 10;

    //视在功率
    apparent = (uint32_t)current_l * voltage / 1000;

    //读计量芯片功率
    temp = rn8209_read_val(dev, ND_RN8209_POWERPA, 4);
    active = q24_mul(Rn8209Adj_K.p, temp);

    cur_abs = abs(current_l);
    abs_active = abs(active);
    if (nd_mbase_no_filt(mb) != 0xAA) {   //0xAA关闭启动一下过滤功能，用于调试工频
        if (cur_abs < nd_mbase_curt_33(mb)) {
            current_l = 0;
            cur_abs = 0;
            active = 0;
            abs_active = 0;
            apparent = 0;
        }
        if (abs_active < nd_mbase_power_33(mb)) {
            active = 0;
            abs_active = 0;
        }
    }

    if (abs_active > apparent) { //有功大于视在时   视在等于有功 为何有功会大于视在？
        apparent = (uint32_t)abs_active;
    }
    nd_mbase_active_power(mb) = active;
    nd_mbase_apparent_power(mb) = apparent;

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

    over_Imax = cur_abs > 70000 ? 0x55 : 0;

    //读计量芯片频率
    temp = rn8209_read_val(dev, ND_RN8209_UFREQ, 2);
    nd_mbase_frequency(mb) = (temp > 0)
        ? (75000000u / (uint32_t)temp) : 0xFFFFFFFFu;

    //读计量芯片零线电流
    temp = rn8209_read_val(dev, ND_RN8209_IBRMS, 3);
    current_n = q24_mul(Rn8209Adj_K.in, temp);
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
        uint32_t a_abs = active < 0 ? 0u - (uint32_t)active : (uint32_t)active;
        int64_t r = nd_div_s64_u32((int64_t)a_abs * 1000000, voltage);
        r = nd_div_s64_u32(r, (uint32_t)cur_abs);
        if (r > 1000) r = 1000;
        nd_mbase_power_factor(mb) = (int32_t)(
            (active < 0) != (current_l < 0) ? -r : r);
    } else {
        nd_mbase_power_factor(mb) = 1000;
    }

    nd_mbase_current_l(mb) = (active < 0) ? -current_l : current_l;

    /****************** 补偿功能 ******************/
    if ((nd_mbase_metertype(mb) & F_Compen_En) == F_Compen_En) {
        voltage_compensate(instance, pipeline,
            ((voltage < 19900) || (voltage > 23900))
                ? compensate_start : compensate_end);
    }

    /****************** 温度/电池采样 ******************/
    {
        void *input = stategrid_metering_input_port(instance);
        static const uint8_t keys[2] = {
            ND_METERING_INPUT_TEMPERATURE, ND_METERING_INPUT_BATTERY
        };
        int32_t *dst = &mb->temperature;

        for (uint8_t i = 0u; i < 2u; i++) {
            if (nd_metering_input_read(input, keys[i], &input_value)) {
                dst[i] = (i != 0u && input_value < 26000)
                    ? 0 : input_value / 100;
            }
        }
    }
}


void Electrical_measurement_poweron(void *instance, void *pipeline)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *mb = sg_mbase(instance);

    (void)pipeline;
    nd_mbase_voltage_ac(mb) = 0;
    nd_mbase_current_l(mb) = 0;
    nd_mbase_active_power(mb) = 0;
    nd_mbase_current_n(mb) = 0;
    nd_mbase_frequency(mb) = 0;
    nd_mbase_power_factor(mb) = 1000;

    nd_mbase_p_pluse(mb) = 0;
    nd_mbase_n_pluse(mb) = 0;

    load_adj_k(port);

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

    nd_mbase_curt_33(mb) = 16u;  //0.3%电流
    nd_mbase_power_33(mb) = 36u;  //启动功率0.33%*P
}



