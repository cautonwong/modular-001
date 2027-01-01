#include "targets/metering/stategrid_single/security/dl698_esam_port.h"
#include "targets/metering/stategrid_single/security/esam_pro.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_security_port.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_connect_security_port.h"
#include "targets/metering/stategrid_single/app/protocol/security_mode_map.h"
#include "components/security/esam/esam_status.h"
#include "components/protocol/dl698/fr_698_esam.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "components/core/ports/meter_base_queries.h"
#include "components/core/ports/resource_access.h"
#include "components/core/types/type_def.h"
#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/meter_wire_status.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "components/profiles/stategrid_single/persistence/legacy_control_block.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/protocol/dl698/nd698_axdr_codec.h"
#include "components/protocol/dl698/nd698_types.h"
#ifdef __arm__
#include "components/protocol/dl698/nd698_link_seams.h"
#endif
#include "components/security/esam/io_type.h"
#include "domains/common/secure_wipe.h"
#include "domains/common/security/esam_result.h"
#include "domains/common/security/security_mode.h"
#include "domains/common/security/security_request.h"
#include "domains/common/status.h"
#include "targets/metering/stategrid_single/app/events/events_applications.h"
#include "targets/metering/stategrid_single/app/ram_budget.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/board/board_esam.h"
#include "targets/metering/stategrid_single/board/board_state.h"
#include "targets/metering/stategrid_single/board/meter_status.h"

#define ESAM_REPORT_RN_LEN 16u
#define ESAM_REPORT_RANDOM_LEN 12u
#define ESAM_MAC_LEN 4u
#define ESAM_STATUS_OK 0x9000u
#define ESAM_STATUS_LEN_ERR 0x6700u

#define SG_MIN(a, b) (((a) < (b)) ? (a) : (b))

/* Legacy product ESAM helpers without declarations in fr_698_esam.h. */
int read_esam_random(void *instance, uint8_t read_num, uint8_t *read_buf);
int read_esam_serial_number(void *instance, uint8_t *read_buf);
void esam_698_power_supply_ctrl(void *instance, void *pipeline);
int esam_self_check(void *instance, void *pipeline);
uint8_t get_upreport_esam_rn_mac(void *instance, uint8_t *apdu,
                                 uint16_t apdu_len, uint8_t *dst);

/* -------------------------------------------------------------------------
 * Shared mbase helpers & ESAM status adapter (esam_status.h)
 * ------------------------------------------------------------------------- */

static struct mbase_control_block_t *sg_mb(void *instance)
{
    return ((stategrid_context_t *)instance)->mbase;
}

static __attribute__((noinline)) uint8_t sg_current_connect_status(
    struct mbase_control_block_t *m, uint8_t client_index)
{
    uint8_t channel;

    if (m == NULL) {
        return 0u;
    }
    channel = nd_mbase_current_connect_channel(m)[client_index];
    if (channel >= 4u) {
        return 0u;
    }
    return nd_mbase_connect_status(m)[channel][client_index];
}

void nd_esam_status_chip_abnormal_set(void *instance, uint8_t abnormal)
{
    struct mbase_control_block_t *block = sg_mb(instance);

    if (block != NULL) {
        nd_mbase_esam_chip_abnormal(block) = abnormal;
    }
}

void nd_esam_status_key_state_set(void *instance, uint8_t state)
{
    struct mbase_control_block_t *block = sg_mb(instance);

    if (block != NULL) {
        nd_mbase_key_state(block) = state;
    }
}

void nd_esam_status_auth_on_set(void *instance, uint8_t on)
{
    struct mbase_control_block_t *block = sg_mb(instance);

    if (block != NULL) {
        nd_mbase_AuthOn(block) = on;
    }
}

int nd_esam_status_meter_no_update(void *instance, const uint8_t *meter_no)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *block = sg_mb(instance);

    if ((block == NULL) || (meter_no == NULL)
        || (memcmp(nd_mbase_meterNo(block), meter_no, 6u) == 0)) {
        return 0;
    }
    memcpy(nd_mbase_meterNo(block), meter_no, 6u);
    sg_ee_region_io(port, SG_EE_STATIC, (uint16_t)nd_mbase_offset_meterNo(),
                    nd_mbase_meterNo(block), 6u, 1u);
    return 1;
}

int nd_esam_status_auth_pending(void *instance)
{
    struct mbase_control_block_t *block = sg_mb(instance);

    return (block != NULL)
           && ((nd_mbase_term_auth_timeout(block) != 0u)
               || (nd_mbase_infrared_auth_timeout(block) != 0u)
               || (nd_mbase_auth_timeout_645(block) != 0u));
}

/* -------------------------------------------------------------------------
 * Direct ESAM transceive engine (3-register ABI for Cortex-M0 Thumb-1)
 *
 * Production builds (including firmware_sim and test_esam_port_bounds) compile
 * the direct engine below. Standalone mock unit tests (test_dl698_esam_port,
 * test_nd698_session) define SG_ESAM_TEST_EXTERNAL_CHIP to supply their own
 * chip-layer fakes without duplicate symbols.
 * ------------------------------------------------------------------------- */

#ifndef SG_ESAM_TEST_EXTERNAL_CHIP

static const uint8_t k_esam_no_tx[7] = { 0u, 5u, 0u, 0u, 0u, 0u, 0x0Du };

/* Encode-mode command table indexed by [sec_class][ver_choice]. */
static const uint8_t k_enc_cmd[3][4] = {
    { 1u, 1u, 1u, 0u },
    { 3u, 2u, 3u, 2u },
    { 0u, 2u, 3u, 0u },
};

typedef struct {
    uint8_t *buf;
    uint16_t cap;
    uint16_t len;     /* staged bytes in; rx bytes out */
    uint16_t tx_len;  /* 0xFFFF => send len; else declared att length */
    uint16_t sw;      /* ESAM status word out */
    uint8_t abnormal; /* link abnormal out */
    uint8_t err;      /* non-zero on staging overflow/NULL */
} sg_xchg_t;

static nd_esam_t *sg_esam_dev(void *instance)
{
    return board_esam(stategrid_context_board(instance));
}

static __attribute__((noinline)) int sg_esam_ensure_power(void *instance)
{
    if (nd_meter_status_esam_power(instance) == 0u) {
        int ret = nd_esam_power_on(sg_esam_dev(instance));
        nd_meter_status_esam_power_set(instance, 1u, 10u);
        if (ret < 0) {
            return ret;
        }
    }
    return 0;
}

static __attribute__((noinline)) int sg_esam_power_off(void *instance)
{
    int ret = nd_esam_power_off(sg_esam_dev(instance));

    if ((ret == 0) && (instance != NULL)) {
        stategrid_context_t *ctx = (stategrid_context_t *)instance;
        if (ctx->apdu_cache != NULL) {
            nd_secure_wipe(ctx->apdu_cache, STG_698_APDU_CACHE_SIZE);
        }
    }
    return ret;
}

static __attribute__((noinline)) void sg_xchg_init(sg_xchg_t *x, uint8_t *buf,
                                                   uint16_t cap)
{
    x->buf = buf;
    x->cap = cap;
    x->len = 0u;
    x->tx_len = 0xFFFFu;
    x->sw = 0u;
    x->abnormal = 0u;
    x->err = ((buf == NULL) || (cap == 0u)) ? 1u : 0u;
}

#ifdef __arm__
static void sg_xchg_init_cache_arm(sg_xchg_t *x)
{
    sg_xchg_init(x, stategrid_arm_ctx()->apdu_cache, cache_max);
}
#define sg_xchg_init_cache(inst, x) ((void)(inst), sg_xchg_init_cache_arm((x)))
#else
static void sg_xchg_init_cache(void *instance, sg_xchg_t *x)
{
    sg_xchg_init(x, ((stategrid_context_t *)instance)->apdu_cache, cache_max);
}
#endif

static __attribute__((noinline)) void sg_stage(sg_xchg_t *x,
                                               const uint8_t *src, uint16_t n)
{
    if ((n == 0u) || (x->err != 0u)) {
        return;
    }
    if ((src == NULL) || ((uint32_t)x->len + n > x->cap)) {
        x->err = 1u;
        return;
    }
    memmove(x->buf + x->len, src, n);
    x->len = (uint16_t)(x->len + n);
}

static __attribute__((noinline)) void sg_stage_att(sg_xchg_t *x,
                                                   const uint8_t *att,
                                                   uint16_t att_len)
{
    if (att_len > 2u) {
        x->len = 0u;
        sg_stage(x, (att != NULL) ? att + 2 : NULL, (uint16_t)(att_len - 2u));
    }
}

static __attribute__((noinline)) void sg_att_finish(sg_xchg_t *x,
                                                    const uint8_t *att,
                                                    uint16_t att_len)
{
    if (att_len >= 2u) {
        uint16_t declared;
        if (att == NULL) {
            x->err = 1u;
            return;
        }
        declared = (uint16_t)(((uint16_t)att[0] << 8) | att[1]);
        if (declared > x->len) {
            x->err = 1u;
            return;
        }
        x->tx_len = declared;
    }
}

/* Executes ESAM transceive (3-register ABI). Power-on, length checks, secure
 * wipe on error, abnormal flag, and mac_err_cnt_add are all centralized here. */
#ifdef __arm__
static __attribute__((noinline)) int sg_xchg_run_arm(uint32_t head,
                                                     sg_xchg_t *x)
{
    void *instance = stategrid_arm_ctx();
#else
static __attribute__((noinline)) int sg_xchg_run(void *instance, uint32_t head,
                                                 sg_xchg_t *x)
{
#endif
    uint16_t staged = x->len;
    uint16_t tx_len = (x->tx_len == 0xFFFFu) ? staged : x->tx_len;
    uint16_t rx_len;
    uint16_t sw;
    nd_esam_t *esam;

    if (sg_esam_ensure_power(instance) < 0) {
        return -1;
    }
    if (x->err != 0u) {
        if ((x->buf != NULL) && (x->cap != 0u)) {
            nd_secure_wipe(x->buf, x->cap);
        }
        x->sw = ESAM_STATUS_LEN_ERR;
        mac_err_cnt_add(instance);
        return -1;
    }

    rx_len = tx_len;
    esam = sg_esam_dev(instance);
    sw = (uint16_t)nd_esam_transceive(esam, (const uint8_t *)&head,
                                      x->buf, tx_len, x->buf, x->cap, &rx_len);
    x->sw = sw;
    if (sw == ESAM_STATUS_OK) {
        x->len = rx_len;
        x->abnormal = 0u;
        return 0;
    }
    nd_secure_wipe(x->buf, x->cap);
    x->abnormal =
        nd_esam_link_ok(esam) ? ND_WIRE_STATUS_RESET : ND_WIRE_STATUS_SET;
    if (sw != 0u) {
        mac_err_cnt_add(instance);
    }
    return -1;
}

#ifdef __arm__
#define sg_xchg_run(inst, head, x) ((void)(inst), sg_xchg_run_arm((head), (x)))
#endif

static __attribute__((noinline)) uint16_t sg_copy_out(const sg_xchg_t *x,
                                                      uint8_t *out,
                                                      uint16_t cap)
{
    uint16_t n = (cap == 0u) ? x->len : SG_MIN(cap, x->len);

    if ((out != NULL) && (n != 0u)) {
        memcpy(out, x->buf, n);
    }
    return n;
}

static __attribute__((noinline)) uint32_t sg_rn_sid_head(uint8_t is_sid,
                                                         uint8_t cmd,
                                                         uint8_t from_terminal)
{
    static const uint8_t rn_h1[3] = { 0x0Eu, 0x0Au, 0x10u };
    static const uint8_t sid_h3[3] = { 0x11u, 0xA6u, 0xA7u };

    if (is_sid == 0u) {
        return 0x02400080u | ((uint32_t)rn_h1[cmd - 1u] << 8);
    }
    if (from_terminal == 1u) {
        return 0x00002482u | ((uint32_t)(uint8_t)(0x10u + cmd) << 24);
    }
    return 0x00001C81u | ((uint32_t)sid_h3[cmd - 1u] << 24);
}

static int sg_stage_term_hdr(sg_xchg_t *x, uint8_t cmd, uint16_t data_len)
{
    uint16_t hlen = (cmd == 1u)
        ? (uint16_t)(data_len + 4u)
        : (uint16_t)((((uint32_t)data_len + 18u) & ~15u) + 4u);
    uint8_t *p;

    if ((x->err != 0u) || ((uint32_t)x->len + 6u > x->cap)) {
        return -1;
    }
    p = x->buf + x->len;
    p[0] = 0x80u;
    p[1] = 0x24u;
    p[2] = (uint8_t)(0x10u + cmd);
    p[3] = 0x00u;
    p[4] = (uint8_t)(hlen >> 8);
    p[5] = (uint8_t)hlen;
    x->len = (uint16_t)(x->len + 6u);
    return 0;
}

/* Split RN_MAC (is_sid=0) / SID_MAC (is_sid=1) response in x->buf[0..x->len].
 * Caller clamps x->len before calling; mac_len is 0 when cmd==2 else 4. */
static __attribute__((noinline)) int sg_split_resp(void *instance,
                                                   uint8_t is_sid_cmd,
                                                   const sg_xchg_t *x,
                                                   uint8_t *out,
                                                   uint8_t *mac_out)
{
    uint8_t is_sid = (uint8_t)(is_sid_cmd >> 4);
    uint8_t cmd = (uint8_t)(is_sid_cmd & 0x0Fu);
    uint16_t n = x->len;

    if (cmd == 2u) {
        memcpy(out, x->buf, n);
        return (int)n;
    }
    if (n < ESAM_MAC_LEN) {
        mac_err_cnt_add(instance);
        return -1;
    }
    if ((is_sid == 0u) && (cmd == 1u)) {
        memcpy(mac_out, x->buf, ESAM_MAC_LEN);
        return (int)n;
    }
    n = (uint16_t)(n - ESAM_MAC_LEN);
    memcpy(out, x->buf, n);
    memcpy(mac_out, x->buf + n, ESAM_MAC_LEN);
    return (int)n;
}

static __attribute__((noinline)) int sg_cache_1(void *instance, uint32_t head,
                                                const uint8_t *src,
                                                uint16_t len)
{
    sg_xchg_t x;

    sg_xchg_init_cache(instance, &x);
    sg_stage(&x, src, len);
    return (sg_xchg_run(instance, head, &x) < 0) ? -1 : (int)x.len;
}

static __attribute__((noinline)) int sg_read_finish(void *instance,
                                                    uint32_t head,
                                                    sg_xchg_t *x,
                                                    uint8_t *out,
                                                    uint16_t out_cap)
{
    int ret = sg_xchg_run(instance, head, x);

    nd_esam_status_chip_abnormal_set(instance, x->abnormal);
    return (ret < 0) ? ret : (int)sg_copy_out(x, out, out_cap);
}

#ifdef __arm__
static __attribute__((noinline)) int sg_read_64_arm(uint32_t head,
                                                    uint8_t *out, uint16_t cap);
#define sg_read_64(inst, head, out, cap) ((void)(inst), sg_read_64_arm((head), (out), (cap)))
static __attribute__((noinline)) int sg_read_64_arm(uint32_t head,
                                                    uint8_t *out, uint16_t cap)
{
    void *instance = stategrid_arm_ctx();
#else
static __attribute__((noinline)) int sg_read_64(void *instance, uint32_t head,
                                                uint8_t *out, uint16_t cap)
{
#endif
    uint8_t tmpbuf[64];
    sg_xchg_t x;

    sg_xchg_init(&x, tmpbuf, sizeof(tmpbuf));
    if (head == 0x01002C80u) {
        sg_stage(&x, k_esam_no_tx, sizeof(k_esam_no_tx));
    }
    return sg_read_finish(instance, head, &x, out, cap);
}

/* -------------------------------------------------------------------------
 * Direct public ESAM API (fr_698_esam.h + product helpers)
 * ------------------------------------------------------------------------- */

uint16_t software_esam_check(void *instance, uint8_t *key, uint8_t *rn,
                             uint8_t *data, uint8_t p2, uint16_t datalen,
                             uint8_t *outbuf)
{
    sg_xchg_t x;

    if ((uint8_t)(p2 - 9u) > 4u) {
        return 0u;
    }
    sg_xchg_init_cache(instance, &x);
    sg_stage(&x, key, 8u);
    sg_stage(&x, rn, 16u);
    sg_stage(&x, data, datalen);
    if (sg_xchg_run(instance, 0x00480A80u | ((uint32_t)p2 << 24), &x) < 0) {
        return 0u;
    }
    return sg_copy_out(&x, outbuf, 0u);
}

#ifdef __arm__
int write_esam_arm(uint32_t addr, uint8_t *buf, uint16_t len)
{
    void *instance = stategrid_arm_ctx();
#else
int write_esam(void *instance, uint32_t addr, uint8_t *buf, uint16_t len)
{
#endif
    int n = sg_cache_1(instance, __builtin_bswap32(addr), buf, len);

    if (n > 0) {
        memcpy(buf, ((stategrid_context_t *)instance)->apdu_cache, (uint16_t)n);
    }
    return n;
}

#ifdef __arm__
int esam_key_updata_arm(uint8_t *buf, uint16_t len)
{
    void *instance = stategrid_arm_ctx();
#else
int esam_key_updata(void *instance, uint8_t *buf, uint16_t len)
{
#endif
    sg_xchg_t x;
    uint16_t off;
    uint16_t data_len = 0u;
    uint32_t addr = 0u;
    uint8_t att_len;
    const uint8_t *data;
    const uint8_t *att;

    if (buf == NULL) {
        return -1;
    }
    off = axdr_decode(TYPE_octet_string, buf, len, &data_len);
    if ((off == 0u) || (data_len > (uint16_t)(len - off))) {
        return -1;
    }
    data = buf + off;
    off = (uint16_t)(off + data_len);
    if ((uint16_t)(len - off) < 5u) {
        return -1;
    }
    mem_swap_cpy((uint8_t *)&addr, buf + off + 1, 4u);
    off = (uint16_t)(off + 5u);
    if (off >= len) {
        return -1;
    }
    att_len = buf[off++];
    if ((uint16_t)(len - off) < att_len) {
        return -1;
    }
    att = buf + off;
    off = (uint16_t)(off + att_len);
    if ((uint16_t)(len - off) < 5u) {
        return -1;
    }

    sg_xchg_init_cache(instance, &x);
    sg_stage_att(&x, att, att_len);
    sg_stage(&x, data, data_len);
    sg_stage(&x, buf + off + 1, ESAM_MAC_LEN);
    sg_att_finish(&x, att, att_len);
    off = (uint16_t)(off + 5u);

    if (sg_xchg_run(instance, __builtin_bswap32(addr), &x) < 0) {
        return -1;
    }
    if (x.len > len) {
        return -1;
    }
    (void)sg_copy_out(&x, buf, len);
    return (int)off;
}

int read_esam_no(void *instance, uint8_t *esam_info, uint16_t capacity)
{
    return sg_read_64(instance, 0x01002C80u, esam_info, capacity);
}

#ifdef __arm__
int read_esam_info_arm(uint8_t *esam_info, uint16_t capacity, uint8_t index)
{
    void *instance = stategrid_arm_ctx();
#else
int read_esam_info(void *instance, uint8_t *esam_info, uint16_t capacity,
                   uint8_t index)
{
#endif
    return sg_read_64(instance, 0x00003680u | ((uint32_t)index << 24),
                      esam_info, capacity);
}

#ifdef __arm__
int read_esam_data_arm(uint32_t addr, uint8_t *buf, uint16_t len)
{
    void *instance = stategrid_arm_ctx();
#else
int read_esam_data(void *instance, uint32_t addr, uint8_t *buf, uint16_t len)
{
#endif
    uint8_t tmpbuf[164];
    sg_xchg_t x;

    sg_xchg_init(&x, tmpbuf, sizeof(tmpbuf));
    sg_stage(&x, buf, len);
    return sg_read_finish(instance, addr, &x, buf, len);
}

int read_esam_random(void *instance, uint8_t read_num, uint8_t *read_buf)
{
    return write_esam(instance, 0x80040000u | read_num, read_buf, 0u);
}

int read_esam_serial_number(void *instance, uint8_t *read_buf)
{
    return write_esam(instance, 0x80360002u, read_buf, 0u);
}

int esam_consult_key(void *instance, uint8_t cmd, uint8_t *p)
{
    sg_xchg_t x;
    uint16_t need = (cmd == 1u) ? (64u + ESAM_MAC_LEN) : (48u + ESAM_MAC_LEN);

    sg_xchg_init_cache(instance, &x);
    sg_stage(&x, p, 32u);
    sg_stage(&x, p + 33, ESAM_MAC_LEN);
    if (sg_xchg_run(instance, 0x00000281u | ((cmd == 1u) ? 1u : 0u), &x) < 0) {
        return -1;
    }
    if (x.len < need) {
        mac_err_cnt_add(instance);
        return -1;
    }
    memcpy(p, x.buf, need);
    return (int)need;
}

#ifdef __arm__
uint8_t get_key_status_arm(void)
{
    void *instance = stategrid_arm_ctx();
#else
uint8_t get_key_status(void *instance)
{
#endif
    uint8_t buf[16] = { 0 };
    uint32_t keystate;

    (void)read_esam_info(instance, buf, sizeof(buf), 0x04u);
    keystate = buf_to_uint32_lsb(buf);
    return (uint8_t)!((keystate >= 0x7FFFFFFFu) && (buf[4] >= 0xF0u));
}

void esam_698_init(void *instance, uint8_t power_mode)
{
    if ((power_mode == ND_WIRE_POWER_ON)
        && (sg_esam_ensure_power(instance) >= 0)) {
        (void)nd_esam_power_on(sg_esam_dev(instance));
    }
}

void esam_698_power_on(void *instance)
{
    uint8_t esam_inf[45];
    int ret;

    nd_esam_status_key_state_set(instance, get_key_status(instance));

    ret = read_esam_info(instance, esam_inf, sizeof(esam_inf), 8u);
    nd_esam_status_auth_on_set(instance, (ret > 0) ? esam_inf[0] : 0u);

    memset(esam_inf, 0, sizeof(esam_inf));
    if (read_esam_no(instance, esam_inf, sizeof(esam_inf)) > 0) {
        nd_esam_status_meter_no_update(instance, &esam_inf[7]);
    }
    nd_meter_status_esam_close_delay_set(instance, 2u);
}

void esam_698_power_supply_ctrl(void *instance, void *pipeline)
{
    struct mbase_control_block_t *m = sg_mb(instance);

    (void)pipeline;
    if ((nd_meter_status_esam_power(instance) == 0u)
        || (sg_current_connect_status(m, 0u) == true)
        || (sg_current_connect_status(m, 1u) == true)
        || nd_esam_status_auth_pending(instance)
        || (nd_meter_status_esam_close_delay(instance) != 0u)) {
        return;
    }
    (void)sg_esam_power_off(instance);
    nd_meter_status_esam_power_set(instance, 0u,
                                   nd_meter_status_esam_close_delay(instance));
}

int esam_self_check(void *instance, void *pipeline)
{
    uint8_t temp[42];

    (void)pipeline;
    return (read_esam_no(instance, temp, sizeof(temp)) > 0) ? 1 : -1;
}

uint8_t get_upreport_esam_rn_mac(void *instance, uint8_t *apdu,
                                 uint16_t apdu_len, uint8_t *dst)
{
    int n = sg_cache_1(instance, 0x03011480u, apdu, apdu_len);

    if (n >= (int)ESAM_REPORT_RN_LEN) {
        memcpy(dst, ((stategrid_context_t *)instance)->apdu_cache,
               ESAM_REPORT_RN_LEN);
    }
    nd_meter_status_esam_close_delay_set(instance, 15u);
    return (uint8_t)((n < (int)ESAM_REPORT_RN_LEN) ? -1 : 0);
}

void esam_sec_pro(void *instance, void *pipeline)
{
    uint16_t close_delay = nd_meter_status_esam_close_delay(instance);
    struct tm *tm = &((stategrid_context_t *)instance)->time;

    if (close_delay > 0u) {
        nd_meter_status_esam_close_delay_set(instance,
                                             (uint16_t)(close_delay - 1u));
    }
    esam_698_power_supply_ctrl(instance, pipeline);

    if ((tm->tm_sec == 35) && ((tm->tm_min % 15) == 2)) {
        (void)esam_self_check(instance, pipeline);
    }
}

/* -------------------------------------------------------------------------
 * Slim legacy compatibility entry points (esam_pro_handle, fr_698_handle_esam,
 * check_upreport_esam_rn_mac). GC'd in LTO firmware links; kept full
 * 13-command compliant for test_esam_port_bounds.c and legacy callers.
 * ------------------------------------------------------------------------- */

enum {
    SG_M_COPY = 0x01u,
    SG_M_DATA = 0x02u,
    SG_M_RN   = 0x04u,
    SG_M_ATT  = 0x08u,
    SG_M_MAC  = 0x10u,
    SG_M_DISP = 0x20u,
};

int esam_pro_handle(void *instance, int fd, int request, void *param)
{
    static const uint8_t pro_mask[11] = {
        SG_M_COPY | SG_M_DATA | SG_M_ATT | SG_M_MAC, /* read_esam_no */
        SG_M_COPY | SG_M_DATA | SG_M_ATT,            /* read_esam_data */
        SG_M_DATA | SG_M_MAC,                        /* meet_consult */
        SG_M_COPY,                                   /* get_esam_p2_info */
        SG_M_RN | SG_M_DATA,                         /* rn_mac */
        SG_M_COPY | SG_M_DATA | SG_M_ATT | SG_M_MAC, /* ver_sid_mac */
        SG_M_DATA,                                   /* sid_mac */
        SG_M_COPY | SG_M_DATA | SG_M_ATT | SG_M_MAC, /* write */
        SG_M_COPY | SG_M_DISP | SG_M_RN | SG_M_DATA, /* softwarecheck */
        SG_M_DATA,                                   /* upreport */
        SG_M_RN | SG_M_DATA | SG_M_MAC,              /* upreportcheck */
    };
    struct esam_698_data_t *para = (struct esam_698_data_t *)param;
    struct esam_698_input_t *in;
    struct esam_698_output_t *out;
    sg_xchg_t x;
    uint32_t head = 0u;
    uint8_t mask;
    uint16_t out_cap;
    int ret;

    (void)fd;
    if (sg_esam_ensure_power(instance) < 0) {
        return -1;
    }
    if (((unsigned)request - (unsigned)esam_type_base)
        >= (unsigned)(esam_type_max_cmd - esam_type_base)) {
        return -1;
    }
    if (request == esam_type_poweron_cmd) {
        return nd_esam_power_on(sg_esam_dev(instance));
    }
    if (request == esam_type_poweroff_cmd) {
        return sg_esam_power_off(instance);
    }

    in = para->input;
    out = para->output;
    out_cap = out->data_len;
    mask = pro_mask[request - esam_type_read_esam_no_cmd];
    sg_xchg_init(&x, in->data_buf, in->data_buf_len);

    switch (request) {
    case esam_type_read_esam_no_cmd:
        in->data = (uint8_t *)(uintptr_t)k_esam_no_tx;
        in->data_len = sizeof(k_esam_no_tx);
        head = 0x01002C80u;
        break;
    case esam_type_read_esam_data_cmd:
        head = in->sid_id;
        break;
    case esam_type_meet_consult_cmd:
        head = 0x00000281u | ((in->cmd_type == 1u) ? 1u : 0u);
        in->data_len = 32u;
        in->MAC_len = ESAM_MAC_LEN;
        break;
    case esam_type_get_esam_p2_info_cmd:
        head = 0x00003680u | ((uint32_t)in->cmd_type << 24);
        break;
    case esam_type_rn_mac_cmd:
    case esam_type_sid_mac_cmd:
        if ((in->cmd_type < 1u) || (in->cmd_type > 3u)) {
            goto fail_early;
        }
        head = sg_rn_sid_head((request == esam_type_sid_mac_cmd) ? 1u : 0u,
                              in->cmd_type, in->from_type);
        break;
    case esam_type_ver_sid_mac_cmd:
    case esam_type_write_cmd:
        head = __builtin_bswap32(in->sid_id);
        break;
    case esam_type_softwarecheck_cmd:
        if ((uint8_t)(in->cmd_type - 9u) > 4u) {
            goto fail_early;
        }
        head = 0x00480A80u | ((uint32_t)in->cmd_type << 24);
        break;
    case esam_type_upreport_cmd:
        head = 0x03011480u;
        break;
    case esam_type_upreportcheck_cmd:
        head = 0x81400E80u;
        break;
    default:
        return -1;
    }

    if ((mask & SG_M_DISP) != 0u) {
        sg_stage(&x, in->Dispersion_factor, in->Dispersion_factor_len);
    }
    if ((mask & SG_M_RN) != 0u) {
        sg_stage(&x, in->RN_Data, in->RN_Data_len);
    }
    if ((mask & SG_M_ATT) != 0u) {
        sg_stage_att(&x, in->AttachData, in->AttachData_len);
    }
    if ((mask & SG_M_DATA) != 0u) {
        sg_stage(&x, in->data, in->data_len);
        if ((request == esam_type_sid_mac_cmd) && (in->from_type == 1u)
            && (in->cmd_type != 2u)) {
            if ((in->data == NULL)
                || (sg_stage_term_hdr(&x, in->cmd_type, in->data_len) < 0)) {
                goto fail_early;
            }
        }
    }
    if ((mask & SG_M_MAC) != 0u) {
        sg_stage(&x, in->MAC_data, in->MAC_len);
    }
    if ((mask & SG_M_ATT) != 0u) {
        sg_att_finish(&x, in->AttachData, in->AttachData_len);
    }

    ret = sg_xchg_run(instance, head, &x);
    out->esam_err_no = (int)x.sw;
    out->esam_chip_abnormal = x.abnormal;
    if (ret < 0) {
        return ret;
    }

    x.len = (out_cap == 0u) ? x.len : SG_MIN(out_cap, x.len);
    out->data_len = x.len;
    if ((mask & SG_M_COPY) != 0u) {
        memcpy(out->data, x.buf, x.len);
    } else if (request == esam_type_meet_consult_cmd) {
        uint16_t n = (in->cmd_type == 1u) ? 64u : 48u;
        if (x.len < (uint16_t)(n + ESAM_MAC_LEN)) {
            mac_err_cnt_add(instance);
            return -1;
        }
        memcpy(out->data, x.buf, n);
        memcpy(out->MAC_data, x.buf + n, ESAM_MAC_LEN);
        out->data_len = n;
        out->MAC_len = ESAM_MAC_LEN;
    } else if ((request == esam_type_rn_mac_cmd)
               || (request == esam_type_sid_mac_cmd)) {
        uint8_t is_sid = (request == esam_type_sid_mac_cmd) ? 1u : 0u;
        ret = sg_split_resp(instance, (uint8_t)((is_sid << 4) | in->cmd_type),
                            &x, out->data, out->MAC_data);
        if (ret < 0) {
            return -1;
        }
        out->data_len = (uint16_t)ret;
        out->MAC_len = (in->cmd_type == 2u) ? 0u : ESAM_MAC_LEN;
    } else if (request == esam_type_upreport_cmd) {
        if (x.len < ESAM_REPORT_RN_LEN
            || (out_cap != 0u && out_cap < ESAM_REPORT_RN_LEN)) {
            return -1;
        }
        out->data_len = ESAM_REPORT_RN_LEN;
        memcpy(out->data, x.buf, ESAM_REPORT_RN_LEN);
    }
    return 0;

fail_early:
    if (out->esam_err_no != 0) {
        mac_err_cnt_add(instance);
    }
    return -1;
}

int fr_698_handle_esam(void *instance, struct esam_698_input_t *p_input,
                       struct esam_698_output_t *p_output)
{
    struct esam_698_data_t param = { p_input, p_output };
    int request = 0;
    uint8_t cmd = p_input->cmd_type;
    uint8_t ver = p_input->verification_choice;
    uint8_t sec = p_input->security_choice;
    int ret;

    if (ver <= ND_DL698_ESAM_SID) {
        int sid = ((ver & 1u) == (unsigned)(ver >> 1));
        if (cmd == 0u) {
            request = sid ? esam_type_sid_mac_cmd : esam_type_rn_mac_cmd;
            cmd = k_enc_cmd[(sec <= 1u) ? sec : 2u][ver];
        } else if (sid) {
            request = esam_type_ver_sid_mac_cmd;
            if (sec == ND_SECURITY_CHOICE_CIPHER) {
                cmd = 1u;
            }
        } else {
            request = esam_type_rn_mac_cmd;
            if (sec == ND_SECURITY_CHOICE_PLAIN) {
                cmd = 1u;
            }
        }
    }
    p_input->cmd_type = cmd;
    ret = esam_pro_handle(instance, 0, request, &param);
    if (ret != 0) {
        p_output->esam_err_no = 0;
    }
    return ret;
}

int check_upreport_esam_rn_mac(void *instance, struct esam_698_input_t *p_input,
                               struct esam_698_output_t *p_output)
{
    struct esam_698_data_t param = { p_input, p_output };

    (void)esam_pro_handle(instance, 0, esam_type_upreportcheck_cmd, &param);
    return (p_output->esam_err_no == (int)ESAM_STATUS_OK) ? 1 : -1;
}

#endif /* !SG_ESAM_TEST_EXTERNAL_CHIP */

/* -------------------------------------------------------------------------
 * DL/T 698 ESAM port (nd_dl698_esam_port_t)
 * ------------------------------------------------------------------------- */

static int sg_store_rn(const nd_dl698_esam_verify_req_t *req,
                       nd_dl698_esam_verify_rsp_t *rsp)
{
    uint16_t stored = SG_MIN(req->rn_len, req->rn_store_capacity);

    if (stored != 0u) {
#ifndef __arm__
        if (req->rn_store == NULL) {
            return -1;
        }
#endif
        memcpy(req->rn_store, req->rn, stored);
    }
    rsp->rn_len = stored;
    return 0;
}

#ifndef SG_ESAM_TEST_EXTERNAL_CHIP

static int sg_verify_report_ack(
    nd_dl698_esam_ctx_t *esam, const nd_dl698_esam_verify_req_t *req,
    nd_dl698_esam_verify_rsp_t *rsp)
{
    stategrid_context_t *instance = (stategrid_context_t *)esam->instance;
    sg_xchg_t x;

#ifdef __arm__
    if (req->rn_len < (ESAM_MAC_LEN + 1u)) {
        return -1;
    }
#else
    if ((req->rn == NULL) || (req->rn_len < (ESAM_MAC_LEN + 1u))
        || (instance->apdu_cache == NULL)) {
        return -1;
    }
#endif
    sg_xchg_init_cache(instance, &x);
    memcpy(x.buf, nd_mbase_report_random_data(sg_mbase(instance)),
           ESAM_REPORT_RANDOM_LEN);
    memset(x.buf + ESAM_REPORT_RANDOM_LEN, 0, ESAM_MAC_LEN);
    x.len = ESAM_REPORT_RN_LEN;
    sg_stage(&x, req->data, req->data_len);
    sg_stage(&x, req->rn + 1, ESAM_MAC_LEN);
    rsp->result = (sg_xchg_run(instance, 0x81400E80u, &x) == 0) ? 1 : 0;
    return 0;
}

static int sg_verify_chip(
    nd_dl698_esam_ctx_t *esam, const nd_dl698_esam_verify_req_t *req,
    nd_dl698_esam_verify_rsp_t *rsp)
{
    stategrid_context_t *instance = (stategrid_context_t *)esam->instance;
    uint8_t is_rn_mac = (req->choice == ND_DL698_ESAM_RN_MAC) ? 1u : 0u;
    uint8_t is_sid_mac = (req->choice == ND_DL698_ESAM_SID_MAC) ? 1u : 0u;
    sg_xchg_t x;
    uint16_t out_len = 0u;
    int ok = 0;

#ifdef __arm__
    if (((is_rn_mac | is_sid_mac) != 0u) && (req->mac_len > 0xFFu)) {
        return -1;
    }
#else
    if (is_rn_mac != 0u) {
        if ((req->mac_out == NULL) || (req->mac_capacity < ESAM_MAC_LEN)
            || (req->mac_len > 0xFFu)) {
            return -1;
        }
    } else if ((is_sid_mac != 0u) && (req->mac_len > 0xFFu)) {
        return -1;
    }
    if (instance->apdu_cache == NULL) {
        return -1;
    }
#endif

    sg_xchg_init_cache(instance, &x);
    if (is_rn_mac != 0u) {
        uint8_t cmd = (req->security_choice == ND_SECURITY_CHOICE_PLAIN)
            ? 1u : 3u;
        sg_stage(&x, req->rn, req->rn_len);
        sg_stage(&x, req->data, req->data_len);
        if (sg_xchg_run(instance, sg_rn_sid_head(0u, cmd, 0u), &x) == 0) {
            int n;
            x.len = SG_MIN(req->capacity, x.len);
            n = sg_split_resp(instance, cmd, &x, req->out, req->mac_out);
            if (n >= 0) {
                out_len = (cmd == 1u) ? 0u : (uint16_t)n;
                ok = (req->mac_len == ESAM_MAC_LEN)
                     && nd_consttime_eq(req->mac_out, req->mac, ESAM_MAC_LEN);
            }
        }
    } else {
        sg_stage_att(&x, req->attach, req->attach_len);
        sg_stage(&x, req->data, req->data_len);
        if (is_sid_mac != 0u) {
            sg_stage(&x, req->mac, req->mac_len);
        }
        sg_att_finish(&x, req->attach, req->attach_len);
        if (sg_xchg_run(instance, __builtin_bswap32(req->sid), &x) == 0) {
            out_len = sg_copy_out(&x, req->out, req->capacity);
            ok = 1;
        }
    }

    if (!ok) {
        nd_secure_wipe(req->out, req->capacity);
        if (is_rn_mac != 0u) {
            nd_secure_wipe(req->mac_out, req->mac_capacity);
        }
        rsp->result = -1;
        return 0;
    }

    rsp->result = 1;
    rsp->out_len = out_len;
    rsp->mac_len = (is_rn_mac != 0u) ? ESAM_MAC_LEN : 0u;
    rsp->apdu_len_add = (is_rn_mac != 0u)
        ? (uint16_t)(req->rn_encoded_len + req->mac_encoded_len)
        : (uint16_t)(4u + req->attach_encoded_len
                     + (is_sid_mac ? req->mac_encoded_len : 0u));
    return 0;
}

static int esam_encode(void *ctx, const nd_dl698_esam_encode_req_t *req,
                       nd_dl698_esam_encode_rsp_t *rsp)
{
    nd_dl698_esam_ctx_t *esam = (nd_dl698_esam_ctx_t *)ctx;
    stategrid_context_t *instance;
    sg_xchg_t x;
    uint8_t ver;
    uint8_t sid;
    uint8_t cmd;
    uint16_t cap;
    int n;

#ifndef __arm__
    if ((esam == NULL) || (esam->instance == NULL) || (req == NULL)
        || (rsp == NULL) || (req->out == NULL) || (req->mac_out == NULL)
        || (req->mac_capacity < ESAM_MAC_LEN)
        || ((req->data == NULL) && (req->data_len != 0u))
        || ((req->rn == NULL) && (req->rn_len != 0u))) {
        return -1;
    }
#endif

    ver = req->verification_choice;
    sid = ((ver & 1u) == (unsigned)(ver >> 1)) ? 1u : 0u;
    {
        uint32_t extra = (sid == 0u)
            ? req->rn_len
            : (((req->from_terminal != 0u) && (ver == ND_SECURITY_AUTH_SID_MAC))
                   ? 6u : 0u);
        if ((ver <= ND_DL698_ESAM_SID)
            && ((uint32_t)req->data_len + extra > cache_max)) {
            return -1;
        }
    }

    instance = (stategrid_context_t *)esam->instance;
#ifndef __arm__
    if ((instance->apdu_cache == NULL) || (ver > ND_DL698_ESAM_SID)) {
        goto fail;
    }
#endif
    cmd = k_enc_cmd[(req->security_choice <= 1u) ? req->security_choice : 2u][ver];
    if ((cmd < 1u) || (cmd > 3u)) {
        goto fail;
    }

    sg_xchg_init_cache(instance, &x);
    if (sid == 0u) {
        sg_stage(&x, req->rn, req->rn_len);
    }
    sg_stage(&x, req->data, req->data_len);
    if ((sid != 0u) && (req->from_terminal == 1u) && (cmd != 2u)) {
        if ((req->data == NULL)
            || (sg_stage_term_hdr(&x, cmd, req->data_len) < 0)) {
            goto fail;
        }
    }

    if (sg_xchg_run(instance, sg_rn_sid_head(sid, cmd, req->from_terminal),
                    &x) < 0) {
        goto fail;
    }

    cap = SG_MIN(req->capacity, 1988u);
    x.len = (cap == 0u) ? x.len : SG_MIN(cap, x.len);
    if (x.len > req->capacity) {
        goto fail;
    }
    n = sg_split_resp(instance, (uint8_t)((sid << 4) | cmd), &x, req->out,
                      req->mac_out);
    if (n < 0) {
        goto fail;
    }

    rsp->result = 1;
    rsp->out_len = (uint16_t)n;
    rsp->mac_len = (cmd == 2u) ? 0u : ESAM_MAC_LEN;
    return 0;

fail:
    nd_secure_wipe(req->mac_out, req->mac_capacity);
    nd_secure_wipe(req->out, req->capacity);
    rsp->result = -1;
    return -1;
}

#else /* SG_ESAM_TEST_EXTERNAL_CHIP */

static int sg_fill_verify_input(const nd_dl698_esam_ctx_t *esam,
                                const nd_dl698_esam_verify_req_t *req,
                                struct esam_698_input_t *input,
                                struct esam_698_output_t *output)
{
    stategrid_context_t *instance = (stategrid_context_t *)esam->instance;

    if (instance->apdu_cache == NULL) {
        return -1;
    }
    memset(input, 0, sizeof(*input));
    memset(output, 0, sizeof(*output));
    input->verification_choice = req->choice;
    input->security_choice = req->security_choice;
    input->data = (uint8_t *)(uintptr_t)req->data;
    input->data_len = req->data_len;
    input->data_buf = instance->apdu_cache;
    input->data_buf_len = cache_max;
    return 0;
}

static int sg_verify_report_ack(nd_dl698_esam_ctx_t *esam,
                                const nd_dl698_esam_verify_req_t *req,
                                nd_dl698_esam_verify_rsp_t *rsp)
{
    uint8_t rn_buf[ESAM_REPORT_RN_LEN] = { 0 };
    struct esam_698_input_t input;
    struct esam_698_output_t output;
    int result;

    if ((req->rn == NULL) || (req->rn_len < (ESAM_MAC_LEN + 1u))) {
        return -1;
    }
    if (sg_fill_verify_input(esam, req, &input, &output) != 0) {
        return -1;
    }
    memcpy(rn_buf, nd_mbase_report_random_data(sg_mbase(esam->instance)),
           ESAM_REPORT_RANDOM_LEN);
    input.cmd_type = 2u;
    input.RN_Data = rn_buf;
    input.RN_Data_len = ESAM_REPORT_RN_LEN;
    input.MAC_data = (uint8_t *)(uintptr_t)req->rn + 1;
    input.MAC_len = ESAM_MAC_LEN;
    result = check_upreport_esam_rn_mac(esam->instance, &input, &output);
    rsp->result = (result < 0) ? 0 : 1;
    nd_secure_wipe(rn_buf, sizeof(rn_buf));
    return 0;
}

static int sg_verify_chip(nd_dl698_esam_ctx_t *esam,
                          const nd_dl698_esam_verify_req_t *req,
                          nd_dl698_esam_verify_rsp_t *rsp)
{
    struct esam_698_input_t input;
    struct esam_698_output_t output;
    uint8_t is_rn_mac = (req->choice == ND_DL698_ESAM_RN_MAC) ? 1u : 0u;
    int ok;

    if (is_rn_mac != 0u) {
        if ((req->mac_out == NULL) || (req->mac_capacity < ESAM_MAC_LEN)
            || (req->mac_len > 0xFFu)) {
            return -1;
        }
    } else if ((req->choice == ND_DL698_ESAM_SID_MAC)
               && (req->mac_len > 0xFFu)) {
        return -1;
    }
    if (sg_fill_verify_input(esam, req, &input, &output) != 0) {
        return -1;
    }
    if (is_rn_mac != 0u) {
        input.cmd_type = 3u;
        input.RN_Data = (uint8_t *)(uintptr_t)req->rn;
        input.RN_Data_len = req->rn_len;
        input.MAC_data = (uint8_t *)(uintptr_t)req->mac;
        input.MAC_len = (uint8_t)req->mac_len;
        output.MAC_data = req->mac_out;
    } else {
        input.cmd_type = (req->choice == ND_DL698_ESAM_SID_MAC) ? 1u : 4u;
        input.sid_id = req->sid;
        input.AttachData = (uint8_t *)(uintptr_t)req->attach;
        input.AttachData_len = req->attach_len;
        if (req->choice == ND_DL698_ESAM_SID_MAC) {
            input.MAC_data = (uint8_t *)(uintptr_t)req->mac;
            input.MAC_len = (uint8_t)req->mac_len;
        }
    }
    output.data = req->out;
    output.data_len = req->capacity;

    ok = (fr_698_handle_esam(esam->instance, &input, &output) == 0)
         && (output.esam_err_no == (int)ESAM_STATUS_OK);
    if (ok && (is_rn_mac != 0u)) {
        ok = (output.MAC_len == ESAM_MAC_LEN)
             && (req->mac_len == ESAM_MAC_LEN)
             && nd_consttime_eq(output.MAC_data, req->mac, ESAM_MAC_LEN);
    }
    if (!ok) {
        nd_secure_wipe(req->out, req->capacity);
        if (is_rn_mac != 0u) {
            nd_secure_wipe(req->mac_out, req->mac_capacity);
        }
        rsp->result = -1;
        return 0;
    }
    rsp->result = 1;
    if (is_rn_mac != 0u) {
        rsp->out_len = (req->security_choice == ND_SECURITY_CHOICE_PLAIN)
            ? 0u : output.data_len;
        rsp->mac_len = output.MAC_len;
        rsp->apdu_len_add =
            (uint16_t)(req->rn_encoded_len + req->mac_encoded_len);
    } else {
        rsp->out_len = output.data_len;
        rsp->mac_len = 0u;
        rsp->apdu_len_add = (uint16_t)(4u + req->attach_encoded_len);
        if (req->choice == ND_DL698_ESAM_SID_MAC) {
            rsp->apdu_len_add =
                (uint16_t)(rsp->apdu_len_add + req->mac_encoded_len);
        }
    }
    return 0;
}

static int esam_encode(void *ctx, const nd_dl698_esam_encode_req_t *req,
                       nd_dl698_esam_encode_rsp_t *rsp)
{
    nd_dl698_esam_ctx_t *esam = (nd_dl698_esam_ctx_t *)ctx;
    struct esam_698_input_t input;
    struct esam_698_output_t output;
    uint16_t capacity;

    if ((esam == NULL) || (esam->instance == NULL) || (req == NULL)
        || (rsp == NULL) || (req->out == NULL) || (req->mac_out == NULL)
        || (req->mac_capacity < ESAM_MAC_LEN)
        || ((req->data == NULL) && (req->data_len != 0u))
        || ((req->rn == NULL) && (req->rn_len != 0u))) {
        return -1;
    }
    memset(&input, 0, sizeof(input));
    memset(&output, 0, sizeof(output));
    capacity = SG_MIN(req->capacity, 1988u);
    input.security_choice = req->security_choice;
    input.verification_choice = req->verification_choice;
    input.data = (uint8_t *)(uintptr_t)req->data;
    input.data_len = req->data_len;
    input.data_buf = ((stategrid_context_t *)esam->instance)->apdu_cache;
    input.data_buf_len = cache_max;
    input.RN_Data = (uint8_t *)(uintptr_t)req->rn;
    input.RN_Data_len = req->rn_len;
    input.from_type = req->from_terminal;
    output.data = req->out;
    output.data_len = capacity;
    output.MAC_data = req->mac_out;

    if ((fr_698_handle_esam(esam->instance, &input, &output) != 0)
        || (output.esam_err_no != (int)ESAM_STATUS_OK)
        || ((output.MAC_len != 0u) && (output.MAC_len != ESAM_MAC_LEN))
        || (output.data_len > req->capacity)) {
        nd_secure_wipe(req->mac_out, req->mac_capacity);
        nd_secure_wipe(req->out, req->capacity);
        rsp->result = -1;
        return -1;
    }
    rsp->result = 1;
    rsp->out_len = output.data_len;
    rsp->mac_len = output.MAC_len;
    return 0;
}

#endif /* !SG_ESAM_TEST_EXTERNAL_CHIP */

static int esam_verify(void *ctx, const nd_dl698_esam_verify_req_t *req,
                       nd_dl698_esam_verify_rsp_t *rsp)
{
    nd_dl698_esam_ctx_t *esam = (nd_dl698_esam_ctx_t *)ctx;

#ifndef __arm__
    if ((esam == NULL) || (esam->instance == NULL) || (req == NULL)
        || (rsp == NULL) || (req->choice > ND_DL698_ESAM_SID)
        || ((req->choice == ND_DL698_ESAM_RN)
            ? ((req->out == NULL) && (req->capacity != 0u))
            : ((req->out == NULL) || (req->capacity == 0u)))
        || ((req->data == NULL) && (req->data_len != 0u))
        || ((req->rn == NULL) && (req->rn_len != 0u))
        || ((req->mac == NULL) && (req->mac_len != 0u))
        || ((req->attach == NULL) && (req->attach_len != 0u))) {
        return -1;
    }
#endif
    rsp->result = -1;
    if ((req->choice == ND_DL698_ESAM_RN)
        || (req->choice == ND_DL698_ESAM_RN_MAC)) {
        if (sg_store_rn(req, rsp) != 0) {
            return -1;
        }
    } else {
        rsp->rn_len = 0u;
    }
    if (req->choice == ND_DL698_ESAM_RN) {
        rsp->result = 1;
        rsp->apdu_len_add = req->rn_encoded_len;
        if (req->report_response != 0u) {
            return sg_verify_report_ack(esam, req, rsp);
        }
        return 0;
    }
    return sg_verify_chip(esam, req, rsp);
}

static int esam_report_sign(void *ctx, const nd_dl698_esam_sign_req_t *req,
                            nd_dl698_esam_sign_rsp_t *rsp)
{
    nd_dl698_esam_ctx_t *esam = (nd_dl698_esam_ctx_t *)ctx;
    uint8_t mac[ESAM_REPORT_RN_LEN];
    uint8_t ok;

#ifndef __arm__
    if ((esam == NULL) || (esam->instance == NULL) || (req == NULL)
        || (rsp == NULL) || (req->mac_out == NULL)
        || (req->mac_capacity < ESAM_MAC_LEN)) {
        return -1;
    }
#endif
    ok = (get_upreport_esam_rn_mac(esam->instance,
                                   (uint8_t *)(uintptr_t)req->data,
                                   req->data_len, mac) == 0u) ? 1u : 0u;
    if (ok != 0u) {
        memcpy(req->mac_out, mac, ESAM_MAC_LEN);
    }
    nd_secure_wipe(mac, sizeof(mac));
    rsp->result = (ok != 0u) ? 1 : -1;
    rsp->mac_len = (ok != 0u) ? ESAM_MAC_LEN : 0u;
    return 0;
}

static const nd_dl698_esam_port_t esam_port = {
    .verify = esam_verify,
    .encode = esam_encode,
    .report_sign = esam_report_sign,
};

const nd_dl698_esam_port_t *dl698_esam_port(void)
{
    return &esam_port;
}

/* -------------------------------------------------------------------------
 * Security mode lookup & allowlists (security_mode_map.h)
 * ------------------------------------------------------------------------- */

#define ND_SECURITY_OAD_BROADCAST_TIME 0x40007F00u

#define GET_PLAIN 0x8000u
#define GET_PLAIN_MAC 0x4000u
#define GET_CIPHER_MAC 0x1000u
#define SET_PLAIN 0x0800u
#define SET_PLAIN_MAC 0x0400u
#define SET_CIPHER 0x0200u
#define SET_CIPHER_MAC 0x0100u
#define ACTION_PLAIN 0x0080u
#define ACTION_PLAIN_MAC 0x0040u
#define ACTION_CIPHER 0x0020u
#define ACTION_CIPHER_MAC 0x0010u
#define PROXY_GET 0x0004u
#define PROXY_SET 0x0002u
#define PROXY_ACTION 0x0001u

#define SECURITY_DEFAULT_MODE \
    (GET_PLAIN_MAC | SET_CIPHER_MAC | ACTION_CIPHER_MAC)

static const uint16_t sg_security_mode_tbl[32][2] = {
    /* exact (0..25) */
    { 0x2015u, GET_PLAIN_MAC | SET_CIPHER_MAC | ACTION_PLAIN },
    { 0x202Cu, GET_PLAIN | PROXY_GET },
    { 0x202Fu, GET_PLAIN_MAC | SET_CIPHER_MAC | ACTION_PLAIN },
    { 0x4000u, GET_PLAIN | SET_CIPHER_MAC | ACTION_PLAIN | PROXY_GET },
    { 0x4001u, GET_PLAIN | SET_CIPHER_MAC | PROXY_GET },
    { 0x4002u, GET_PLAIN | SET_PLAIN_MAC | PROXY_GET },
    { 0x4003u, GET_PLAIN_MAC | SET_PLAIN_MAC },
    { 0x400Au, GET_PLAIN_MAC | SET_CIPHER_MAC },
    { 0x400Bu, GET_PLAIN_MAC | SET_CIPHER_MAC },
    { 0x401Cu, GET_PLAIN_MAC | SET_CIPHER_MAC },
    { 0x401Du, GET_PLAIN_MAC | SET_CIPHER_MAC },
    { 0x401Eu, GET_PLAIN_MAC | SET_CIPHER_MAC },
    { 0x4018u, GET_PLAIN_MAC },
    { 0x4019u, GET_PLAIN_MAC | SET_PLAIN_MAC },
    { 0x401Au, GET_PLAIN_MAC },
    { 0x401Bu, GET_PLAIN_MAC | SET_PLAIN_MAC },
    { 0x4111u, GET_PLAIN | SET_CIPHER_MAC | PROXY_GET },
    { 0x5000u, GET_PLAIN_MAC | SET_CIPHER_MAC | ACTION_PLAIN_MAC },
    { 0xF000u, GET_PLAIN | SET_CIPHER_MAC | ACTION_CIPHER_MAC },
    { 0xF001u, GET_PLAIN | SET_CIPHER | ACTION_CIPHER },
    { 0xF002u, GET_PLAIN | SET_PLAIN | ACTION_PLAIN },
    { 0xF100u, GET_PLAIN | SET_PLAIN_MAC | ACTION_CIPHER_MAC | PROXY_GET },
    { 0xF101u, GET_PLAIN | SET_CIPHER_MAC | ACTION_CIPHER | PROXY_GET },
    { 0xFFFEu, GET_CIPHER_MAC | SET_CIPHER_MAC | ACTION_CIPHER_MAC },
    { 0xFFFFu, GET_PLAIN | SET_PLAIN | ACTION_PLAIN },
    { 0x4500u, GET_PLAIN | SET_PLAIN | ACTION_PLAIN },
    /* high-byte (26..28) */
    { 0x60FFu, GET_PLAIN | SET_PLAIN | ACTION_PLAIN | PROXY_GET | PROXY_SET | PROXY_ACTION },
    { 0x70FFu, GET_PLAIN | ACTION_PLAIN | PROXY_GET | PROXY_ACTION },
    { 0xF2FFu, GET_PLAIN | SET_PLAIN | ACTION_PLAIN | PROXY_GET | PROXY_SET | PROXY_ACTION },
    /* high-nibble (29..31) */
    { 0x0FFFu, GET_PLAIN | PROXY_GET },
    { 0x1FFFu, GET_PLAIN_MAC },
    { 0x2FFFu, GET_PLAIN_MAC | ACTION_PLAIN_MAC },
};

uint16_t nd_security_mode_lookup(uint16_t oi)
{
    static const uint16_t masks[3] = { 0x0000u, 0x00FFu, 0x0FFFu };
    static const uint8_t bounds[4] = { 0u, 26u, 29u, 32u };
    uint8_t p;

    for (p = 0u; p < 3u; p++) {
        uint16_t key = (uint16_t)(oi | masks[p]);
        uint8_t i;
        for (i = bounds[p]; i < bounds[p + 1u]; i++) {
            if (sg_security_mode_tbl[i][0] == key) {
                return sg_security_mode_tbl[i][1];
            }
        }
    }
    return SECURITY_DEFAULT_MODE;
}

int nd_security_infrared_oad_allowed(uint32_t oad)
{
    static const uint16_t allowed_ois[5] = {
        0x202Cu, 0x4000u, 0x4001u, 0x4002u, 0x4111u,
    };
    uint16_t oi;
    uint8_t i;

    if ((uint8_t)(oad >> 8) != 0x02u) {
        return 0;
    }
    oi = (uint16_t)(oad >> 16);
    for (i = 0u; i < 5u; i++) {
        if (oi == allowed_ois[i]) {
            return 1;
        }
    }
    return 0;
}

int nd_security_plain_read_allowed(uint32_t oad)
{
    uint16_t oi = (uint16_t)(oad >> 16);

    if (((oi & 0xFF00u) == 0u) || (oi == 0xF100u)) {
        return 1;
    }
    return nd_security_infrared_oad_allowed(oad);
}

int nd_security_broadcast_time_rule(uint32_t oad,
                                    const nd_security_request_t *request)
{
    int cipher_sidmac;

    if ((request == NULL) || (oad != ND_SECURITY_OAD_BROADCAST_TIME)) {
        return ND_SECURITY_REQUEST_ALLOW;
    }
    cipher_sidmac = (request->security_choice == ND_SECURITY_CHOICE_CIPHER)
                    && (request->verification_choice == ND_SECURITY_AUTH_SID_MAC);
    if (request->sa_type == ND_SECURITY_SA_UNICAST) {
        return (request->connected && cipher_sidmac)
            ? ND_SECURITY_REQUEST_ALLOW
            : ND_SECURITY_REQUEST_REJECTED;
    }
    if (request->sa_type == ND_SECURITY_SA_BROADCAST) {
        return cipher_sidmac ? ND_SECURITY_REQUEST_ALLOW
                             : ND_SECURITY_REQUEST_SILENT;
    }
    return (request->sa_type == ND_SECURITY_SA_WILDCARD)
        ? ND_SECURITY_REQUEST_REJECTED
        : ND_SECURITY_REQUEST_SILENT;
}

/* -------------------------------------------------------------------------
 * DL/T 698 security policy port (nd_dl698_security_port_t)
 * ------------------------------------------------------------------------- */

static uint8_t sg_is_f100_bc(uint32_t oad)
{
    return (uint8_t)((oad == 0xF1000B00u) || (oad == 0xF1000C00u));
}

static int sg_plain_read_check(struct mbase_control_block_t *m,
                               uint8_t client_index, uint32_t oad)
{
#ifndef __arm__
    if (m == NULL) {
        return -1;
    }
#endif
    if ((0u == nd_mbase_AuthOn(m))
        || (true == sg_current_connect_status(m, client_index))) {
        return 1;
    }
    if ((1u == client_index) && (nd_mbase_term_auth_timeout(m) != 0u)) {
        return 1;
    }
    return nd_security_plain_read_allowed(oad) ? 1 : -1;
}

static int sg_security_mode_word_get(nd_dl698_security_ctx_t *ctx,
                                     uint32_t oad, uint8_t *tmp_buf)
{
    uint8_t flag = 0xFEu;
    uint16_t oi;
    uint8_t count;
    uint8_t i;

    if (dl698_parameter_read(ctx->parameter, DL698_PARAM_SECURITY_MODE_EN,
                             &flag, 1u) != 0) {
        return (flag == 0xFFu) ? 0xFFFF : -1;
    }
    if (flag != 1u) {
        return 0xFFFF;
    }

    oi = (uint16_t)(oad >> 16);
    tmp_buf[0] = 0xFEu;
    if (dl698_parameter_read(ctx->parameter, DL698_PARAM_SECURITY_MODE_EXDATA,
                             tmp_buf, SecurityMode_EXData_LEN) != 0) {
        if (tmp_buf[0] != 0xFFu) {
            return -1;
        }
    } else {
        count = tmp_buf[0];
        if ((count != 0u)
            && (count <= (uint8_t)((SecurityMode_EXData_LEN - 1) / 4))) {
            uint8_t *p = tmp_buf + 1;
            for (i = 0u; i < count; i++, p += 4) {
                if (buf_to_uint16_lsb(p) == oi) {
                    return (int)buf_to_uint16_lsb(p + 2);
                }
            }
        }
    }
    return (int)nd_security_mode_lookup(oi);
}

static int sg_infrared_auth_check(nd_dl698_security_ctx_t *ctx,
                                  const nd_dl698_security_access_t *access,
                                  struct mbase_control_block_t *m)
{
    if ((!access->channel_is_ir)
        || (nd_mbase_infrared_auth_timeout(m) != 0u)
        || (access->oad == 0x80008300u)) {
        return ND_DL698_SEC_ALLOW;
    }
    if (access->cmd == 1u) {
        return ND_DL698_SEC_DENY_AUTH_FAILED;
    }
    if (access->cmd == 2u) {
        if ((nd_wire_power_to_semantic(
                 ((stategrid_context_t *)ctx->instance)->ac_power_status)
             == ND_POWER_ON)
            && sg_is_f100_bc(access->oad)) {
            return ND_DL698_SEC_ALLOW;
        }
        return ND_DL698_SEC_DENY_AUTH_FAILED;
    }
    if (((access->oad & 0xF0000000u) == 0u)
        || nd_security_infrared_oad_allowed(access->oad)) {
        return ND_DL698_SEC_ALLOW;
    }
    return ND_DL698_SEC_DENY_RW;
}

static int sg_mode_check_base(nd_dl698_security_ctx_t *ctx,
                              const nd_dl698_security_access_t *access,
                              struct mbase_control_block_t *m)
{
    uint32_t oad = access->oad;
    int mode_word;
    int ret;

    if (access->channel_is_ir) {
        if (access->client_index == 1u) {
            return ND_DL698_SEC_DENY_RW;
        }
        if ((nd_mbase_infrared_auth_timeout(m) == 0u) || sg_is_f100_bc(oad)) {
            return ND_DL698_SEC_ALLOW;
        }
    }
    if ((oad == 0x80008300u) || (oad == 0x20157F00u)
        || ((access->cmd == 0u) && ((uint16_t)(oad >> 16) == 0xF100u))) {
        return ND_DL698_SEC_ALLOW;
    }

    mode_word = sg_security_mode_word_get(ctx, oad, access->scratch);
    if (mode_word < 0) {
        return ND_DL698_SEC_DENY_AUTH;
    }
    if (mode_word == 0xFFFF) {
        return ND_DL698_SEC_ALLOW;
    }
    if ((access->security_choice == 0xFFu)
        && (access->cmd != ND_SECURITY_CMD_GET)
        && sg_is_f100_bc(oad)) {
        return ND_DL698_SEC_ALLOW;
    }

    ret = nd_security_mode_check((uint16_t)mode_word, access->cmd,
                                 access->security_choice,
                                 access->verification_choice);
    if (ret == ND_SECURITY_NEED_PLAIN_CHECK) {
        return (sg_plain_read_check(m, access->client_index, oad) >= 0)
            ? ND_DL698_SEC_ALLOW
            : ND_DL698_SEC_DENY_AUTH;
    }
    return (ret == ND_SECURITY_DENY_AUTH)
        ? ND_DL698_SEC_DENY_AUTH
        : ND_DL698_SEC_ALLOW;
}

static int mode_check(void *ctx, const nd_dl698_security_access_t *access)
{
    nd_dl698_security_ctx_t *security = (nd_dl698_security_ctx_t *)ctx;
    struct mbase_control_block_t *m = sg_mbase(security->instance);
    int result;

    if (nd_mbase_factor_mode(m) == true) {
        return ND_DL698_SEC_ALLOW;
    }
    result = sg_mode_check_base(security, access, m);
    if (result < 0) {
        return result;
    }
    return sg_infrared_auth_check(security, access, m);
}

static int request_check(void *ctx, const nd_dl698_security_req_t *req)
{
    nd_dl698_security_ctx_t *security = (nd_dl698_security_ctx_t *)ctx;
    struct mbase_control_block_t *m = sg_mbase(security->instance);
    nd_security_request_t request;
    int result;

    request.plain_read_allowed = 0u;
    request.any_connected = 0u;
    request.security_choice = req->security_choice;
    request.verification_choice = req->verification_choice;
    request.client_index = req->client_index;
    request.sa_type = req->sa_type;
    request.channel_is_ir = req->channel_is_ir;
    request.connected = sg_current_connect_status(m, req->client_index);
    request.auth_on = (uint8_t)nd_mbase_AuthOn(m);
    request.term_auth_timeout = (uint8_t)(nd_mbase_term_auth_timeout(m) != 0u);
    request.infrared_auth_timeout = (uint8_t)(nd_mbase_infrared_auth_timeout(m) != 0u);
    request.report_response = req->report_response;
    request.get_request = req->get_request;

    if ((request.security_choice == ND_SECURITY_CHOICE_PLAIN)
        && (request.verification_choice == ND_SECURITY_AUTH_RN)
        && request.get_request) {
        request.plain_read_allowed =
            (uint8_t)(sg_plain_read_check(m, req->client_index, req->oad) > 0);
        request.any_connected =
            (uint8_t)(sg_current_connect_status(m, 0u)
                      || sg_current_connect_status(m, 1u));
    }

    result = nd_security_request_check(&request);
    if (result == ND_SECURITY_REQUEST_ALLOW) {
        result = nd_security_broadcast_time_rule(req->oad, &request);
    }
    if (result == ND_SECURITY_REQUEST_ALLOW) {
        return ND_DL698_SEC_ALLOW;
    }
    if (result == ND_SECURITY_REQUEST_SILENT) {
        return ND_DL698_SEC_SILENT;
    }
    return (result == ND_SECURITY_REQUEST_REJECTED)
        ? ND_DL698_SEC_DENY_RW
        : ND_DL698_SEC_DENY_OTHER;
}

static const nd_dl698_security_port_t security_port = {
    .mode_check = mode_check,
    .request_check = request_check,
};

const nd_dl698_security_port_t *dl698_security_port(void)
{
    return &security_port;
}

/* -------------------------------------------------------------------------
 * DL/T 698 CONNECT security port (nd_dl698_connect_security_port_t)
 * ------------------------------------------------------------------------- */

static nd_dl698_connect_status_t connect_password_check(
    void *ctx, const nd_dl698_connect_password_t *req)
{
    nd_dl698_connect_ctx_t *connect = (nd_dl698_connect_ctx_t *)ctx;
    uint8_t stored[8] = { 0 };
    uint8_t all_ff = 0xFFu;
    uint8_t i;
    nd_dl698_connect_status_t status = ND_DL698_CONNECT_BAD_PASSWORD;

#ifdef __arm__
    if (req->password.len != sizeof(stored)) {
        return status;
    }
#else
    if ((connect == NULL) || (connect->parameter == NULL) || (req == NULL)
        || (req->password.ptr == NULL)
        || (req->password.len != sizeof(stored))) {
        return status;
    }
#endif
    if (dl698_parameter_read(connect->parameter, DL698_PARAM_CONNECT_PASSWORD,
                             stored, sizeof(stored)) == 0) {
        for (i = 0u; i < sizeof(stored); i++) {
            all_ff &= stored[i];
        }
        if ((all_ff != 0xFFu)
            && nd_consttime_eq(req->password.ptr, stored, sizeof(stored))) {
            status = ND_DL698_CONNECT_OK;
        }
    }
    nd_secure_wipe(stored, sizeof(stored));
    return status;
}

static nd_dl698_connect_status_t connect_symmetry_consult(
    void *ctx, const nd_dl698_connect_symmetry_t *req)
{
    nd_dl698_connect_ctx_t *connect = (nd_dl698_connect_ctx_t *)ctx;

    uint16_t need = (req != NULL && req->from_terminal == 1u)
                        ? (64u + ESAM_MAC_LEN)
                        : (48u + ESAM_MAC_LEN);

#ifdef __arm__
    if ((req->body_len < 37u) || (req->rn_capacity < req->body_len)
        || (req->rn_capacity < need)) {
        return ND_DL698_CONNECT_NO_KEY;
    }
#else
    if ((connect == NULL) || (connect->instance == NULL) || (req == NULL)
        || (req->body == NULL) || (req->rn_out == NULL)
        || (req->body_len < 37u) || (req->rn_capacity < req->body_len)
        || (req->rn_capacity < need)) {
        return ND_DL698_CONNECT_NO_KEY;
    }
#endif
    memcpy(req->rn_out, req->body, req->body_len);
    return (esam_consult_key(connect->instance, req->from_terminal,
                             req->rn_out) > 0)
        ? ND_DL698_CONNECT_OK
        : ND_DL698_CONNECT_NO_KEY;
}

static nd_dl698_connect_status_t connect_esam_session_info(
    void *ctx, const nd_dl698_connect_info_t *req, uint32_t *timeout_seconds)
{
    nd_dl698_connect_ctx_t *connect = (nd_dl698_connect_ctx_t *)ctx;

#ifndef __arm__
    if ((connect == NULL) || (connect->instance == NULL) || (req == NULL)
        || (req->info == NULL) || (req->info_capacity < 4u)
        || (timeout_seconds == NULL)) {
        return ND_DL698_CONNECT_ESAM_INFO_ERROR;
    }
#endif
    if (read_esam_info(connect->instance, req->info, req->info_capacity,
                       (uint8_t)(req->client_index ? 20u : 5u)) < 4) {
        return ND_DL698_CONNECT_ESAM_INFO_ERROR;
    }
    *timeout_seconds = 60u * buf_to_uint32_msb(req->info);
    return ND_DL698_CONNECT_OK;
}

static const nd_dl698_connect_security_port_t connect_port = {
    .password_check = connect_password_check,
    .symmetry_consult = connect_symmetry_consult,
    .esam_session_info = connect_esam_session_info,
};

const nd_dl698_connect_security_port_t *dl698_connect_security_port(void)
{
    return &connect_port;
}

/* Link-time seams for zero-vtable security/esam/connect dispatch. */
#ifdef __arm__
int nd698_arm_security_request_check(const nd698_request_t *req,
                                     const nd698_security_wire_t *wire)
{
    struct mbase_control_block_t *m = sg_mbase(stategrid_arm_ctx());
    nd_security_request_t sreq;
    uint32_t oad;
    uint8_t raw_sa = (uint8_t)((req->header.sa >> 6) & 3u);
    int result;

    if (wire->data.len < 7u) {
        return DAR_OTHERS_ERROR;
    }
    oad = buf_to_uint32_msb((uint8_t *)(uintptr_t)(wire->data.ptr + 3));
    sreq.plain_read_allowed = 0u;
    sreq.any_connected = 0u;
    sreq.security_choice = (wire->raw_choice <= 1u)
        ? wire->raw_choice : (uint8_t)ND_SECURITY_CHOICE_NONE;
    sreq.verification_choice = (wire->raw_verification <= 2u)
        ? wire->raw_verification : (uint8_t)ND_SECURITY_AUTH_SID;
    sreq.client_index = req->client_index;
    sreq.sa_type = (uint8_t)(((uint32_t)raw_sa - 1u <= 2u)
                             ? raw_sa : ND_SECURITY_SA_UNICAST);
    sreq.channel_is_ir = (uint8_t)(req->channel == ND698_CHL_IR);
    sreq.connected = sg_current_connect_status(m, req->client_index);
    sreq.auth_on = (uint8_t)nd_mbase_AuthOn(m);
    sreq.term_auth_timeout = (uint8_t)(nd_mbase_term_auth_timeout(m) != 0u);
    sreq.infrared_auth_timeout = (uint8_t)(nd_mbase_infrared_auth_timeout(m) != 0u);
    sreq.report_response = (uint8_t)((req->service == ND698_SVC_SECURITY_RESPONSE)
                                     && (wire->data.ptr[0] == ND698_SVC_REPORT_RESPONSE));
    sreq.get_request = (uint8_t)(wire->data.ptr[0] == ND698_SVC_GET_REQUEST);
    if ((sreq.security_choice == ND_SECURITY_CHOICE_PLAIN)
        && (sreq.verification_choice == ND_SECURITY_AUTH_RN)
        && sreq.get_request) {
        sreq.plain_read_allowed =
            (uint8_t)(sg_plain_read_check(m, req->client_index, oad) > 0);
        sreq.any_connected =
            (uint8_t)(sg_current_connect_status(m, 0u)
                      || sg_current_connect_status(m, 1u));
    }
    result = nd_security_request_check(&sreq);
    if (result == ND_SECURITY_REQUEST_ALLOW) {
        result = nd_security_broadcast_time_rule(oad, &sreq);
    }
    if (result == ND_SECURITY_REQUEST_ALLOW) {
        return 0;
    }
    if (result == ND_SECURITY_REQUEST_SILENT) {
        return -1;
    }
    return (result == ND_SECURITY_REQUEST_REJECTED)
        ? DAR_RW_REJECT : DAR_OTHERS_ERROR;
}

int nd698_arm_esam_verify(const nd698_esam_fields_t *fields,
                          nd_mut_span_t *data, uint8_t *rn_store,
                          uint16_t *out_lens)
{
    stategrid_context_t *instance = stategrid_arm_ctx();
    sg_xchg_t x;
    uint8_t mac_tmp[ESAM_MAC_LEN];
    uint8_t choice = fields->choice;
    uint8_t is_rn_mac = (choice == ND_DL698_ESAM_RN_MAC) ? 1u : 0u;
    uint8_t is_sid_mac = (choice == ND_DL698_ESAM_SID_MAC) ? 1u : 0u;
    uint16_t out_len = 0u;
    int ok = 0;

    out_lens[0] = 0u;
    out_lens[1] = 0u;
    out_lens[2] = 0u;

    if ((choice == ND_DL698_ESAM_RN) || (is_rn_mac != 0u)) {
        uint16_t stored = SG_MIN(fields->rn.len, 16u);
        if (stored != 0u) {
            memcpy(rn_store, fields->rn.ptr, stored);
        }
        out_lens[1] = stored;
    }
    if (choice == ND_DL698_ESAM_RN) {
        out_lens[2] = fields->rn_encoded_len;
        if (fields->report_response != 0u) {
            if (fields->rn.len < (ESAM_MAC_LEN + 1u)) {
                goto reject_err;
            }
            sg_xchg_init_cache(instance, &x);
            memcpy(x.buf, nd_mbase_report_random_data(sg_mbase(instance)),
                   ESAM_REPORT_RANDOM_LEN);
            memset(x.buf + ESAM_REPORT_RANDOM_LEN, 0, ESAM_MAC_LEN);
            x.len = ESAM_REPORT_RN_LEN;
            sg_stage(&x, data->ptr, data->len);
            sg_stage(&x, fields->rn.ptr + 1, ESAM_MAC_LEN);
            if (sg_xchg_run(instance, 0x81400E80u, &x) != 0) {
                nd_secure_wipe(rn_store, 16u);
                return -1;
            }
        }
        return 0;
    }
    if (((is_rn_mac | is_sid_mac) != 0u) && (fields->mac.len > 0xFFu)) {
        goto reject_err;
    }
    sg_xchg_init_cache(instance, &x);
    if (is_rn_mac != 0u) {
        uint8_t cmd = (fields->raw_security_choice == ND_SECURITY_CHOICE_PLAIN)
            ? 1u : 3u;
        sg_stage(&x, fields->rn.ptr, fields->rn.len);
        sg_stage(&x, data->ptr, data->len);
        if (sg_xchg_run(instance, sg_rn_sid_head(0u, cmd, 0u), &x) == 0) {
            int n;
            x.len = SG_MIN(data->cap, x.len);
            n = sg_split_resp(instance, cmd, &x, data->ptr, mac_tmp);
            if (n >= 0) {
                out_len = (cmd == 1u) ? 0u : (uint16_t)n;
                ok = (fields->mac.len == ESAM_MAC_LEN)
                     && nd_consttime_eq(mac_tmp, fields->mac.ptr, ESAM_MAC_LEN);
            }
        }
    } else {
        sg_stage_att(&x, fields->attach.ptr, fields->attach.len);
        sg_stage(&x, data->ptr, data->len);
        if (is_sid_mac != 0u) {
            sg_stage(&x, fields->mac.ptr, fields->mac.len);
        }
        sg_att_finish(&x, fields->attach.ptr, fields->attach.len);
        if (sg_xchg_run(instance, __builtin_bswap32(fields->sid), &x) == 0) {
            out_len = sg_copy_out(&x, data->ptr, data->cap);
            ok = 1;
        }
    }
    if ((!ok) || (out_len > data->cap)) {
        nd_secure_wipe(data->ptr, data->cap);
        nd_secure_wipe(mac_tmp, sizeof(mac_tmp));
        goto reject_err;
    }
    out_lens[0] = out_len;
    out_lens[2] = (is_rn_mac != 0u)
        ? (uint16_t)(fields->rn_encoded_len + fields->mac_encoded_len)
        : (uint16_t)(4u + fields->attach_encoded_len
                     + (is_sid_mac ? fields->mac_encoded_len : 0u));
    return 0;
reject_err:
    nd_secure_wipe(rn_store, 16u);
    return 1;
}

int nd698_arm_esam_encode(nd_mut_span_t *apdu,
                          const nd698_esam_fields_t *fields,
                          const nd_span_t *rn, uint16_t *data_len)
{
    stategrid_context_t *instance = stategrid_arm_ctx();
    sg_xchg_t x;
    uint8_t mac_tmp[ESAM_MAC_LEN];
    uint8_t ver = (fields->raw_verification <= 2u)
        ? fields->raw_verification : (uint8_t)ND_SECURITY_AUTH_SID;
    uint8_t sid = ((ver & 1u) == (unsigned)(ver >> 1)) ? 1u : 0u;
    uint8_t cmd;
    uint16_t cap, protected_len, length;
    int n;

    {
        uint32_t extra = (sid == 0u)
            ? rn->len
            : (((fields->from_terminal != 0u) && (ver == ND_SECURITY_AUTH_SID_MAC))
                   ? 6u : 0u);
        if ((uint32_t)apdu->len + extra > cache_max) {
            return -1;
        }
    }
    cmd = k_enc_cmd[(fields->raw_security_choice <= 1u)
                        ? fields->raw_security_choice : 2u][ver];
    if ((cmd < 1u) || (cmd > 3u)) {
        goto fail;
    }
    sg_xchg_init_cache(instance, &x);
    if (sid == 0u) {
        sg_stage(&x, rn->ptr, rn->len);
    }
    sg_stage(&x, apdu->ptr, apdu->len);
    if ((sid != 0u) && (fields->from_terminal == 1u) && (cmd != 2u)) {
        if ((apdu->ptr == NULL)
            || (sg_stage_term_hdr(&x, cmd, apdu->len) < 0)) {
            goto fail;
        }
    }
    if (sg_xchg_run(instance, sg_rn_sid_head(sid, cmd, fields->from_terminal),
                    &x) < 0) {
        goto fail;
    }
    cap = SG_MIN(apdu->cap, 1988u);
    x.len = (cap == 0u) ? x.len : SG_MIN(cap, x.len);
    if (x.len > apdu->cap) {
        goto fail;
    }
    n = sg_split_resp(instance, (uint8_t)((sid << 4) | cmd), &x, apdu->ptr,
                      mac_tmp);
    if (n < 0) {
        goto fail;
    }
    if (cmd != 2u) {
        protected_len = ((uint16_t)n > apdu->len) ? (uint16_t)n : apdu->len;
        length = 7u;
        if ((uint32_t)protected_len + length > apdu->cap) {
            return -1;
        }
        apdu->ptr[protected_len] = 0x01;
        apdu->ptr[protected_len + 1] = 0x00;
        apdu->ptr[protected_len + 2] = 0x04;
        memcpy(apdu->ptr + protected_len + 3, mac_tmp, 4);
    } else {
        protected_len = (uint16_t)n;
        length = 1u;
        if ((uint32_t)protected_len + length > apdu->cap) {
            return -1;
        }
        apdu->ptr[protected_len] = 0x00;
    }
    *data_len = protected_len;
    return (int)(protected_len + length);
fail:
    nd_secure_wipe(mac_tmp, sizeof(mac_tmp));
    nd_secure_wipe(apdu->ptr, apdu->cap);
    return -1;
}

int nd698_link_security_request_check(void *ctx, const nd_dl698_security_req_t *req)
{ nd_dl698_security_ctx_t s = { ctx, ctx }; return request_check(&s, req); }

int nd698_link_security_mode_check(void *ctx, const nd_dl698_security_access_t *access)
{ nd_dl698_security_ctx_t s = { ctx, ctx }; return mode_check(&s, access); }

int nd698_link_esam_verify(void *ctx, const nd_dl698_esam_verify_req_t *req,
                           nd_dl698_esam_verify_rsp_t *rsp)
{ nd_dl698_esam_ctx_t e = { ctx }; return esam_verify(&e, req, rsp); }

int nd698_link_esam_encode(void *ctx, const nd_dl698_esam_encode_req_t *req,
                           nd_dl698_esam_encode_rsp_t *rsp)
{ nd_dl698_esam_ctx_t e = { ctx }; return esam_encode(&e, req, rsp); }

int nd698_link_esam_report_sign(void *ctx, const nd_dl698_esam_sign_req_t *req,
                                nd_dl698_esam_sign_rsp_t *rsp)
{ nd_dl698_esam_ctx_t e = { ctx }; return esam_report_sign(&e, req, rsp); }

nd_dl698_connect_status_t nd698_link_connect_password_check(
    void *ctx, const nd_dl698_connect_password_t *req)
{ nd_dl698_connect_ctx_t c = { ctx, ctx }; return connect_password_check(&c, req); }

nd_dl698_connect_status_t nd698_link_connect_symmetry_consult(
    void *ctx, const nd_dl698_connect_symmetry_t *req)
{ nd_dl698_connect_ctx_t c = { ctx, ctx }; return connect_symmetry_consult(&c, req); }

nd_dl698_connect_status_t nd698_link_connect_esam_session_info(
    void *ctx, const nd_dl698_connect_info_t *req, uint32_t *timeout_seconds)
{ nd_dl698_connect_ctx_t c = { ctx, ctx }; return connect_esam_session_info(&c, req, timeout_seconds); }
#else
int nd698_link_security_request_check(void *ctx, const nd_dl698_security_req_t *req)
{ return request_check(ctx, req); }

int nd698_link_security_mode_check(void *ctx, const nd_dl698_security_access_t *access)
{ return mode_check(ctx, access); }

int nd698_link_esam_verify(void *ctx, const nd_dl698_esam_verify_req_t *req,
                           nd_dl698_esam_verify_rsp_t *rsp)
{ return esam_verify(ctx, req, rsp); }

int nd698_link_esam_encode(void *ctx, const nd_dl698_esam_encode_req_t *req,
                           nd_dl698_esam_encode_rsp_t *rsp)
{ return esam_encode(ctx, req, rsp); }

int nd698_link_esam_report_sign(void *ctx, const nd_dl698_esam_sign_req_t *req,
                                nd_dl698_esam_sign_rsp_t *rsp)
{ return esam_report_sign(ctx, req, rsp); }

nd_dl698_connect_status_t nd698_link_connect_password_check(
    void *ctx, const nd_dl698_connect_password_t *req)
{ return connect_password_check(ctx, req); }

nd_dl698_connect_status_t nd698_link_connect_symmetry_consult(
    void *ctx, const nd_dl698_connect_symmetry_t *req)
{ return connect_symmetry_consult(ctx, req); }

nd_dl698_connect_status_t nd698_link_connect_esam_session_info(
    void *ctx, const nd_dl698_connect_info_t *req, uint32_t *timeout_seconds)
{ return connect_esam_session_info(ctx, req, timeout_seconds); }
#endif
