#include "targets/metering/stategrid_single/app/sg_param_store.h"

#include <stddef.h>
#include <string.h>

#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "targets/metering/stategrid_single/app/metering/metering_applications.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_object_port.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/app/storage_device.h"
#include "targets/metering/stategrid_single/protocol698/resource_map.h"
#include "targets/metering/stategrid_single/tools/app_resource_tool/resource_tool.h"

#ifdef ND_FIRMWARE_SIM
int nd_sim_malloc_should_fail(void);
#endif

#define SG_FL_SEC_FREEZE1 0u
#define SG_FL_LEN_FREEZE1 ((uint16_t)MinuteFreeze_SECTION_SIZE)
#define SG_FL_SEC_FREEZE2 ((uint16_t)(SG_FL_SEC_FREEZE1 + SG_FL_LEN_FREEZE1))
#define SG_FL_LEN_FREEZE2 \
    ((uint16_t)(HourFreeze_SECTION_SIZE + DayFreeze_SECTION_SIZE \
                + MonthFreeze_SECTION_SIZE))
#define SG_FL_SEC_PUBLIC  ((uint16_t)(SG_FL_SEC_FREEZE2 + SG_FL_LEN_FREEZE2))
#define SG_FL_LEN_PUBLIC  2u
#define SG_FL_SEC_END     ((uint16_t)(SG_FL_SEC_PUBLIC + SG_FL_LEN_PUBLIC))
#define SG_FL_OFF_FREEZE2 ((uint32_t)SG_FL_SEC_FREEZE2 << 12)
#define SG_FL_OFF_PUBLIC  ((uint32_t)SG_FL_SEC_PUBLIC << 12)
#define SG_FL_USED        ((uint32_t)SG_FL_SEC_END << 12)

_Static_assert(SG_EE_OFF_PARAM1 == 0u && SG_EE_OFF_PARAM1_BP == 1024u
                   && SG_EE_OFF_PARAM == 2048u,
               "parameter blocks must stay 1 KiB apart at 0/1024/2048");
_Static_assert(SG_EE_OFF_STATIC_BP == SG_EE_OFF_STATIC + STG_RAM_MBASE_STATIC_SIZE
                   && SG_EE_OFF_PERSIST == SG_EE_OFF_STATIC + 2u * STG_RAM_MBASE_STATIC_SIZE,
               "EEPROM static/backup/persist bases must stay evenly spaced");
_Static_assert(SG_EE_OFF_PERSIST == 0x450Au, "EEPROM persistent block moved");
_Static_assert(SG_EE_USED < 0xC000u, "EEPROM high water crosses snapshot");
_Static_assert(sizeof(RES_ALIGN_TYPE) == 4u, "RAM arena aligns to 4 bytes");
_Static_assert(STG_RAM_OFF_MBASE <= 0xFFFFu, "RAM block offsets fit in u16");
_Static_assert(mbase_block_event_flash2 == mbase_block_event_flash1 + 1
                   && public_block_flash == mbase_block_event_flash1 + 2,
               "Flash block ids must stay contiguous");

#ifndef __arm__
static const uint8_t k_ram_id[3] = {
    control_block_cache, control_block_698_name, control_block_645
};
static const uint16_t k_ram_off[4] = {
    (uint16_t)STG_RAM_OFF_CACHE,
    (uint16_t)STG_RAM_OFF_698,
    (uint16_t)STG_RAM_OFF_645,
    (uint16_t)STG_RAM_OFF_MBASE,
};

_Static_assert(3u <= (sizeof(((stategrid_context_t *)0)->resource_used)
                      / sizeof(((stategrid_context_t *)0)->resource_used[0])),
               "RAM blocks exceed stategrid_context_t.resource_used slots");
#endif

static int sim_alloc_check(void)
{
#ifdef ND_FIRMWARE_SIM
    return nd_sim_malloc_should_fail() ? -1 : 0;
#else
    return 0;
#endif
}

#ifdef ND_RESOURCE_TOOL_TEST
int stategrid_res_init(stategrid_context_t *instance,
                       const resource_table_t *table)
{
    if (instance == NULL || table == NULL
        || table->block_count
               > (sizeof(instance->resource_used) / sizeof(instance->resource_used[0]))) {
        return -1;
    }
    instance->resource_table = table;
    memset(instance->resource_used, 0, sizeof(instance->resource_used));
    return 0;
}
#else
stategrid_context_t *stategrid_context_create(uint8_t device_name,
    uint32_t first_addr, uint32_t size, uint32_t resource_blok_size,
    uint8_t resource_block_name)
{
    (void)device_name;
    (void)resource_blok_size;
    (void)resource_block_name;
#ifdef __arm__
    (void)size;
    stategrid_context_t *instance = (stategrid_context_t *)(uintptr_t)first_addr;
    memset(instance, 0, STG_RAM_ARENA_SIZE);
#else
    if (size < sizeof(stategrid_context_t) || sim_alloc_check() < 0) return NULL;
    stategrid_context_t *instance = (stategrid_context_t *)(uintptr_t)first_addr;
    memset(instance, 0, sizeof(*instance));
#endif
    instance->board = stategrid_board_root();
#ifdef ND_FIRMWARE_SIM
    for (uint8_t i = 0u; i < STG_RAM_METADATA_DEVICES + STG_RAM_METADATA_BLOCKS; i++) {
        if (sim_alloc_check() < 0) return NULL;
    }
#endif
    return instance;
}

int16_t nd_size(void *instance, uint8_t *buf, uint32_t id)
{
    return (int16_t)nd_sg698_resource(instance, id, buf, 0u, NULL,
                                      RESOURCE_MAP_GET);
}
#endif

#ifndef __arm__
void *nd_malloc(stategrid_context_t *instance, uint8_t block_name, uint32_t size)
{
    if (instance == NULL || sim_alloc_check() < 0) return NULL;
    for (uint32_t i = 0u; i < 3u; i++) {
        if (k_ram_id[i] != block_name) continue;
        uint32_t bytes = (size + 3u) & ~3u;
        uint32_t base = k_ram_off[i];
        uint32_t cap = (uint32_t)k_ram_off[i + 1u] - base;
        uint32_t used = instance->resource_used[i];
        if (bytes < size || cap < bytes || used > cap - bytes) return NULL;
        instance->resource_used[i] = (uint16_t)(used + bytes);
        uint8_t *p = (uint8_t *)instance + base + used;
        memset(p, 0, bytes);
        return p;
    }
    return NULL;
}
#endif

int get_device_used(stategrid_context_t *instance, uint8_t device_name,
                    uint32_t *used)
{
    if (instance == NULL || used == NULL) return -1;
    if (device_name == RES_DEV_RAM)         *used = STG_RAM_ARENA_SIZE;
    else if (device_name == RES_DEV_EEPROM) *used = SG_EE_USED;
    else if (device_name == RES_DEV_FLASH)  *used = SG_FL_USED;
    else return -1;
    return 1;
}

/* --------------------------------------------------------------------------
 * Checksummed EEPROM parameter store & direct mbase region I/O
 * -------------------------------------------------------------------------- */

typedef struct {
    uint32_t addr;
    uint32_t len;
    uint32_t offset;
    uint16_t size;
    uint8_t write;
} sg_verify_req_t;

static __attribute__((noinline)) int16_t verify_io(
    stategrid_context_t *instance, uint8_t *buf, const sg_verify_req_t *r)
{
    uint32_t len = r->len;
    uint32_t size = r->size;
    uint32_t write = r->write;
    if (instance == NULL || len < 2u || (size > 0u && buf == NULL)) return -1;

    uint8_t *s_buf = instance->work.verify;
    uint32_t off = r->offset;
    uint32_t end = off + size;
    uint32_t data_end = len - 2u;
    uint32_t checksum = 0xA5A5u;

    for (uint32_t base = 0u; base < len; base += 128u) {
        uint32_t u_len = len - base;
        if (u_len > 128u) u_len = 128u;
        uint32_t ea = r->addr + base;
        if (nd_eeprom_storage_read(instance, ea, s_buf, (uint16_t)u_len) < 0) return -1;

        uint32_t lo = off > base ? off : base;
        uint32_t hi = base + u_len;
        if (end < hi) hi = end;
        if (hi > lo) {
            uint8_t *sb = s_buf + (lo - base);
            uint8_t *bb = buf + (lo - off);
            memcpy(write ? sb : bb, write ? bb : sb, hi - lo);
        }
        for (uint32_t n = 0u; n < u_len; n++) {
            uint32_t pos = base + n;
            if (pos < data_end) {
                checksum += s_buf[n];
            } else {
                uint32_t sh = (len - 1u - pos) << 3;
                if (write) s_buf[n] = (uint8_t)(checksum >> sh);
                else       checksum -= (uint32_t)s_buf[n] << sh;
            }
        }
        if (write && nd_eeprom_storage_write(instance, ea, s_buf, (uint16_t)u_len) < 0) {
            return -1;
        }
    }
    return (!write && (uint16_t)checksum != 0u) ? -1 : 1;
}

/* id_mode: bits 0..15 = id, bit 16 = write, bits 17..18 = slot (0:P1, 1:P1_BP, 2:P) */
static __attribute__((noinline)) int16_t param_io(
    void *ctx, uint32_t id_mode, void *buf, uint16_t len)
{
    uint16_t id = (uint16_t)id_mode;
    uint32_t mode = id_mode >> 16;
    uint8_t write = (uint8_t)(mode & 1u);
    uint32_t slot = mode >> 1;
    uint32_t is_p1 = (slot < 2u);
    if (!write && buf != NULL) memset(buf, 0, len);
    if (ctx == NULL) return -1;
    sg_verify_req_t req = { .size = len, .write = write };
    int16_t ok = is_p1 ? supply_parameter_1_info(ctx, id, &req.addr, &req.len, &req.offset)
                       : supply_parameter_info(ctx, id, &req.addr, &req.len, &req.offset);
    uint32_t limit = is_p1 ? 1024u : (15u * 1024u);
    if (ok < 0 || req.len < 2u || req.addr > limit || req.len > limit - req.addr
        || req.offset > req.len) {
        return -1;
    }
    req.addr += slot << 10;
    return verify_io(ctx, (uint8_t *)buf, &req) < 0 ? -1 : (int16_t)len;
}

#ifdef __arm__
int16_t sg_param_read_arm(uint16_t id, void *buf, uint16_t len)
{
    return param_io(stategrid_arm_ctx(), (4u << 16) | id, buf, len);
}

int16_t sg_param_write_arm(uint16_t id, const void *buf, uint16_t len)
{
    return param_io(stategrid_arm_ctx(), (5u << 16) | id, (void *)(uintptr_t)buf, len);
}

int16_t sg_param1_io_arm(uint16_t id, void *buf, uint16_t len, uint8_t is_write)
{
    uint32_t w = (is_write != 0u) ? 1u : 0u;
    int16_t ret = -1;
    for (uint32_t s = 0u; s < 2u; s++) {
        ret = param_io(stategrid_arm_ctx(), (((s << 1) | w) << 16) | id, buf, len);
        if (w ? (ret < 0) : (ret >= 0)) break;
    }
    return ret;
}

int16_t sg_ee_region_io_arm(uint8_t reg_wr, uint16_t off, void *buf, uint16_t len)
{
    stategrid_context_t *instance = stategrid_arm_ctx();
    uint8_t region = reg_wr >> 1;
    uint8_t is_write = reg_wr & 1u;
#else
int16_t sg_param_read(void *ctx, uint16_t id, void *buf, uint16_t len)
{
    return param_io(ctx, (4u << 16) | id, buf, len);
}

int16_t sg_param_write(void *ctx, uint16_t id, const void *buf, uint16_t len)
{
    return param_io(ctx, (5u << 16) | id, (void *)(uintptr_t)buf, len);
}

int16_t sg_param1_io(void *ctx, uint16_t id, void *buf, uint16_t len,
                     uint8_t is_write)
{
    uint32_t w = (is_write != 0u) ? 1u : 0u;
    int16_t ret = -1;
    for (uint32_t s = 0u; s < 2u; s++) {
        ret = param_io(ctx, (((s << 1) | w) << 16) | id, buf, len);
        if (w ? (ret < 0) : (ret >= 0)) break;
    }
    return ret;
}

int16_t sg_ee_region_io(void *ctx, uint8_t region, uint16_t off, void *buf,
                        uint16_t len, uint8_t is_write)
{
    stategrid_context_t *instance = ctx;
#endif
    uint32_t limit = (region == SG_EE_PERSIST) ? STG_RAM_MBASE_PERSISTENT_SIZE
                                               : STG_RAM_MBASE_STATIC_SIZE;
    uint32_t sbase = nd_mbase_offset_static_section_start();
    if (region < 2u && (uint32_t)off >= sbase) {
        off = (uint16_t)(off - sbase);
    }
    if (instance == NULL || region > 2u || buf == NULL
        || (uint32_t)off + len > limit) {
        return -1;
    }
    uint32_t base = SG_EE_OFF_STATIC + (uint32_t)region * STG_RAM_MBASE_STATIC_SIZE;
    if (!is_write) {
        return nd_eeprom_storage_read(instance, base + off, (uint8_t *)buf, len) < 0
                   ? -1 : (int16_t)len;
    }
    uint32_t chkoff = nd_mbase_offset_static_chksum() - sbase;
    uint32_t *chk = NULL;
    if (region == SG_EE_STATIC && (uint32_t)off + len <= chkoff) {
        chk = &nd_mbase_static_chksum(instance->mbase);
        *chk = do_block_static_checksum(instance);
    }
    for (uint32_t p = 0u; ; p++) {
        uint32_t b = p ? SG_EE_OFF_STATIC_BP : base;
        if (nd_eeprom_storage_write(instance, b + off, (const uint8_t *)buf, len) < 0) {
            return -1;
        }
        if (chk == NULL) break;
        if (nd_eeprom_storage_write(instance, b + chkoff, (const uint8_t *)chk, 4u) < 0) {
            return -1;
        }
        if (p != 0u) break;
    }
    return (int16_t)len;
}

/* --------------------------------------------------------------------------
 * NOR Flash sector erase & direct offset ports
 * -------------------------------------------------------------------------- */

#ifndef WIN32
static int norflash_erase_span(
    stategrid_context_t *instance, uint32_t addr, uint32_t len)
{
    uint32_t end = addr + len;
    for (uint32_t sector = (addr + 0xFFFu) & ~0xFFFu;
         sector < end; sector += 0x1000u) {
        if (nd_storage_erase(instance, RES_DEV_FLASH, sector) != 0) return -1;
    }
    return 0;
}
#endif

/* op: 0 = read, 1 = write, 2 = write with erase */
static int16_t flash_offset_io(
    void *ctx, uint8_t blockname, uint32_t addr_offset,
    uint8_t *buf, uint16_t len, uint32_t op)
{
    static const uint16_t k_fl_sec[4] = {
        SG_FL_SEC_FREEZE1, SG_FL_SEC_FREEZE2, SG_FL_SEC_PUBLIC, SG_FL_SEC_END
    };
    stategrid_context_t *instance = ctx;
    uint32_t idx = (uint32_t)blockname - mbase_block_event_flash1;
    if (instance == NULL || buf == NULL || idx >= 3u) return -1;
    uint32_t base = (uint32_t)k_fl_sec[idx] << 12;
    uint32_t sz = (uint32_t)(k_fl_sec[idx + 1u] - k_fl_sec[idx]) << 12;
    if (addr_offset > sz || len > sz - addr_offset) return -1;
    uint32_t addr = base + addr_offset;
    int rc;
    if (op != 0u) {
#ifndef WIN32
        if (op > 1u && norflash_erase_span(instance, addr, len) < 0) return -1;
#endif
        rc = nd_storage_write(instance, RES_DEV_FLASH, addr, buf, len);
    } else {
        rc = nd_storage_read(instance, RES_DEV_FLASH, addr, buf, len);
    }
    return rc < 0 ? -1 : (int16_t)len;
}

int16_t nd_set_offset_flash_port(void *ctx, uint8_t blockname, uint32_t addr_offset,
                                 uint8_t *buf, uint16_t len, uint8_t check_erase)
{
    return flash_offset_io(ctx, blockname, addr_offset, buf, len,
                           check_erase ? 2u : 1u);
}

int16_t nd_get_offset_flash_port(void *ctx, uint8_t blockname, uint32_t addr_offset,
                                 uint8_t *buf, uint16_t len)
{
    return flash_offset_io(ctx, blockname, addr_offset, buf, len, 0u);
}

/* --------------------------------------------------------------------------
 * Circular log search & ring storage (EEPROM events + Flash freezes)
 * -------------------------------------------------------------------------- */

typedef struct {
    uint32_t base1;
    uint32_t len1;
    uint32_t depth;
    uint32_t base2;
    uint32_t over_num;
    struct log_manager_t manager;
    uint8_t dev1;
    uint8_t verified;
} log_pair_t;

typedef struct {
    stategrid_context_t *inst;
    const log_pair_t *pair;
    uint16_t ptr[4];
    uint8_t off;
    uint8_t use_enum;
    uint8_t wrapped;
} search_ctx_t;

static __attribute__((noinline)) uint32_t mark_at(
    const search_ctx_t *ctx, uint32_t ptr)
{
    uint8_t buf[4] = { 0 };
    const log_pair_t *p = ctx->pair;
    uint32_t addr = p->base1 + ctx->off + ptr * p->manager.unit_size;
    (void)nd_storage_read(ctx->inst, p->dev1, addr, buf, 4u);
    return buf_to_uint32_msb(buf);
}

/* Returns (seg << 16) | ptr, or 0xFFFFu when not found. */
static __attribute__((noinline)) uint32_t search_bound(
    const search_ctx_t *ctx, uint32_t key, uint32_t direct)
{
    for (uint32_t s = 0u; s <= ctx->wrapped; s++) {
        uint32_t lo = ctx->ptr[s * 2u];
        uint32_t hi = ctx->ptr[s * 2u + 1u];
        uint32_t found = 0xFFFFu;
        if (ctx->use_enum) {
            uint32_t ptr = hi, cmp = mark_at(ctx, hi);
            for (;;) {
                if (cmp == key) { found = ptr; break; }
                if (ptr <= lo) break;
                uint32_t next = ptr - 1u;
                uint32_t ncmp = mark_at(ctx, next);
                if (key >= ncmp && key < cmp) {
                    found = (key == ncmp || direct != 0u) ? next : ptr;
                    break;
                }
                ptr = next;
                cmp = ncmp;
            }
        } else {
            while (hi >= lo) {
                uint32_t mid = (lo + hi) >> 1;
                uint32_t mc = mark_at(ctx, mid);
                if (mc == key) { found = mid; break; }
                uint32_t gt = (key > mc);
                if (mid == (gt ? hi : lo)) break;
                uint32_t adj = gt ? (mid + 1u) : (mid - 1u);
                uint32_t tc = mark_at(ctx, adj);
                if (key == tc) { found = adj; break; }
                if (gt ? (key < tc) : (key > tc)) {
                    found = (gt ? adj : mid) - direct;
                    break;
                }
                if (gt) lo = adj;
                else    hi = adj;
            }
        }
        if (found != 0xFFFFu) return found | (s << 16);
    }
    return 0xFFFFu;
}

static __attribute__((noinline)) void search_circular(
    stategrid_context_t *instance, const log_pair_t *pair,
    struct circular_info_t *info)
{
    static const uint8_t k_mark_off[3] = {
        CIRCULAR_OFFSET_SEQUENCE, CIRCULAR_OFFSET_TIME, 0x04u
    };
    if (info->mode == 0u || info->mode > 3u) return;

    const struct log_manager_t *m = &pair->manager;
    search_ctx_t ctx;
    ctx.inst = instance;
    ctx.pair = pair;
    ctx.off = k_mark_off[info->mode - 1u];
    ctx.use_enum = (uint8_t)(info->mode == 3u);
    uint32_t last = pair->over_num ? (pair->over_num - 1u) : 0u;
    ctx.ptr[0] = m->r_ptr;
    ctx.ptr[1] = (uint16_t)(m->w_ptr ? (m->w_ptr - 1u) : last);
    ctx.wrapped = (uint8_t)(m->w_ptr != 0u && m->r_ptr >= m->w_ptr
                            && m->num == m->max_num);
    if (ctx.wrapped) {
        ctx.ptr[0] = 0u;
        ctx.ptr[2] = m->r_ptr;
        ctx.ptr[3] = (uint16_t)last;
    }

    uint32_t sm = info->start_mark;
    uint32_t em = info->end_mark;
    if (em >= sm) {
        uint32_t t1 = mark_at(&ctx, ctx.ptr[0]);
        uint32_t t2 = mark_at(&ctx, ctx.ptr[1]);
        uint32_t lo_mark = t1;
        if (ctx.wrapped) {
            lo_mark = mark_at(&ctx, ctx.ptr[2]);
            uint32_t t4 = mark_at(&ctx, ctx.ptr[3]);
            if (sm > t4 && sm <= t1) sm = t1;
            if (em >= t4 && em < t1) em = t4;
        }
        if (sm < lo_mark) sm = lo_mark;
        if (em > t2) em = t2;
        info->start_mark = sm;
        info->end_mark = em;
        if (sm <= t2 && em >= lo_mark) {
            uint32_t r0 = search_bound(&ctx, sm, 0u);
            uint32_t r1 = search_bound(&ctx, em, 1u);
            uint32_t p0 = r0 & 0xFFFFu;
            uint32_t p1 = r1 & 0xFFFFu;
            if (p0 != 0xFFFFu && p1 != 0xFFFFu) {
                info->read_ptr = (uint16_t)p0;
                if (p1 >= p0 || (r0 >> 16) > (r1 >> 16)) {
                    uint32_t span = p1 - p0 + 1u;
                    if (p1 < p0) span += pair->over_num;
                    info->valid_num = (uint16_t)span;
                    return;
                }
            }
        }
    }
    info->read_ptr = 0u;
    info->valid_num = 0u;
}

static __attribute__((noinline)) int log_resolve(
    stategrid_context_t *instance, uint32_t index, log_pair_t *out)
{
    if (instance == NULL) return -1;
    out->base1 = 0u; out->len1 = 0u; out->depth = 0u;
#ifdef ND_RESOURCE_TOOL_TEST
    const resource_table_t *table = instance->resource_table;
    if (table == NULL) return -1;
    const resource_block_desc_t *b1 = NULL, *b2 = NULL;
    for (uint8_t i = 0u; i < table->block_count; i++) {
        const resource_block_desc_t *b = &table->blocks[i];
        if (b->dev == (uint8_t)(index >> 24) && b->name == (uint8_t)(index >> 16)) {
            b1 = b;
            break;
        }
    }
    if (b1 == NULL || b1->hook == NULL) return -1;
    (void)b1->hook(instance, (uint16_t)index, &out->base1, &out->len1, &out->depth);
    for (uint8_t i = 0u; i < table->block_count; i++) {
        const resource_block_desc_t *b = &table->blocks[i];
        if (b->dev == b1->rel_dev && b->name == b1->rel_name) {
            b2 = b;
            break;
        }
    }
    if (b2 == NULL || b2->hook == NULL) return -1;
    out->base2 = 0u;
    uint32_t len02 = 0u;
    (void)b2->hook(instance, (uint16_t)index, &out->base2, &len02, NULL);
    if (len02 != sizeof(struct log_manager_t) + 2u) return -1;
    out->dev1 = b1->dev;
    out->base1 += b1->dev == RES_DEV_RAM ? (uint32_t)(uintptr_t)instance + b1->base : b1->base;
    out->base2 += b2->dev == RES_DEV_RAM ? (uint32_t)(uintptr_t)instance + b2->base : b2->base;
    return 0;
#else
    uint8_t block = (uint8_t)(index >> 16);
    uint16_t id = (uint16_t)index;
    uint32_t addr2 = 0u, len02 = 0u;
    out->dev1 = RES_DEV_FLASH;
    if (block == mbase_block_event) {
        (void)supply_event_info(instance, id, &out->base1, &out->len1, &out->depth);
        out->base1 += SG_EE_OFF_EVENT;
        out->dev1 = RES_DEV_EEPROM;
    } else if (block == mbase_block_event_flash1) {
        (void)supply_event_flash_1_info(instance, id, &out->base1, &out->len1, &out->depth);
    } else if (block == mbase_block_event_flash2) {
        (void)supply_event_flash_2_info(instance, id, &out->base1, &out->len1, &out->depth);
        out->base1 += SG_FL_OFF_FREEZE2;
    } else {
        return -1;
    }
    (void)supply_parameter_info(instance, id, &addr2, &len02, NULL);
    if (len02 != sizeof(struct log_manager_t) + 2u) return -1;
    out->base2 = SG_EE_OFF_PARAM + addr2;
    return 0;
#endif
}

static __attribute__((noinline)) int16_t log_manager_io(
    stategrid_context_t *instance, uint32_t addr, struct log_manager_t *mgr,
    uint8_t write)
{
    sg_verify_req_t req = {
        .addr = addr,
        .offset = 0u,
        .size = (uint16_t)sizeof(*mgr),
        .len = (uint16_t)(sizeof(*mgr) + 2u),
        .write = write,
    };
    return verify_io(instance, (uint8_t *)mgr, &req);
}

static __attribute__((noinline)) int log_open(
    stategrid_context_t *instance, uint32_t index, log_pair_t *pair,
    uint16_t init_unit)
{
    if (log_resolve(instance, index, pair) < 0) return -1;
    struct log_manager_t *m = &pair->manager;
    memset(m, 0, sizeof(*m));
    pair->verified = (uint8_t)(log_manager_io(instance, pair->base2, m, 0u) >= 0);
    if (!pair->verified && init_unit != 0u) {
        m->max_num = (uint16_t)pair->depth;
        m->unit_size = init_unit;
        m->num = 0u; m->r_ptr = 0u; m->w_ptr = 0u;
    }
    pair->over_num = m->unit_size != 0u ? pair->len1 / m->unit_size : 0u;
    return 0;
}

static int16_t rollback_copy_sector(
    stategrid_context_t *instance, uint32_t addr_a, uint32_t len)
{
    static const uint8_t k_steps[6] = { 0xFFu, 0xFCu, 0xF8u, 0xF0u, 0xE0u, 0x00u };
    uint8_t *buf = instance->work.work.record.data;
    uint32_t pub = SG_FL_OFF_PUBLIC;
    uint32_t flag_addr = pub + 4096u;

    if (nd_storage_read(instance, RES_DEV_FLASH, flag_addr, buf, 8u) < 0) return -1;
    uint32_t stage = 0u;
    for (; stage < 5u; stage++) {
        uint32_t j = 0u;
        while (j < 8u && buf[j] == k_steps[stage]) j++;
        if (j == 8u) break;
    }
    if (stage > 4u) {
        if (nd_storage_erase(instance, RES_DEV_FLASH, flag_addr) < 0) return -1;
        stage = 0u;
    }
    if (stage == 2u || stage == 4u) {
        uint32_t hi = (stage & 4u) ? addr_a : pub;
        if (nd_storage_erase(instance, RES_DEV_FLASH, hi) < 0) return -1;
    }
    for (; stage < 5u; stage++) {
        if (stage >= 1u) {
            uint32_t lo = (stage & 4u) ? pub : addr_a;
            uint32_t hi = (stage & 4u) ? addr_a : pub;
            if (stage & 1u) {
                if (nd_storage_erase(instance, RES_DEV_FLASH, hi) < 0) return -1;
            } else {
                for (uint32_t rem = len; rem > 0u; ) {
                    uint32_t n = rem > 256u ? 256u : rem;
                    if (nd_storage_read(instance, RES_DEV_FLASH, lo, buf, (uint16_t)n) < 0
                        || nd_storage_write(instance, RES_DEV_FLASH, hi, buf, (uint16_t)n) < 0) {
                        return -1;
                    }
                    lo += n; hi += n; rem -= n;
                }
            }
        }
        memset(buf, k_steps[stage + 1u], 8u);
        if (nd_storage_write(instance, RES_DEV_FLASH, flag_addr, buf, 8u) < 0) return -1;
    }
    return 1;
}

uint16_t nd_log_append_rollback(void *ctx, uint32_t index,
                                uint8_t public_flash_name,
                                uint32_t last_time, uint32_t curr_time)
{
    stategrid_context_t *instance = ctx;
    log_pair_t pair;
    (void)public_flash_name;
    if (log_open(instance, index, &pair, 0u) < 0 || !pair.verified) return 0u;
    struct log_manager_t *m = &pair.manager;
    if (m->num == 0u || pair.over_num == 0u) return 0u;

    struct circular_info_t info = { .mode = 0x02u, .end_mark = last_time };
    search_circular(instance, &pair, &info);
    uint16_t last_num = info.valid_num;
    info.end_mark = curr_time;
    search_circular(instance, &pair, &info);
    uint16_t curr_num = info.valid_num;
    if (last_num <= curr_num) return 0u;

    uint32_t w_ptr = (uint32_t)info.read_ptr + curr_num;
    if (w_ptr >= pair.over_num) w_ptr -= pair.over_num;
    m->w_ptr = (uint16_t)w_ptr;
    m->num = curr_num;
    if (curr_num == 0u) { m->r_ptr = 0u; m->w_ptr = 0u; }
    if (log_manager_io(instance, pair.base2, m, 1u) < 0) return 0u;

    uint32_t addr01 = pair.base1 + (uint32_t)m->w_ptr * m->unit_size;
    uint32_t s_len = addr01 & 0xFFFu;
    if (pair.dev1 == RES_DEV_FLASH && s_len > 0u
        && rollback_copy_sector(instance, addr01 - s_len, s_len) < 0) {
        return 0u;
    }
    return (uint16_t)(last_num - curr_num);
}

__attribute__((noinline))
#ifdef __arm__
int16_t nd_log_output_port_arm(uint32_t index, uint8_t *buf,
                               uint16_t buf_size, struct circular_info_t *info)
{
    stategrid_context_t *instance = stategrid_arm_ctx();
#else
int16_t nd_log_output_port(void *ctx, uint32_t index, uint8_t *buf,
                           uint16_t buf_size, struct circular_info_t *info)
{
    stategrid_context_t *instance = ctx;
#endif
    log_pair_t pair;
    if (info == NULL || buf == NULL
        || log_open(instance, index, &pair, 0u) < 0) {
        return -1;
    }
    struct log_manager_t *m = &pair.manager;
    if (info->valid_num == 0u) {
        if (!pair.verified) return -1;
        info->unit_size = m->unit_size;
        info->valid_num = m->num;
        info->read_ptr = m->r_ptr;
        if (info->valid_num == 0u || m->unit_size == 0u) return 0;
        search_circular(instance, &pair, info);
    }
    uint16_t unit = info->unit_size;
    if (info->curr_num >= info->valid_num || unit > buf_size) return 0;
    if (unit == 0u) return -1;
    uint32_t pos = (uint32_t)info->read_ptr + info->curr_num;
    uint32_t ut_ptr = pos >= pair.over_num ? pos - pair.over_num : pos;
    if (nd_storage_read(instance, pair.dev1,
                        pair.base1 + ut_ptr * unit, buf, unit) < 0) {
        return -1;
    }
    info->curr_num++;
    return (int16_t)unit;
}

#ifdef __arm__
int nd_log_clean_port_arm(uint32_t index)
{
    static const uint8_t k_zero[sizeof(struct log_manager_t) + 2u] = { 0 };
    stategrid_context_t *instance = stategrid_arm_ctx();
#else
int nd_log_clean_port(void *ctx, uint32_t index)
{
    static const uint8_t k_zero[sizeof(struct log_manager_t) + 2u] = { 0 };
    stategrid_context_t *instance = ctx;
#endif
    log_pair_t pair;
    if (log_resolve(instance, index, &pair) < 0) return -1;
    return nd_eeprom_storage_write(instance, pair.base2, k_zero,
                                   (uint16_t)sizeof(k_zero)) < 0 ? -1 : 1;
}

/* revise_off < 0: append; revise_off >= 0: revise last record at offset */
static __attribute__((noinline)) int16_t log_write_op(
    void *ctx, uint32_t index, uint8_t *buf, uint16_t unit_size,
    int32_t revise_off)
{
    stategrid_context_t *instance = ctx;
    log_pair_t pair;
    if (buf == NULL || log_open(instance, index, &pair, unit_size) < 0) return -1;
    struct log_manager_t *m = &pair.manager;
    uint32_t off = 0u;
    if (revise_off >= 0) {
        off = (uint32_t)revise_off;
        if (pair.over_num == 0u) return -1;
        if (m->w_ptr == 0u) {
            if (m->num < m->max_num) return -1;
            m->w_ptr = (uint16_t)pair.over_num;
        }
        m->w_ptr--;
    } else {
        uint32_t count = pair.over_num != 0u ? pair.over_num : 1u;
        if (unit_size == 0u || m->w_ptr >= count) return -1;
    }
    if (off + unit_size > m->unit_size) return -1;
    uint32_t addr = pair.base1 + (uint32_t)m->w_ptr * m->unit_size + off;
#ifndef WIN32
    if (revise_off < 0 && pair.dev1 == RES_DEV_FLASH
        && norflash_erase_span(instance, addr, unit_size) < 0) {
        return -1;
    }
#endif
    if (nd_storage_write(instance, pair.dev1, addr, buf, unit_size) < 0) return -1;
    if (revise_off < 0) {
        if (m->num >= m->max_num) {
            m->num = m->max_num;
            if (++m->r_ptr >= pair.over_num) m->r_ptr = 0u;
        } else {
            m->num++;
        }
        if (++m->w_ptr >= pair.over_num) m->w_ptr = 0u;
        if (log_manager_io(instance, pair.base2, m, 1u) < 0) return -1;
    }
    return (int16_t)unit_size;
}

#ifdef __arm__
int16_t nd_log_append_port_arm(uint32_t index, uint8_t *buf, uint16_t unit_size)
{
    return log_write_op(stategrid_arm_ctx(), index, buf, unit_size, -1);
}

int16_t nd_log_append_revise_port_arm(uint32_t index, uint8_t *buf,
                                      uint16_t offset, uint16_t unit_size)
{
    return log_write_op(stategrid_arm_ctx(), index, buf, unit_size, (int32_t)offset);
}
#else
int16_t nd_log_append_port(void *ctx, uint32_t index, uint8_t *buf,
                           uint16_t unit_size)
{
    return log_write_op(ctx, index, buf, unit_size, -1);
}

int16_t nd_log_append_revise_port(void *ctx, uint32_t index, uint8_t *buf,
                                  uint16_t offset, uint16_t unit_size)
{
    return log_write_op(ctx, index, buf, unit_size, (int32_t)offset);
}
#endif
