#include "targets/metering/stategrid_single/app/sg_param_store.h"

#include <string.h>

#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "targets/metering/stategrid_single/app/metering/metering_applications.h"
#include "targets/metering/stategrid_single/app/ram_budget.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/app/storage_device.h"
#include "targets/metering/stategrid_single/protocol698/resource_map.h"

#define SG_EE_OFF_STATIC_BP (SG_EE_OFF_STATIC + STG_RAM_MBASE_STATIC_SIZE)
#define SG_EE_OFF_PERSIST   (SG_EE_OFF_STATIC_BP + STG_RAM_MBASE_STATIC_SIZE)
_Static_assert(SG_EE_OFF_PERSIST == 0x450Au, "EEPROM persistent block moved");

static int16_t verify_read(stategrid_context_t *instance, uint32_t addr,
                           uint16_t offset, uint8_t *buf, uint16_t size,
                           uint16_t len)
{
    uint32_t checksum = 0xA5A5, rchecksum = 0;
    uint16_t n, k, cnt;

    if (instance == NULL || len < 2) return -1;
    uint8_t *s_buf = instance->work.verify;
    memset(buf, 0, size);
    cnt = (uint16_t)((len + 127u) / 128u);
    for (k = 0; k < cnt; k++) {
        uint32_t base = (uint32_t)k * 128u;
        uint16_t u_len = (uint16_t)((len - base) > 128u ? 128u : (len - base));
        if (0x00 > nd_eeprom_storage_read(instance, addr + base, s_buf, u_len)) return -1;
        uint32_t lo = offset > base ? offset : base;
        uint32_t hi = (uint32_t)offset + size;
        if (hi > base + u_len) hi = base + u_len;
        if (hi > lo) {
            memcpy(buf + (lo - offset), s_buf + (lo - base), (uint16_t)(hi - lo));
        }
        for (n = 0; n < u_len; n++) {
            uint16_t pos = (uint16_t)(base + n);
            if (pos + 2u < len) checksum += s_buf[n];
            else rchecksum += (uint16_t)s_buf[n] << (pos == len - 0x02 ? 8 : 0);
        }
    }
    return (uint16_t)checksum == rchecksum ? 1 : -1;
}

static int16_t verify_update(stategrid_context_t *instance, uint32_t addr,
                             uint16_t offset, uint8_t *buf, uint16_t size,
                             uint16_t len)
{
    uint32_t checksum = 0xA5A5;
    uint16_t n, k, cnt;

    if (instance == NULL || len < 2) return -1;
    uint8_t *s_buf = instance->work.verify;
    cnt = (uint16_t)((len + 127u) / 128u);
    for (k = 0; k < cnt; k++) {
        uint32_t base = (uint32_t)k * 128u;
        uint16_t u_len = (uint16_t)((len - base) > 128u ? 128u : (len - base));
        if (0x00 > nd_eeprom_storage_read(instance, addr + base, s_buf, u_len)) return -1;
        uint32_t lo = offset > base ? offset : base;
        uint32_t hi = (uint32_t)offset + size;
        if (hi > base + u_len) hi = base + u_len;
        if (hi > lo) {
            memcpy(s_buf + (lo - base), buf + (lo - offset), (uint16_t)(hi - lo));
        }
        for (n = 0; n < u_len; n++) {
            uint16_t pos = (uint16_t)(base + n);
            if (pos + 2u < len) checksum += s_buf[n];
            else s_buf[n] = (uint8_t)(pos == len - 0x02 ? checksum >> 8 : checksum);
        }
        if (0x00 > nd_eeprom_storage_write(instance, addr + base, s_buf, u_len)) return -1;
    }
    return 1;
}

int16_t sg_verify_data(void *ctx, uint32_t addr, uint16_t offset,
                       uint8_t *buf, uint16_t size, uint16_t len)
{
    return verify_read(ctx, addr, offset, buf, size, len);
}

int16_t sg_update_verify(void *ctx, uint32_t addr, uint16_t offset,
                         uint8_t *buf, uint16_t size, uint16_t len)
{
    return verify_update(ctx, addr, offset, buf, size, len);
}

int16_t sg_param_read(void *ctx, uint16_t id, void *buf, uint16_t len)
{
    uint32_t addr = 0, size = 0, offset = 0;
    if (buf != NULL && len > 0u) memset(buf, 0, len);
    if (ctx == NULL ||
        supply_parameter_info(ctx, id, &addr, &size, &offset) < 0) return -1;
    if (addr + offset + len > 15u * 1024u) return -1;
    return verify_read(ctx, SG_EE_OFF_PARAM + addr, (uint16_t)offset,
                       (uint8_t *)buf, len, (uint16_t)size) < 0 ? -1 : (int16_t)len;
}

int16_t sg_param_write(void *ctx, uint16_t id, const void *buf, uint16_t len)
{
    uint32_t addr = 0, size = 0, offset = 0;
    if (ctx == NULL ||
        supply_parameter_info(ctx, id, &addr, &size, &offset) < 0) return -1;
    if (addr + offset + len > 15u * 1024u) return -1;
    return verify_update(ctx, SG_EE_OFF_PARAM + addr, (uint16_t)offset,
                         (uint8_t *)(uintptr_t)buf, len,
                         (uint16_t)size) < 0 ? -1 : (int16_t)len;
}

static int16_t param1_io_at(void *ctx, uint16_t id, void *buf, uint16_t len,
                            int write, uint32_t block_off)
{
    uint32_t addr = 0, size = 0, offset = 0;
    if (!write && buf != NULL && len > 0u) memset(buf, 0, len);
    if (ctx == NULL ||
        supply_parameter_1_info(ctx, id, &addr, &size, &offset) < 0) return -1;
    if (addr + offset + len > 1024u) return -1;
    int16_t rc = write
        ? verify_update(ctx, block_off + addr, (uint16_t)offset,
                        (uint8_t *)buf, len, (uint16_t)size)
        : verify_read(ctx, block_off + addr, (uint16_t)offset,
                      (uint8_t *)buf, len, (uint16_t)size);
    return rc < 0 ? -1 : (int16_t)len;
}

int16_t sg_param1_io(void *ctx, uint16_t id, void *buf, uint16_t len,
                     uint8_t is_write)
{
    int write = is_write != 0;
    int16_t ret = param1_io_at(ctx, id, buf, len, write, SG_EE_OFF_PARAM1);
    if (write ? ret >= 0 : ret < 0) {
        ret = param1_io_at(ctx, id, buf, len, write, SG_EE_OFF_PARAM1_BP);
    }
    return ret;
}

int16_t sg_ee_region_io(void *ctx, uint8_t region, uint16_t off, void *buf,
                        uint16_t len, uint8_t is_write)
{
    static const uint32_t k_base[3] = {
        SG_EE_OFF_STATIC, SG_EE_OFF_STATIC_BP, SG_EE_OFF_PERSIST,
    };
    static const uint16_t k_size[3] = {
        (uint16_t)STG_RAM_MBASE_STATIC_SIZE,
        (uint16_t)STG_RAM_MBASE_STATIC_SIZE,
        (uint16_t)STG_RAM_MBASE_PERSISTENT_SIZE,
    };
    stategrid_context_t *instance = ctx;

    if (instance == NULL || region > 2u || buf == NULL) return -1;
    if ((uint32_t)off + len > k_size[region]) return -1;
    uint32_t addr = k_base[region] + off;
    int rc = is_write
        ? nd_eeprom_storage_write(instance, addr, (const uint8_t *)buf, len)
        : nd_eeprom_storage_read(instance, addr, (uint8_t *)buf, len);
    if (rc < 0) return -1;
    if (is_write && region == SG_EE_STATIC) {
        uint32_t chkoff = nd_mbase_offset_static_chksum();
        if ((uint32_t)off < chkoff) {
            struct mbase_control_block_t *mbase_cb = instance->mbase;
            nd_mbase_static_chksum(mbase_cb) = do_block_static_checksum(instance);
            if (nd_eeprom_storage_write(instance, k_base[0] + chkoff,
                                        (uint8_t *)&nd_mbase_static_chksum(mbase_cb),
                                        4) < 0) return -1;
            if (nd_eeprom_storage_write(instance, k_base[1] + off,
                                        (const uint8_t *)buf, len) < 0) return -1;
            if (nd_eeprom_storage_write(instance, k_base[1] + chkoff,
                                        (uint8_t *)&nd_mbase_static_chksum(mbase_cb),
                                        4) < 0) return -1;
        }
    }
    return (int16_t)len;
}
