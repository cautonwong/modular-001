#include "targets/metering/stategrid_single/protocol645/upgrade_645_97.h"

#include <string.h>

#include "components/core/ports/resource_access.h"
#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/include/gs_record.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "components/protocol/dl645/nd645_types.h"
#include "target.h"
#include "targets/metering/stategrid_single/app/app_entry.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"

const struct mode_frame_len_t CODE mode_frame[] = {
    { mode_01, 128 }, { mode_02, 196 }, { mode_03, 128 },
    { mode_81, 128 }, { mode_82, 196 }, { mode_83, 128 },
};

uint8_t upgrade_mode_judge(const uint8_t mode)
{
    uint8_t low = (uint8_t)(mode & 0x7Fu);

    return (uint8_t)(low - 1u) <= 2u
        ? (uint8_t)(low - 1u + ((mode & 0x80u) ? 3u : 0u)) : 0xff;
}

static uint8_t get_UPmode_len(const uint8_t mode, uint8_t *len)
{
    uint8_t low = (uint8_t)(mode & 0x7Fu);
    if (low < 1u || low > 3u) return 0;
    *len = (low == 2u) ? 196u : 128u;
    return 1;
}

#if (UPGRADE_MODE == UPGRADE_MODE_LOCAL)
static uint8_t clear_image_data(void *instance)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    uint8_t buf = 0xFF;
    nd_set_offset_flash_port(port, IMAGE_DATA_ID_BLOCK, 0, &buf, 1, 1);
    return 1;
}
#endif

static uint8_t write_state_port(void *port, const struct image_transfer_state_t *st)
{ return sg_param1_io(port, IMAGE_PARA_ID, (void *)st, sizeof(*st), 1) >= 0; }
static uint8_t set_image_state_port(void *port, const uint8_t state, struct image_transfer_state_t *st)
{
    if (state != st->transfer_enable) {
        st->transfer_enable = state;
        return write_state_port(port, st);
    }
    return 1;
}
uint8_t set_image_state(void *instance, const uint8_t state, struct image_transfer_state_t *st)
{ return set_image_state_port(stategrid_resource_port((stategrid_context_t *)instance), state, st); }
static uint8_t read_state_port(void *port, struct image_transfer_state_t *st)
{
    memset(st, 0, sizeof(*st));
    return sg_param1_io(port, IMAGE_PARA_ID, st, sizeof(*st), 0) >= 0;
}
static uint8_t read_state(void *instance, struct image_transfer_state_t *st)
{ return read_state_port(stategrid_resource_port((stategrid_context_t *)instance), st); }
static uint8_t write_state(void *instance, const struct image_transfer_state_t *st)
{ return write_state_port(stategrid_resource_port((stategrid_context_t *)instance), st); }

static __attribute__((noinline)) uint8_t reset_image_state(void *instance,
                                                           uint8_t enable)
{
    struct image_transfer_state_t st = { 0 };
    st.transfer_enable = enable;
    nd_mbase_UpGrade_CheckFlag(nd_mb_mbase(instance)) = 0;
    return write_state(instance, &st);
}

static uint8_t process_id_0xcb50(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                                 uint8_t *tx_len, struct context_645_t *ctx)
{
    (void)ctx;
    if (p_rx[4] != 1) return 0;
    if (!reset_image_state(instance, transfer_initiated)) return 0;
    p_tx[0] = transfer_initiated;
    *tx_len = 1;
    return 1;
}

uint8_t get_imange_transfer_para(void *instance, uint8_t *buff,
                                 const uint8_t len, const uint8_t offset)
{
    struct image_transfer_state_t st;
    if (!read_state(instance, &st)) return 0;
    memset(buff, 0, len);
    uint16_t n = (uint16_t)len;
    if ((uint16_t)offset < sizeof(st)) {
        if (n > sizeof(st) - offset) n = (uint16_t)(sizeof(st) - offset);
        memcpy(buff, (uint8_t *)&st + offset, n);
    }
    return 1;
}

static uint8_t process_id_0xcb51(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                                 uint8_t *tx_len, struct context_645_t *ctx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct image_transfer_state_t st;
    (void)ctx;
    uint8_t pdata = p_rx[4], flen;
    if (!get_UPmode_len(pdata, &flen)) return 0;
    if (!read_state_port(port, &st) || st.transfer_enable < transfer_initiated) return 0;
    st.block_size = flen;
    st.transfer_mode = pdata;
    st.transfer_enable = transfer_set_mode;
    if (!write_state_port(port, &st)) return 0;
    p_tx[0] = st.transfer_mode;
    *tx_len = 1;
    return 1;
}

static uint8_t process_id_0xcb53(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                                 uint8_t *tx_len, struct context_645_t *ctx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    struct image_transfer_state_t st;
    (void)p_tx;
    nd_mbase_UpGrade_max_block_count(m) = 0;
    nd_rslice_t rx = nd_rslice_make(p_rx, ctx->apdu_rx_len); if (nd_rslice_consume(&rx, 4u) < 0 || rx.len < 2u) return 0;
    if (!read_state_port(port, &st)) return 0;
    uint16_t n = (uint16_t)(rx.len - 2u); if (n > sizeof(st) - 4u) n = (uint16_t)(sizeof(st) - 4u);
    memcpy(&st.file_type, rx.ptr, n);
    st.transfer_enable = image_identify;
    if (!write_state_port(port, &st)) return 0;
    if ((st.transfer_mode & 0x80) == 0) {
        st.datatime[0] = 1; st.datatime[1] = 0;
        st.datatime[2] = 0; st.datatime[3] = 0;
        st.image_enable[0] = 0x8D; st.image_enable[1] = 0x7C;
        st.image_enable[2] = 0x6B; st.image_enable[3] = 0x5A;
        if (!set_image_state_port(port, activation_initiated, &st)) return 0;
        nd_mbase_UpGrade_CheckFlag(m) = IMAGE_ENABLE_FLAG;
    }
#if (UPGRADE_MODE == UPGRADE_MODE_LOCAL)
    if ((st.transfer_mode & 0x80) != 0) {
        if (!clear_image_data(instance)) return 0;
    }
#endif
    *tx_len = 0;
    return 1;
}

void reboot(void *instance)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    uint32_t value = IMAGE_ENABLE_FLAG;
    nd_mbase_frz_min_start_dlysec(m) = 0;
    PowerOff_Save_data(instance);
    sg_param1_io(port, IMAGE_PARA_ID2, &value, 4, 1);
    NVIC_SystemReset();
}

uint8_t meter_update_check(void *instance)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    struct image_transfer_state_t st;
    if (IMAGE_ENABLE_FLAG != nd_mbase_UpGrade_CheckFlag(m))
        return 0;
    if (!read_state(instance, &st)
        || activation_initiated != st.transfer_enable) {
        nd_mbase_UpGrade_CheckFlag(m) = 0;
        return 0;
    }
    uint32_t now_second = rtc_mktime(&((stategrid_context_t *)instance)->time);
    uint32_t check_second = buf_to_uint32_lsb(st.datatime);
    if (check_second && now_second >= check_second) {
        memset(st.datatime, 0, 4);
        if (!write_state(instance, &st)) return 0;
        nd_mbase_UpGrade_CheckFlag(m) = 0;
        reboot(instance);
    }
    return 1;
}

static uint8_t image_crc_check(void *instance, uint8_t *buff)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct image_transfer_state_t st;
    uint8_t len, result;
    uint16_t crc16 = 0xFFFF;
    uint32_t data_len, count;

    if (!read_state_port(port, &st) || st.transfer_enable < transfer_image_data)
        return check_other_reason;
    uint32_t blocks = buf_to_uint32_msb(st.block_num);
    if (blocks < 1 || st.block_size == 0
        || st.last_blocksize > st.block_size
        || (uint64_t)(blocks - 1u) * st.block_size + st.last_blocksize
               > 0xFFFFFFFFu) {
        return check_other_reason;
    }
    data_len = (blocks - 1u) * st.block_size + st.last_blocksize;
    count = 0;
    while (count < data_len) {
        mcu_clear_watchdog();
        len = (uint8_t)((data_len > count + 200) ? 200 : (data_len - count));
        if (nd_get_offset_flash_port(port, IMAGE_DATA_ID_BLOCK,
                                    count + IMAGE_MAP_LEN, buff, len) < 0)
            return check_other_reason;
        crc16 = GetCRC16_mode2(buff, len, crc16);
        count += len;
    }
    uint16_t image_crc = buf_to_uint16_lsb(st.code_crc);
    result = (image_crc == crc16) ? verification_successful : verification_failed;
    if (!set_image_state_port(port, result, &st)) return check_other_reason;
    return image_crc == crc16 ? check_successs : check_other_reason;
}

static uint8_t process_id_0xcb55(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                                 uint8_t *tx_len, struct context_645_t *ctx)
{
    (void)ctx;
    p_tx[0] = image_crc_check(instance, p_rx + 4);
    *tx_len = 1;
    return 1;
}

static uint8_t process_id_0xcb58(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                                 uint8_t *tx_len, struct context_645_t *ctx)
{
    (void)instance; (void)p_rx; (void)p_tx; (void)tx_len; (void)ctx;
    return 0;
}

static uint8_t is_illagle_frame_len(struct image_transfer_state_t *st,
                                    const uint8_t data_len, const uint32_t block_num,
                                    const uint32_t block_count)
{
    uint8_t len;
    if (!get_UPmode_len(st->transfer_mode, &len)) return 0;
    if (data_len > len) return 0;
    if ((block_count + 1) != block_num && len != data_len) return 0;
    if ((block_count + 1) == block_num) st->last_blocksize = data_len;
    return 1;
}

uint8_t dlt645_image_transfer_dispatch(uint16_t id, void *instance,
                                       uint8_t *p_rx, uint8_t *p_tx,
                                       uint8_t *tx_len,
                                       struct context_645_t *ctx)
{
    static const uint8_t password[4] = { 0x03, 0xFF, 0xFF, 0xFF };
    uint8_t expected_len;

    switch (id) {
    case 0xcafd: expected_len = 0xff; break;
    case 0xcb50:
    case 0xcb51: expected_len = 0x07; break;
    case 0xcb53: expected_len = 0x2d; break;
    default: return RS_ERR_OTHERS;
    }
    if (expected_len != 0xff && ctx->apdu_rx_len != expected_len) {
        return RS_ERR_OTHERS;
    }
    if (mem_compare(p_rx, (void *)password, 4) != 0) {
        return RS_ERR_PASS;
    }
    uint8_t ok = 0;
    if (id == 0xcb50) ok = process_id_0xcb50(instance, p_rx, p_tx, tx_len, ctx);
    else if (id == 0xcb51) ok = process_id_0xcb51(instance, p_rx, p_tx, tx_len, ctx);
    else if (id == 0xcb53) ok = process_id_0xcb53(instance, p_rx, p_tx, tx_len, ctx);
    return ok ? RS_SUCCESS : RS_ERR_OTHERS;
}

static uint8_t process_id_0xcb52(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                                 uint8_t *tx_len, struct context_645_t *ctx)
{
    struct image_transfer_state_t st;
    uint8_t flen;
    (void)instance; (void)p_rx; (void)ctx;
    if (!read_state(instance, &st) || st.transfer_enable < transfer_set_mode)
        return 0;
    if (!get_UPmode_len(st.transfer_mode, &flen)) return 0;
    p_tx[0] = 0x00;
    p_tx[1] = flen;
    *tx_len = 2;
    return 1;
}

static uint8_t process_id_0xcb54(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                                 uint8_t *tx_len, struct context_645_t *ctx)
{
    void *port = stategrid_resource_port((stategrid_context_t *)instance);
    struct image_transfer_state_t st;
    (void)ctx;
    if (!read_state_port(port, &st)) return 0;
    uint8_t *pdata = p_rx + 2;
    uint16_t start = buf_to_uint16_msb(pdata);
    uint16_t end = buf_to_uint16_msb(pdata + 2);
    if (end == 0xffff) end = (uint16_t)(buf_to_uint32_msb(st.block_num) / 8);
    if (start > end) return 0;
    end = (uint16_t)(end - start + 1);
    if (end > 240) return 0;
    if (nd_get_offset_flash_port(port, IMAGE_DATA_ID_BLOCK, start, p_tx, (uint8_t)end) < 0)
        return 0;
    for (uint16_t i = 0; i < end; i++) p_tx[i] ^= 0xff;
    if (!set_image_state_port(port, transfer_bit_map, &st)) return 0;
    *tx_len = (uint8_t)end;
    return 1;
}

static uint8_t process_id_0xcb56(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                                 uint8_t *tx_len, struct context_645_t *ctx)
{
    struct image_transfer_state_t st;
    (void)p_rx; (void)ctx;
    if (!read_state(instance, &st)) return 0;
    if (st.transfer_enable == verification_initiated) p_tx[0] = image_verification_initiated;
    else if (st.transfer_enable == verification_successful) p_tx[0] = image_verification_successful;
    else p_tx[0] = image_verification_failed;
    *tx_len = 1;
    return 1;
}

static uint8_t process_id_0xcb57(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                                 uint8_t *tx_len, struct context_645_t *ctx)
{
    struct image_transfer_state_t st;
    (void)p_rx; (void)ctx;
    if (!read_state(instance, &st)) return 0;
    if (st.transfer_enable <= transfer_bit_map) return 0;
    uint32_t blocks = buf_to_uint32_msb(st.block_num);
    if (blocks < 1) return 0;
    uint32_t image_size = (blocks - 1) * st.block_size + st.last_blocksize;
    (void)uint32_to_buf_msb(image_size, p_tx);
    memcpy(p_tx + 8, st.version, 36);
    *tx_len = 44;
    return 1;
}

uint8_t dlt645_image_read_dispatch(uint16_t id, void *instance, uint8_t *p_rx,
                                   uint8_t *p_tx, uint8_t *tx_len,
                                   struct context_645_t *ctx)
{
    switch (id) {
    case 0xcb52: return process_id_0xcb52(instance, p_rx, p_tx, tx_len, ctx);
    case 0xcb54: return process_id_0xcb54(instance, p_rx, p_tx, tx_len, ctx);
    case 0xcb56: return process_id_0xcb56(instance, p_rx, p_tx, tx_len, ctx);
    case 0xcb57: return process_id_0xcb57(instance, p_rx, p_tx, tx_len, ctx);
    default: return 0;
    }
}

uint8_t disable_upgrade(void *instance)
{
    return reset_image_state(instance, transfer_not_initiated);
}

void upgrade_second_pro(void *instance)
{
    struct mbase_control_block_t *m = nd_mb_mbase(instance);
    if (nd_mbase_frz_min_start_dlysec(m) > 0) {
        if (nd_mbase_frz_min_start_dlysec(m) > UPGRADE_FRZMIN_DLY_SEC)
            nd_mbase_frz_min_start_dlysec(m) = 1;
        nd_mbase_frz_min_start_dlysec(m)--;
        if (nd_mbase_frz_min_start_dlysec(m) == 0)
            disable_upgrade(instance);
    }
    meter_update_check(instance);
}
