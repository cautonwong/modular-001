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

    if (low < 1u || low > 3u) return 0xff;
    return (uint8_t)(low - 1u + ((mode & 0x80u) ? 3u : 0u));
}

static uint8_t get_UPmode_len(const uint8_t mode, uint8_t *len)
{
    uint8_t pos = upgrade_mode_judge(mode);
    if (pos == 0xff) return 0;
    *len = mode_frame[pos].frame_len;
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
{ return nd_set_index_e2p_port(port, (uint8_t *)st, IMAGE_PARA_BLOCK, IMAGE_PARA_ID, sizeof(*st)) >= 0; }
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
    return nd_get_index_e2p_port(port, (uint8_t *)st, IMAGE_PARA_BLOCK, IMAGE_PARA_ID, sizeof(*st)) >= 0;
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
    uint8_t pdata = p_rx[4];
    uint8_t pos = upgrade_mode_judge(pdata);
    if (pos == 0xff) return 0;
    if (!read_state_port(port, &st) || st.transfer_enable < transfer_initiated) return 0;
    st.block_size = mode_frame[pos].frame_len;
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
        uint32_t second = 1, value = IMAGE_ENABLE_FLAG;
        (void)uint32_to_buf_lsb(second, st.datatime);
        (void)uint32_to_buf_lsb(value, st.image_enable);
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
    nd_set_index_e2p_port(port, (uint8_t *)&value, IMAGE_PARA_BLOCK,
                          IMAGE_PARA_ID2, 4);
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

static uint8_t process_id_0xcafd(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                                 uint8_t *tx_len, struct context_645_t *ctx)
{
    (void)instance; (void)p_rx; (void)p_tx; (void)tx_len; (void)ctx;
    return 0;
}

static const struct pro_imange_transfer_id_t CODE imange_transfer_id_list[] = {
    { 0xcafd, 0x01, 0xff, process_id_0xcafd },
    { 0xcb50, 0x01, 0x07, process_id_0xcb50 },
    { 0xcb51, 0x01, 0x07, process_id_0xcb51 },
    { 0xcb53, 0x01, 0x2d, process_id_0xcb53 },
};

const struct pro_imange_transfer_id_t *find_image_transfer_process(const uint16_t id)
{
    const uint8_t count = (uint8_t)(sizeof(imange_transfer_id_list)
                                    / sizeof(imange_transfer_id_list[0]));
    const struct pro_imange_transfer_id_t *p = imange_transfer_id_list;
    for (uint8_t i = 0; i < count; i++, p++) {
        if (id == p->id) return p;
    }
    return __NULL;
}

static uint8_t process_id_0xcb52(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                                 uint8_t *tx_len, struct context_645_t *ctx)
{
    struct image_transfer_state_t st;
    (void)instance; (void)p_rx; (void)ctx;
    if (!read_state(instance, &st) || st.transfer_enable < transfer_set_mode)
        return 0;
    uint8_t pos = upgrade_mode_judge(st.transfer_mode);
    if (pos == 0xff) return 0;
    p_tx[0] = 0x00;
    p_tx[1] = mode_frame[pos].frame_len;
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

const struct image_read_id_t CODE image_read_id_cb52_cfg = { 0xcb52, __NULL, process_id_0xcb52 };
const struct image_read_id_t CODE image_read_id_cb54_cfg = { 0xcb54, __NULL, process_id_0xcb54 };
const struct image_read_id_t CODE image_read_id_cb56_cfg = { 0xcb56, __NULL, process_id_0xcb56 };
const struct image_read_id_t CODE image_read_id_cb57_cfg = { 0xcb57, __NULL, process_id_0xcb57 };

static const struct image_read_id_t *const image_read_id_proc[] = {
    &image_read_id_cb52_cfg, &image_read_id_cb54_cfg,
    &image_read_id_cb56_cfg, &image_read_id_cb57_cfg,
};

const struct image_read_id_t *find_image_read_id_processor(uint16_t id)
{
    const uint8_t count = (uint8_t)(sizeof(image_read_id_proc) / sizeof(image_read_id_proc[0]));
    const struct image_read_id_t *const *p = image_read_id_proc;
    for (uint8_t i = 0; i < count; i++, p++) {
        if ((*p)->dl645_id == id) return *p;
    }
    return __NULL;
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
