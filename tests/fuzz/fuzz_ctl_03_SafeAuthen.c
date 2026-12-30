/* libFuzzer target: DL/T 645 security decode, password judge and safe
 * authentication dispatch with bounded ESAM/resource stubs. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "components/core/ports/resource_access.h"
#include "components/protocol/dl645/nd645_types.h"
#include "components/protocol/dl698/fr_698_esam.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/include/nd_sg645_record.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "targets/metering/stategrid_single/protocol645/ctl_03_SafeAuthen.h"
#include "targets/metering/stategrid_single/protocol645/dl645_policy.h"

static struct mbase_control_block_t fake_mb;
static uint8_t fake_mem[4096];
static uint8_t fake_ctx[64];

struct mbase_control_block_t *nd_mb_mbase(void *instance)
{
    (void)instance;
    return &fake_mb;
}

int nd_mb_valid(void *instance)
{
    (void)instance;
    return 1;
}

uint8_t nd645_cmp_password(void *instance, const uint8_t entered[4])
{
    (void)instance;
    return entered[0] & 1u;
}

int response_x_byte_err_645(uint8_t *p_tx, uint16_t err, uint8_t errLen,
                            uint8_t *tx_len)
{
    (void)err;
    if (p_tx != NULL && tx_len != NULL) {
        p_tx[0] = (uint8_t)errLen;
        *tx_len = errLen;
    }
    return 0;
}

int trigger_MeterWr645_record(void *instance, uint32_t DI645, uint8_t tag)
{
    (void)instance;
    (void)DI645;
    (void)tag;
    return 0;
}

int MeterWr645_obj_list_clear(void *instance, void *task, void *mesg)
{
    (void)instance;
    (void)task;
    (void)mesg;
    return 0;
}

static int copy_mem(uint8_t *buf, uint16_t len)
{
    if (buf == NULL || len == 0u) {
        return 0;
    }
    memset(buf, 0x5A, len);
    return (int)len;
}

int read_esam_data(void *instance, uint32_t addr, uint8_t *buf, uint16_t len)
{
    (void)instance;
    (void)addr;
    return copy_mem(buf, len);
}

int write_esam(void *instance, uint32_t addr, uint8_t *buf, uint16_t len)
{
    (void)instance;
    (void)addr;
    return copy_mem(buf, len);
}

int read_esam_no(void *instance, uint8_t *esam_info, uint16_t capacity)
{
    (void)instance;
    return copy_mem(esam_info, capacity);
}

int read_esam_random(void *instance, uint8_t read_num, uint8_t *read_buf)
{
    (void)instance;
    return copy_mem(read_buf, read_num);
}

int read_esam_serial_number(void *instance, uint8_t *read_buf)
{
    (void)instance;
    return copy_mem(read_buf, 8u);
}

static int16_t copy_fake(uint8_t *buf, uint16_t len)
{
    if (buf != NULL && len != 0u) {
        if (len > sizeof(fake_mem)) {
            return -1;
        }
        memcpy(buf, fake_mem, len);
    }
    return (int16_t)len;
}

int16_t nd_get_index_port(void *ctx, uint32_t index, uint8_t *buf,
                          uint16_t size)
{
    (void)ctx;
    (void)index;
    return copy_fake(buf, size);
}

int16_t nd_set_index_port(void *ctx, uint32_t index, uint8_t *buf,
                          uint16_t size)
{
    (void)ctx;
    (void)index;
    if (buf != NULL && size != 0u) {
        if (size > sizeof(fake_mem)) {
            return -1;
        }
        memcpy(fake_mem, buf, size);
    }
    return (int16_t)size;
}

int16_t nd_get_index_e2p_port(void *ctx, uint8_t *buf, uint8_t block_name,
                              uint16_t id, uint16_t len)
{
    (void)ctx;
    (void)block_name;
    (void)id;
    return copy_fake(buf, len);
}

int16_t nd_set_index_e2p_port(void *ctx, uint8_t *buf, uint8_t block_name,
                              uint16_t id, uint16_t len)
{
    (void)ctx;
    (void)block_name;
    (void)id;
    if (buf != NULL && len != 0u) {
        if (len > sizeof(fake_mem)) {
            return -1;
        }
        memcpy(fake_mem, buf, len);
    }
    return (int16_t)len;
}

int16_t sg_param_read(void *ctx, uint16_t param_id, void *buf, uint16_t len)
{
    (void)ctx;
    (void)param_id;
    return copy_fake((uint8_t *)buf, len);
}

int16_t sg_param_write(void *ctx, uint16_t param_id, const void *buf,
                       uint16_t len)
{
    (void)param_id;
    return nd_set_index_port(ctx, 0u, (uint8_t *)(uintptr_t)buf, len);
}

int16_t sg_param1_io(void *ctx, uint16_t param_id, void *buf, uint16_t len,
                     uint8_t is_write)
{
    (void)param_id;
    return is_write ? nd_set_index_port(ctx, 0u, (uint8_t *)buf, len)
                    : nd_get_index_port(ctx, 0u, (uint8_t *)buf, len);
}

int16_t sg_ee_region_io(void *ctx, uint8_t region, uint16_t off, void *buf,
                        uint16_t len, uint8_t is_write)
{
    (void)region;
    (void)off;
    return is_write ? nd_set_index_port(ctx, 0u, (uint8_t *)buf, len)
                    : nd_get_index_port(ctx, 0u, (uint8_t *)buf, len);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static const uint8_t ctrls[] = { 0x14u, 0x1Au, 0x19u, 0x1Bu, 0x1Cu };
    static const uint8_t pass[] = { 0x02u, 0x04u, 0x98u, 0x99u };
    struct context_645_t ctx;
    uint8_t rx[300];
    uint8_t tx[300];
    size_t copy_len;

    if (size < 4u) {
        return 0;
    }
    memset(&fake_mb, 0, sizeof(fake_mb));
    memset(fake_mem, 0, sizeof(fake_mem));
    memset(rx, 0, sizeof(rx));
    memset(tx, 0, sizeof(tx));
    memset(&ctx, 0, sizeof(ctx));
    nd_mbase_auth_timeout_645(&fake_mb) = data[1];
    nd_mbase_infrared_auth_timeout(&fake_mb) = data[2];
    nd_mbase_factor_mode(&fake_mb) = (data[3] & 1u) != 0u;
    nd_mbase_mac_suspend_state(&fake_mb) = (data[3] & 2u) != 0u;
    nd_mbase_metertype(&fake_mb) = (uint16_t)data[2];
    ctx.ctrl = ctrls[data[0] % (sizeof(ctrls) / sizeof(ctrls[0]))];
    ctx.password[0] = pass[data[1] % (sizeof(pass) / sizeof(pass[0]))];
    ctx.channel = (uint8_t)(data[2] & 3u);
    ctx.SA = (uint8_t)(data[3] & 3u);
    copy_len = size < 250u ? size : 250u;
    ctx.apdu_rx_len = (uint16_t)copy_len;
    memcpy(rx + 4u, data, copy_len);
    {
        uint8_t decode_len = 0u;
        (void)security_decode_645(fake_ctx, rx + 4u, tx, &decode_len, &ctx);
    }
    memset(&ctx, 0, sizeof(ctx));
    ctx.ctrl = ctrls[data[0] % (sizeof(ctrls) / sizeof(ctrls[0]))];
    ctx.password[0] = pass[data[1] % (sizeof(pass) / sizeof(pass[0]))];
    ctx.channel = (uint8_t)(data[2] & 3u);
    ctx.SA = (uint8_t)(data[3] & 3u);
    ctx.apdu_rx_len = (uint16_t)copy_len;
    {
        uint8_t tx_len = 0u;
        (void)security_judge_645(fake_ctx, rx + 4u, tx, &tx_len, &ctx);
        (void)safe_Authen03_645(fake_ctx, rx + 4u, tx, &tx_len, &ctx);
    }
    return 0;
}
