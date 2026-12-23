#include "resource_tool.h"
#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "targets/metering/stategrid_single/app/storage_device.h"
#include "targets/metering/stategrid_single/board/board_eeprom.h"
#include "targets/metering/stategrid_single/board/board_flash.h"
#include <string.h>
#include "targets/metering/stategrid_single/app/metering/metering_applications.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"
#include "targets/metering/stategrid_single/app/ram_budget.h"
#include "targets/metering/stategrid_single/protocol698/resource_map.h"
#include "targets/metering/stategrid_single/app/protocol/dl698_object_port.h"

#ifdef ND_FIRMWARE_SIM
int nd_sim_malloc_should_fail(void);
#endif
#define eleof(a) (sizeof(a) / sizeof((a)[0]))

struct search_tempinfo_t
{
    uint8_t device_name;
    uint32_t addr;
    uint32_t max_num;
    uint16_t offset;
    uint16_t unit_size;
};

#ifndef ND_RESOURCE_TOOL_TEST
#define RAM_OFF_CACHE  STG_RAM_METADATA_SIZE
#define RAM_OFF_698    (RAM_OFF_CACHE + STG_RAM_CACHE_BLOCK_SIZE)
#define RAM_OFF_645    (RAM_OFF_698 + STG_698_BLOCK_SIZE)
#define RAM_OFF_MBASE  (RAM_OFF_645 + STG_645_BLOCK_SIZE)
#define RAM_OFF_STATIC (RAM_OFF_MBASE)
#define RAM_OFF_MCACHE (RAM_OFF_MBASE + STG_RAM_MBASE_STATIC_SIZE)
#define RAM_OFF_PERS   (RAM_OFF_MCACHE + STG_RAM_MBASE_CACHE_SIZE)

#define EE_OFF_PARAM1    0u
#define EE_OFF_PARAM1_BP 1024u
#define EE_OFF_PARAM     (EE_OFF_PARAM1_BP + 1024u)
#define EE_OFF_STATIC    (EE_OFF_PARAM + 15u * 1024u)
#define EE_OFF_STATIC_BP (EE_OFF_STATIC + STG_RAM_MBASE_STATIC_SIZE)
#define EE_OFF_PERSIST   (EE_OFF_STATIC_BP + STG_RAM_MBASE_STATIC_SIZE)
#define EE_OFF_EVENT     (EE_OFF_PERSIST + STG_RAM_MBASE_PERSISTENT_SIZE)
#define EE_USED          (EE_OFF_EVENT + 26u * 1024u)

#define FL_OFF_FREEZE1   0u
#define FL_SIZE_FREEZE1  ((uint32_t)MinuteFreeze_SECTION_SIZE * 4096u)
#define FL_OFF_FREEZE2   (FL_OFF_FREEZE1 + FL_SIZE_FREEZE1)
#define FL_SIZE_FREEZE2  ((uint32_t)(HourFreeze_SECTION_SIZE + DayFreeze_SECTION_SIZE + MonthFreeze_SECTION_SIZE) * 4096u)
#define FL_OFF_PUBLIC    (FL_OFF_FREEZE2 + FL_SIZE_FREEZE2)
#define FL_SIZE_PUBLIC   (4096u * 2u)
#define FL_USED          (FL_OFF_PUBLIC + FL_SIZE_PUBLIC)

_Static_assert(EE_OFF_PERSIST == 0x450Au, "EEPROM persistent block moved");
_Static_assert(EE_USED < 0xC000u, "EEPROM high water crosses snapshot");

static const resource_device_desc_t k_devices[] = {
    { RES_DEV_RAM, 0, 0, STG_RAM_ARENA_SIZE, STG_RAM_ARENA_SIZE },
    { RES_DEV_EEPROM, 0, 0, BOARD_EEPROM_SIZE, EE_USED },
    { RES_DEV_FLASH, 0, BOARD_FLASH_SECTOR, BOARD_FLASH_SIZE, FL_USED },
};

static const resource_block_desc_t k_blocks[] = {
    { RES_DEV_RAM, control_block_cache, 0, 0, RAM_OFF_CACHE,
      STG_RAM_CACHE_BLOCK_SIZE, NULL },
    { RES_DEV_RAM, control_block_698_name, 0, 0, RAM_OFF_698,
      STG_698_BLOCK_SIZE, NULL },
    { RES_DEV_RAM, control_block_645, 0, 0, RAM_OFF_645,
      STG_645_BLOCK_SIZE, NULL },
    { RES_DEV_RAM, mbase_control_block_name, 0, 0, RAM_OFF_MBASE,
      STG_RAM_MBASE_BLOCK_SIZE, NULL },
    { RES_DEV_RAM, mbase_block_static, 0, 0, RAM_OFF_STATIC,
      STG_RAM_MBASE_STATIC_SIZE, NULL },
    { RES_DEV_RAM, mbase_block_cache, 0, 0, RAM_OFF_MCACHE,
      STG_RAM_MBASE_CACHE_SIZE, NULL },
    { RES_DEV_RAM, mbase_block_persistent, 0, 0, RAM_OFF_PERS,
      STG_RAM_MBASE_PERSISTENT_SIZE, NULL },
    { RES_DEV_EEPROM, mbase_block_parameter_1, 0, 0, EE_OFF_PARAM1,
      1024u, (resource_supply_fn)supply_parameter_1_info },
    { RES_DEV_EEPROM, mbase_block_parameter_1_bp, 0, 0, EE_OFF_PARAM1_BP,
      1024u, (resource_supply_fn)supply_parameter_1_info },
    { RES_DEV_EEPROM, mbase_block_parameter, 0, 0, EE_OFF_PARAM,
      15u * 1024u, (resource_supply_fn)supply_parameter_info },
    { RES_DEV_EEPROM, mbase_block_static_eprom, 0, 0, EE_OFF_STATIC,
      STG_RAM_MBASE_STATIC_SIZE, NULL },
    { RES_DEV_EEPROM, mbase_block_static_eprom_bp, 0, 0, EE_OFF_STATIC_BP,
      STG_RAM_MBASE_STATIC_SIZE, NULL },
    { RES_DEV_EEPROM, mbase_block_persistent_eprom, 0, 0, EE_OFF_PERSIST,
      STG_RAM_MBASE_PERSISTENT_SIZE, NULL },
    { RES_DEV_EEPROM, mbase_block_event, RES_DEV_EEPROM, mbase_block_parameter,
      EE_OFF_EVENT, 26u * 1024u, (resource_supply_fn)supply_event_info },
    { RES_DEV_FLASH, mbase_block_event_flash1, RES_DEV_EEPROM, mbase_block_parameter,
      FL_OFF_FREEZE1, FL_SIZE_FREEZE1, (resource_supply_fn)supply_event_flash_1_info },
    { RES_DEV_FLASH, mbase_block_event_flash2, RES_DEV_EEPROM, mbase_block_parameter,
      FL_OFF_FREEZE2, FL_SIZE_FREEZE2, (resource_supply_fn)supply_event_flash_2_info },
    { RES_DEV_FLASH, public_block_flash, 0, 0, FL_OFF_PUBLIC,
      FL_SIZE_PUBLIC, NULL },
};

static const resource_table_t k_resource_table = { k_devices, (uint8_t)eleof(k_devices), k_blocks, (uint8_t)eleof(k_blocks) };
_Static_assert(eleof(k_blocks) <= eleof(((stategrid_context_t *)0)->resource_used), "k_blocks exceeds resource_used tracking array");

#endif

static const resource_device_desc_t *find_device(const stategrid_context_t *in,
                                                  uint8_t dev)
{
    const resource_table_t *table = in == NULL ? NULL : in->resource_table;
    if (table == NULL) return NULL;
    for (uint8_t i = 0; i < table->device_count; i++) {
        if (table->devices[i].dev == dev) return &table->devices[i];
    }
    return NULL;
}

static const resource_block_desc_t *find_block(const stategrid_context_t *in,
                                               uint8_t dev, uint8_t name,
                                               uint8_t *index)
{
    const resource_table_t *table = in == NULL ? NULL : in->resource_table;
    if (table == NULL) return NULL;
    for (uint8_t i = 0; i < table->block_count; i++) {
        if (table->blocks[i].dev == dev && table->blocks[i].name == name) {
            if (index != NULL) *index = i;
            return &table->blocks[i];
        }
    }
    return NULL;
}

static uint32_t block_base(const stategrid_context_t *in,
                           const resource_block_desc_t *b)
{
    return b->dev == RES_DEV_RAM
               ? (uint32_t)(uintptr_t)in + b->base
               : b->base;
}

static int sim_alloc_check(void)
{
#ifdef ND_FIRMWARE_SIM
    return nd_sim_malloc_should_fail() ? -1 : 0;
#else
    return 0;
#endif
}

int stategrid_res_init(stategrid_context_t *instance,
                       const resource_table_t *table)
{
    if (instance == NULL || table == NULL || table->block_count > eleof(instance->resource_used)) return -1;
    instance->resource_table = table;
    memset(instance->resource_used, 0, sizeof(instance->resource_used));
    for (uint8_t i = 0; i < table->device_count; i++) {
        if (sim_alloc_check() < 0) return -1;
    }
    for (uint8_t i = 0; i < table->block_count; i++) {
        if (sim_alloc_check() < 0) return -1;
    }
    return 0;
}

#ifndef ND_RESOURCE_TOOL_TEST
stategrid_context_t *stategrid_context_create(uint8_t device_name,
    uint32_t first_addr, uint32_t size, uint32_t resource_blok_size,
    uint8_t resource_block_name)
{
    (void)device_name;
    (void)resource_blok_size;
    (void)resource_block_name;
    if (size < sizeof(stategrid_context_t)) return NULL;
    if (sim_alloc_check() < 0) return NULL;
    stategrid_context_t *instance = (stategrid_context_t *)(uintptr_t)first_addr;
    memset(instance, 0, sizeof(*instance));
    instance->board = stategrid_board_root();
    if (stategrid_res_init(instance, &k_resource_table) < 0) return NULL;
    return instance;
}
#endif

void *nd_malloc(stategrid_context_t *instance, uint8_t block_name, uint32_t size)
{
    uint8_t idx = 0;
    const resource_block_desc_t *b = find_block(instance, RES_DEV_RAM,
                                                block_name, &idx);
    if (b == NULL || sim_alloc_check() < 0) return NULL;
    uint32_t align = (uint32_t)sizeof(RES_ALIGN_TYPE);
    uint32_t bytes = ((size + align - 1u) / align) * align;
    uint32_t used = instance->resource_used[idx];
    if (b->size < bytes || used > b->size - bytes) return NULL;
    instance->resource_used[idx] = (uint16_t)(used + bytes);
    uint8_t *p = (uint8_t *)(uintptr_t)(block_base(instance, b) + used);
    memset(p, 0, bytes);
    return p;
}

int do_sum(uint8_t *buff, uint16_t length)
{
    uint16_t result = 0;
    while (length--) result += *buff++;
    return result;
}

static int16_t verify_data_common(stategrid_context_t *instance,
                                  uint8_t device_name, uint32_t addr,
                                  uint16_t offset, uint8_t *buf, uint16_t size,
                                  uint16_t len, int update)
{
    uint16_t checksum = 0xA5A5, rchecksum = 0;
    uint16_t i, u_len, s, m, n, k, cnt;
    uint8_t *s_buf;

    if (instance == NULL || len < 2) return -1;
    s_buf = instance->work.verify;
    if (len <= 128) {
        uint16_t copy = 0;
        if (0x00 > nd_storage_read(instance, device_name, addr, s_buf, len)) return -1;
        if (update) {
            if (offset < sizeof(instance->work.verify)) {
                copy = (uint16_t)(sizeof(instance->work.verify) - offset);
                if (copy > size) copy = size;
                memcpy(s_buf + offset, buf, copy);
            }
        } else {
            if (offset < len && offset < sizeof(instance->work.verify)) {
                copy = (uint16_t)(sizeof(instance->work.verify) - offset);
                if (copy > len - offset) copy = (uint16_t)(len - offset);
                if (copy > size) copy = size;
                memcpy(buf, s_buf + offset, copy);
            }
            if (copy < size) memset(buf + copy, 0, (size_t)(size - copy));
        }
        checksum += do_sum(s_buf, len - 0x02);
        if (update) {
            s_buf[len - 0x02] = (uint8_t)(checksum >> 8);
            s_buf[len - 0x01] = (uint8_t)checksum;
            return 0x00 > nd_storage_write(instance, device_name, addr, s_buf, len) ? -1 : 1;
        }
        rchecksum = ((uint16_t)s_buf[len - 0x02] << 8);
        rchecksum += s_buf[len - 0x01];
        return checksum != rchecksum ? -1 : 1;
    }

    cnt = len / 128;
    s = 0; i = 0; n = 0; m = (uint16_t)(offset & 0x7Fu);
    uint16_t k0 = (uint16_t)(offset >> 7);
    uint16_t k1 = (uint16_t)((offset + size) >> 7);
    for (k = 0; k < cnt + 1; k++) {
        u_len = (k == cnt) ? (len % 128) : 128;
        if (0x00 > nd_storage_read(instance, device_name, addr + k * 128, s_buf, u_len)) return -1;
        if ((k >= k0) && (k <= k1)) {
            while (s < size) {
                if (update) s_buf[m++] = buf[s++];
                else buf[s++] = s_buf[m++];
                if (m == u_len) { m = 0; break; }
            }
        }
        for (n = 0; (n < u_len) && (i < len); n++, i++) {
            if (i < len - 0x02) checksum += s_buf[n];
            if (i == len - 0x02) {
                if (update) s_buf[n] = (uint8_t)(checksum >> 8);
                else rchecksum = ((uint16_t)s_buf[n] << 8);
            }
            if (i == len - 0x01) {
                if (update) s_buf[n] = (uint8_t)checksum;
                else rchecksum += s_buf[n];
            }
        }
        if (update && 0x00 > nd_storage_write(instance, device_name, addr + k * 128, s_buf, u_len)) return -1;
    }
    if (update) return 1;
    return checksum == rchecksum ? 1 : -1;
}

static int16_t verify_data(stategrid_context_t *instance, uint8_t device_name,
                           uint32_t addr, uint16_t offset, uint8_t *buf,
                           uint16_t size, uint16_t len)
{
    return verify_data_common(instance, device_name, addr, offset, buf, size, len, 0);
}

static int16_t update_verify(stategrid_context_t *instance, uint8_t device_name,
                             uint32_t addr, uint16_t offset, uint8_t *buf,
                             uint16_t size, uint16_t len)
{
    return verify_data_common(instance, device_name, addr, offset, buf, size, len, 1);
}

int16_t get_block_frist_addr(stategrid_context_t *instance, uint8_t device_name,
                             uint8_t block_name, uint32_t *addr)
{
    const resource_block_desc_t *b = find_block(instance, device_name, block_name, NULL);
    if (b == NULL || addr == NULL) return -1;
    *addr = block_base(instance, b);
    return 1;
}

int get_device_used(stategrid_context_t *instance, uint8_t device_name,
                    uint32_t *used)
{
    const resource_device_desc_t *d = find_device(instance, device_name);
    if (d == NULL || used == NULL) return -1;
    *used = d->used;
    return 1;
}

static int16_t block_transfer(stategrid_context_t *instance, uint32_t res,
                              uint8_t *buf, uint32_t buf_size, int write)
{
    uint8_t dev = (uint8_t)(res >> 24);
    if (find_device(instance, dev) == NULL) return -1;
    const resource_block_desc_t *b = find_block(instance, dev,
                                                (uint8_t)(res >> 16), NULL);
    if (b != NULL && buf_size <= b->size) {
        uint32_t addr = block_base(instance, b);
        int rc = write ? nd_storage_write(instance, dev, addr, buf, b->size)
                       : nd_storage_read(instance, dev, addr, buf, b->size);
        return rc == 0 ? 1 : -1;
    }
    return 1;
}

int16_t nd_get_block(stategrid_context_t *instance, uint32_t res,
                     uint8_t *buf, uint32_t buf_size)
{
    return block_transfer(instance, res, buf, buf_size, 0);
}

int16_t nd_set_block(stategrid_context_t *instance, uint32_t res,
                     uint8_t *buf, uint32_t buf_size)
{
    return block_transfer(instance, res, buf, buf_size, 1);
}

#ifndef ND_RESOURCE_TOOL_TEST
int16_t nd_size(void *instance, uint8_t *buf, uint32_t id)
{
    return (int16_t)nd_sg698_resource(instance, id, buf, 0, NULL,
                                      RESOURCE_MAP_GET);
}
#endif

uint32_t get_curr_mark(stategrid_context_t *instance, uint8_t device_name, uint32_t addr)
{
    uint8_t buf[4] = { 0 };
    (void)nd_storage_read(instance, device_name, addr, buf, 0x04);
    return buf_to_uint32_msb(buf);
}

static uint32_t mark_at(stategrid_context_t *instance,
                        const struct search_tempinfo_t *info, uint16_t ptr)
{
    return get_curr_mark(instance, info->device_name,
                         info->addr + info->offset + ptr * info->unit_size);
}

uint16_t search_enum_way(stategrid_context_t *instance, uint32_t key, uint16_t start, uint16_t end, struct search_tempinfo_t *info, uint8_t direct)
{
    uint16_t ptr, next_ptr;
    uint32_t cmp, next_cmp;
    ptr = end;
    next_ptr = ((start + 1) > end) ? start : (end - 1);
    cmp = mark_at(instance, info, ptr);
    while (next_ptr >= start) {
        next_cmp = mark_at(instance, info, next_ptr);
        if (cmp == key) return ptr;
        if ((key >= next_cmp) && (key < cmp)) {
            if (key == next_cmp) return next_ptr;
            return (direct == 0x00) ? ptr : next_ptr;
        }
        ptr = next_ptr;
        cmp = next_cmp;
        if (next_ptr == 0x00) return 0xFFFF;
        next_ptr--;
    }
    return 0xFFFF;
}

uint16_t search_mid_way(stategrid_context_t *instance, uint32_t key, uint16_t start, uint16_t end, struct search_tempinfo_t *info, uint8_t direct)
{
    uint16_t min_ptr = start, max_ptr = end, mid_ptr = 0xFFFF;
    uint32_t mid_cmp, temp_cmp;
    while ((direct < 0x02) && (max_ptr >= min_ptr)) {
        mid_ptr = (min_ptr + max_ptr) / 2;
        mid_cmp = mark_at(instance, info, mid_ptr);
        if (mid_cmp == key) return mid_ptr;
        if (key > mid_cmp) {
            if (mid_ptr == max_ptr) return 0xFFFF;
            min_ptr = mid_ptr + 1;
            temp_cmp = mark_at(instance, info, min_ptr);
            if (key == temp_cmp) return min_ptr;
            if (key < temp_cmp) return (uint16_t)(min_ptr - direct);
        } else {
            if (mid_ptr == min_ptr) return 0xFFFF;
            max_ptr = mid_ptr - 0x01;
            temp_cmp = mark_at(instance, info, max_ptr);
            if (key == temp_cmp) return max_ptr;
            if (key > temp_cmp) return (uint16_t)(mid_ptr - direct);
        }
    }
    return mid_ptr;
}

static int __search_smoke(stategrid_context_t *instance, struct circular_info_t *info, struct search_tempinfo_t *tempinfo, uint16_t *sptr, uint8_t mode)
{
    uint32_t t1 = mark_at(instance, tempinfo, sptr[0]);
    uint32_t t2 = mark_at(instance, tempinfo, sptr[1]);
    if (info->end_mark < info->start_mark) return -1;
    if (mode == 0x00) {
        if (info->start_mark <= t1) info->start_mark = t1;
        if (info->end_mark >= t2) info->end_mark = t2;
        if ((info->start_mark > t2) || (info->end_mark < t1)) return -1;
    } else if (mode == 0x02) {
        uint32_t t3 = mark_at(instance, tempinfo, sptr[2]);
        uint32_t t4 = mark_at(instance, tempinfo, sptr[3]);
        if (info->start_mark <= t3) info->start_mark = t3;
        if (info->end_mark >= t2) info->end_mark = t2;
        if ((info->start_mark > t4) && (info->start_mark <= t1)) info->start_mark = t1;
        if ((info->end_mark >= t4) && (info->end_mark < t1)) info->end_mark = t4;
        if ((info->start_mark > t2) || (info->end_mark < t3)) return -1;
    }
    return 1;
}

static int16_t __search_circular(stategrid_context_t *instance, struct circular_info_t *info, struct log_manager_t *manager, struct search_tempinfo_t *tempinfo,
    uint16_t (*fun)(stategrid_context_t *, uint32_t, uint16_t, uint16_t, struct search_tempinfo_t *, uint8_t))
{
    uint16_t ptr[4] = { manager->r_ptr, 0x00, 0x00, 0x00 };
    uint16_t start_ptr, end_ptr;
    uint8_t cnt = 0x00, start_mark = 0, end_mark = 0;
    if (manager->w_ptr > 0x00) ptr[1] = manager->w_ptr - 0x01;
    if ((manager->r_ptr >= manager->w_ptr) && (manager->num == manager->max_num)) {
        ptr[0] = 0x00;
        ptr[2] = manager->r_ptr;
        ptr[3] = tempinfo->max_num - 0x01;
        if (manager->w_ptr == 0x00) {
            ptr[0] = manager->r_ptr;
            ptr[1] = tempinfo->max_num - 0x01;
        }
        cnt = 0x02;
    }
    if (0x00 > __search_smoke(instance, info, tempinfo, ptr, cnt)) {
        info->read_ptr = 0x00;
        info->valid_num = 0x00;
        return 0x00;
    }
    start_ptr = fun(instance, info->start_mark, ptr[0], ptr[1], tempinfo, 0x00);
    if ((start_ptr == 0xFFFF) && (cnt == 0x02)) {
        start_ptr = fun(instance, info->start_mark, ptr[2], ptr[3], tempinfo, 0x00);
        start_mark = 1;
    }
    end_ptr = fun(instance, info->end_mark, ptr[0], ptr[1], tempinfo, 0x01);
    if ((end_ptr == 0xFFFF) && (cnt == 0x02)) {
        end_ptr = fun(instance, info->end_mark, ptr[2], ptr[3], tempinfo, 0x01);
        end_mark = 1;
    }
    if ((start_ptr != 0xFFFF) && (end_ptr != 0xFFFF)) {
        info->read_ptr = start_ptr;
        if (end_ptr >= start_ptr) info->valid_num = end_ptr - start_ptr + 0x01;
        else if ((cnt == 0x02) && (start_mark == 1) && (end_mark == 0))
            info->valid_num = end_ptr + tempinfo->max_num - start_ptr + 0x01;
        else { info->read_ptr = 0; info->valid_num = 0; }
    } else { info->read_ptr = 0; info->valid_num = 0; }
    return 0x00;
}

int16_t search_circular(stategrid_context_t *instance, uint8_t device_name, uint32_t addr, struct circular_info_t *info, struct log_manager_t *manager, uint32_t max_num)
{
    struct search_tempinfo_t tempinfo = {
        .device_name = device_name, .addr = addr, .max_num = max_num,
        .offset = 0, .unit_size = manager->unit_size,
    };
    if (info != NULL) {
        switch (info->mode) {
        case 0x00: return 0x00;
        case 0x01:
        case 0x02:
            tempinfo.offset = info->mode == 0x01 ? CIRCULAR_OFFSET_SEQUENCE
                                                 : CIRCULAR_OFFSET_TIME;
            return __search_circular(instance, info, manager, &tempinfo, search_mid_way);
        case 0x03:
            tempinfo.offset = 0x04;
            return __search_circular(instance, info, manager, &tempinfo, search_enum_way);
        default: break;
        }
    }
    return -1;
}

#ifndef WIN32
static int application_norflash_erase(stategrid_context_t *instance, uint8_t device_name, uint32_t addr, uint32_t len)
{
    uint32_t temp = ((addr + len) / 4096) * 4096;
    if ((addr <= temp) && (addr + len > temp)) {
        return nd_storage_erase(instance, device_name, temp) == 0 ? 1 : -1;
    }
    return 1;
}
#endif

typedef struct {
    const resource_block_desc_t *b1;
    const resource_block_desc_t *b2;
    uint32_t base1;
    uint32_t base2;
    uint32_t len1;
    uint32_t depth;
} log_pair_t;

static int log_resolve(stategrid_context_t *instance, uint32_t index, log_pair_t *out)
{
    const resource_block_desc_t *b1 = find_block(instance, (uint8_t)(index >> 24),
                                                 (uint8_t)(index >> 16), NULL);
    if (b1 == NULL || b1->hook == NULL) return -1;
    uint32_t addr01 = 0, len01 = 0, depth = 0;
    (void)b1->hook(instance, (uint16_t)index, &addr01, &len01, &depth);
    const resource_block_desc_t *b2 = find_block(instance, b1->rel_dev, b1->rel_name, NULL);
    if (b2 == NULL || b2->hook == NULL) return -1;
    uint32_t addr02 = 0, len02 = 0;
    (void)b2->hook(instance, (uint16_t)index, &addr02, &len02, NULL);
    if (len02 != sizeof(struct log_manager_t) + 2) return -1;
    out->b1 = b1; out->b2 = b2;
    out->base1 = block_base(instance, b1) + addr01;
    out->base2 = block_base(instance, b2) + addr02;
    out->len1 = len01; out->depth = depth;
    return 0;
}

static int log_manager_read(stategrid_context_t *instance, uint32_t index,
                            log_pair_t *pair, struct log_manager_t *manager,
                            int *verified)
{
    memset((uint8_t *)manager, 0x00, sizeof(*manager));
    if (log_resolve(instance, index, pair) < 0) return -1;
    *verified = 0x00 > verify_data(instance, pair->b2->dev, pair->base2, 0x00,
                                   (uint8_t *)manager, sizeof(*manager),
                                   sizeof(*manager) + 0x02) ? 0 : 1;
    return 0;
}

static __attribute__((noinline)) int log_prepare(stategrid_context_t *instance, uint32_t index,
                       log_pair_t *pair, struct log_manager_t *manager,
                       uint16_t unit_size, uint32_t *over_num)
{
    int verified;
    if (log_manager_read(instance, index, pair, manager, &verified) < 0) return -1;
    if (!verified) {
        manager->max_num = (uint16_t)pair->depth;
        manager->unit_size = unit_size;
        manager->num = 0; manager->r_ptr = 0; manager->w_ptr = 0;
    }
    *over_num = manager->unit_size != 0 ? pair->len1 / manager->unit_size : 0;
    return 0;
}

static int16_t log_append_engine(stategrid_context_t *instance, uint32_t index, uint8_t *buf, uint16_t unit_size)
{
    struct log_manager_t manager;
    log_pair_t pair;
    uint32_t over_num;
    if (log_prepare(instance, index, &pair, &manager, unit_size, &over_num) < 0) return -1;
    uint32_t addr = pair.base1 + manager.w_ptr * manager.unit_size;
#ifndef WIN32
    if (pair.b1->dev == RES_DEV_FLASH) {
        if (0x00 > application_norflash_erase(instance, pair.b1->dev, addr, unit_size)) return -1;
    }
#endif
    if (0x00 > nd_storage_write(instance, pair.b1->dev, addr, buf, unit_size)) return -1;
    if (manager.num >= manager.max_num) {
        manager.num = manager.max_num;
        manager.r_ptr++;
    } else manager.num++;
    if (manager.r_ptr >= over_num) manager.r_ptr = 0;
    manager.w_ptr++;
    if (manager.w_ptr >= over_num) manager.w_ptr = 0;
    if (0x00 > update_verify(instance, pair.b2->dev, pair.base2, 0x00,
                             (uint8_t *)&manager, sizeof(manager),
                             sizeof(manager) + 0x02)) return -1;
    return (int16_t)unit_size;
}

static int16_t log_append_revise_engine(stategrid_context_t *instance, uint32_t index, uint8_t *buf, uint16_t offset, uint16_t unit_size)
{
    struct log_manager_t manager;
    log_pair_t pair;
    uint32_t over_num;
    if (log_prepare(instance, index, &pair, &manager, unit_size, &over_num) < 0) return -1;
    if ((manager.num >= manager.max_num) && (manager.w_ptr == 0x00)) {
        manager.w_ptr = (uint16_t)(over_num - 0x01);
    } else {
        if (manager.w_ptr == 0x00) return -1;
        manager.w_ptr--;
    }
    uint32_t addr = pair.base1 + manager.w_ptr * manager.unit_size + offset;
    if (0x00 > nd_storage_write(instance, pair.b1->dev, addr, buf, unit_size)) return -1;
    return (int16_t)unit_size;
}

static int16_t log_output_engine(stategrid_context_t *instance, uint32_t index, uint8_t *buf, uint16_t buf_size, struct circular_info_t *info)
{
    struct log_manager_t manager;
    log_pair_t pair;
    int verified;
    if (info == NULL || log_manager_read(instance, index, &pair, &manager, &verified) < 0) return -1;
    if (info->valid_num == 0x00) {
        if (!verified) return -1;
        info->unit_size = manager.unit_size;
        info->valid_num = manager.num;
        info->read_ptr = manager.r_ptr;
        if ((info->valid_num == 0x00) || (manager.unit_size == 0x00)) return 0x00;
        search_circular(instance, pair.b1->dev, pair.base1, info, &manager,
                        pair.len1 / manager.unit_size);
    }
    if (info->curr_num >= info->valid_num) return 0;
    if (info->unit_size > buf_size) return 0;
    if (info->unit_size == 0x00) return -1;
    uint32_t over_num = pair.len1 / info->unit_size;
    uint32_t pos = (uint32_t)info->read_ptr + info->curr_num;
    uint16_t ut_ptr = (uint16_t)(pos >= over_num ? pos - over_num : pos);
    if (0x00 > nd_storage_read(instance, pair.b1->dev,
                               pair.base1 + ut_ptr * info->unit_size, buf,
                               info->unit_size)) return -1;
    info->curr_num++;
    return (int16_t)info->unit_size;
}

static int copy_span(stategrid_context_t *instance, uint8_t dev,
                     uint32_t src, uint32_t dst, int32_t len, uint8_t *buf)
{
    int32_t offset = 0, s_len = len;
    while (s_len > 0) {
        uint16_t size = s_len > 256 ? 256 : (uint16_t)s_len;
        if (0x00 > nd_storage_read(instance, dev, src + offset, buf, size)) return -1;
        if (0x00 > nd_storage_write(instance, dev, dst + offset, buf, size)) return -1;
        offset += size; s_len -= size;
    }
    return 0;
}

static int write_step(stategrid_context_t *instance, uint8_t dev,
                      uint32_t addr, uint8_t value)
{
    uint8_t step[8];
    for (uint8_t i = 0; i < 8; i++) step[i] = value;
    return 0x00 > nd_storage_write(instance, dev, addr, step, 8) ? -1 : 0;
}

static uint8_t step_level(const uint8_t step[8])
{
    uint8_t value = step[0];
    if (value != 0xFF && value != 0xFC && value != 0xF8 &&
        value != 0xF0 && value != 0xE0) return 0;
    for (uint8_t i = 1; i < 8; i++) {
        if (step[i] != value) return 0;
    }
    return value;
}

static int16_t data_handling(stategrid_context_t *instance, uint32_t addr_a, uint32_t addr_b, int32_t len, uint8_t dev)
{
    if (instance == NULL) return -1;
    uint8_t *buf = instance->work.work.record.data;
    uint32_t flag_addr = addr_b + 4096;
    uint8_t step[8];
    if (0x00 > nd_storage_read(instance, dev, flag_addr, step, 8)) return -1;
    uint8_t level = step_level(step);
    if (level == 0) {
        if (0x00 > nd_storage_erase(instance, dev, flag_addr)) return -1;
        if (write_step(instance, dev, flag_addr, 0xFC) < 0) return -1;
        level = 0xFC;
    }
    switch (level) {
    case 0xFF:
        if (write_step(instance, dev, flag_addr, 0xFC) < 0) return -1;
        /* fall through */
    case 0xFC:
        if (0x00 > nd_storage_erase(instance, dev, addr_b)) return -1;
        if (write_step(instance, dev, flag_addr, 0xF8) < 0) return -1;
        /* fall through */
    case 0xF8:
        if (copy_span(instance, dev, addr_a, addr_b, len, buf) < 0) return -1;
        if (write_step(instance, dev, flag_addr, 0xF0) < 0) return -1;
        /* fall through */
    case 0xF0:
        if (0x00 > nd_storage_erase(instance, dev, addr_a)) return -1;
        if (write_step(instance, dev, flag_addr, 0xE0) < 0) return -1;
        /* fall through */
    case 0xE0:
        if (copy_span(instance, dev, addr_b, addr_a, len, buf) < 0) return -1;
        if (write_step(instance, dev, flag_addr, 0x00) < 0) return -1;
        break;
    default: break;
    }
    return 1;
}

uint16_t nd_log_append_rollback(void *ctx, uint32_t index, uint8_t public_flash_name, uint32_t last_time, uint32_t curr_time)
{
    stategrid_context_t *instance = ctx;
    struct log_manager_t manager;
    log_pair_t pair;
    int verified;
    if (log_manager_read(instance, index, &pair, &manager, &verified) < 0 ||
        !verified) return 0;
    if ((manager.num == 0x00) || (manager.unit_size == 0x00)) return 0x00;
    uint32_t over_num = pair.len1 / manager.unit_size;
    struct circular_info_t info = {
        .mode = 0x02, .unit_size = manager.unit_size, .start_mark = 0,
        .end_mark = last_time, .read_ptr = manager.r_ptr,
        .curr_num = 0, .valid_num = manager.num,
    };
    search_circular(instance, pair.b1->dev, pair.base1, &info, &manager, over_num);
    uint16_t last_num = info.valid_num;
    info.end_mark = curr_time;
    search_circular(instance, pair.b1->dev, pair.base1, &info, &manager, over_num);
    uint16_t curr_num = info.valid_num;
    if (last_num <= curr_num) return 0;
    uint32_t w_ptr = info.read_ptr + curr_num;
    if (w_ptr >= over_num) w_ptr -= over_num;
    manager.w_ptr = (uint16_t)w_ptr;
    manager.num = curr_num;
    if (manager.num == 0) { manager.r_ptr = 0; manager.w_ptr = 0; }
    if (0x00 > update_verify(instance, pair.b2->dev, pair.base2, 0x00,
                             (uint8_t *)&manager, sizeof(manager),
                             sizeof(manager) + 0x02)) return 0;
    const resource_block_desc_t *b3 = find_block(instance, pair.b1->dev,
                                                 public_flash_name, NULL);
    if (b3 == NULL) return 0;
    uint32_t addr01 = pair.base1 + manager.w_ptr * manager.unit_size;
    int32_t s_len = (int32_t)(addr01 % 4096);
    addr01 -= (uint32_t)s_len;
    if (s_len > 0) {
        if (0x00 > data_handling(instance, addr01,
                                 block_base(instance, b3), s_len,
                                 pair.b1->dev)) return 0;
    }
    return (uint16_t)(last_num - curr_num);
}

static int log_clean_engine(stategrid_context_t *instance, uint32_t index)
{
    log_pair_t pair;
    uint8_t buf[20];
    if (log_resolve(instance, index, &pair) < 0) return -1;
    memset(buf, 0x00, 20);
    uint32_t len02 = sizeof(struct log_manager_t) + 2;
    if (0x00 > nd_storage_write(instance, pair.b2->dev, pair.base2, buf, (uint16_t)len02)) return -1;
    return 1;
}

static int block_ref(stategrid_context_t *instance, uint32_t index,
                     const resource_block_desc_t **out, uint8_t *dev,
                     uint32_t *base)
{
    uint8_t device = (uint8_t)(index >> 24);
    const resource_block_desc_t *b = find_block(instance, device,
                                                (uint8_t)(index >> 16), NULL);
    if (b == NULL || b->hook == NULL) return -1;
    *out = b;
    if (dev != NULL) *dev = device;
    *base = block_base(instance, b);
    return 0;
}

static int16_t index_transfer(stategrid_context_t *instance, uint32_t index,
                              uint8_t *buf, uint16_t size, int write)
{
    const resource_block_desc_t *b;
    uint8_t dev;
    uint32_t len = 0, addr = 0, offset = 0, base = 0;
    if (block_ref(instance, index, &b, &dev, &base) < 0) return -1;
    if (0x00 > b->hook(instance, (uint16_t)index, &addr, &len, &offset)) return -1;
    addr += base;
    if (addr + offset + size > base + b->size) return -1;
    int rc = write ? update_verify(instance, dev, addr, (uint16_t)offset, buf, size, (uint16_t)len)
                   : verify_data(instance, dev, addr, (uint16_t)offset, buf, size, (uint16_t)len);
    return 0x00 > rc ? -1 : (int16_t)size;
}

int16_t nd_get_index_port(void *ctx, uint32_t index, uint8_t *buf, uint16_t size)
{
    stategrid_context_t *instance = ctx;
    int16_t ret = index_transfer(instance, index, buf, size, 0);
    if (((uint8_t)(index >> 16)) == mbase_block_parameter_1 && ret < 0)
        ret = index_transfer(instance, index + (1 << 16), buf, size, 0);
    return ret;
}

int16_t nd_set_index_port(void *ctx, uint32_t index, uint8_t *buf, uint16_t size)
{
    stategrid_context_t *instance = ctx;
    int16_t ret = index_transfer(instance, index, buf, size, 1);
    if (((uint8_t)(index >> 16)) == mbase_block_parameter_1 && ret >= 0)
        ret = index_transfer(instance, index + (1 << 16), buf, size, 1);
    return ret;
}

static int16_t offset_transfer(stategrid_context_t *instance, uint32_t offset,
                               uint8_t *buf, uint16_t len, int write)
{
    uint8_t dev = (uint8_t)(offset >> 24);
    const resource_block_desc_t *b = find_block(instance, dev,
                                                (uint8_t)(offset >> 16), NULL);
    if (b == NULL || find_device(instance, dev) == NULL) return -1;
    uint32_t base = block_base(instance, b);
    uint32_t addr = base + (uint16_t)offset;
    if (addr + len > base + b->size) return -1;
    int rc = write ? nd_storage_write(instance, dev, addr, buf, len)
                   : nd_storage_read(instance, dev, addr, buf, len);
    return 0x00 > rc ? -1 : (int16_t)len;
}

int16_t nd_get_offset_port(void *ctx, uint32_t offset, uint8_t *buf, uint16_t len)
{
    return offset_transfer((stategrid_context_t *)ctx, offset, buf, len, 0);
}

int16_t nd_set_offset_port(void *ctx, uint32_t offset, uint8_t *buf, uint16_t len)
{
    stategrid_context_t *instance = ctx;
    struct mbase_control_block_t *mbase_cb = instance->mbase;
    uint32_t end_addr = nd_mbase_offset_static_chksum();
    uint8_t block_name = (uint8_t)(offset >> 16);
    int16_t ret = offset_transfer(instance, offset, buf, len, 1);
    if (0x00 > ret) return -1;
    if (block_name == mbase_block_static_eprom) {
        if ((offset & 0x000000FFu) < end_addr) {
            nd_mbase_static_chksum(mbase_cb) = do_block_static_checksum(instance);
            uint32_t chkaddr = ((uint32_t)(RES_DEV_EEPROM << 24)
                                + ((uint32_t)mbase_block_static_eprom << 16)
                                + nd_mbase_offset_static_chksum());
            ret = offset_transfer(instance, chkaddr,
                                  (uint8_t *)&nd_mbase_static_chksum(mbase_cb), 4, 1);
            if (0x00 > ret) return -1;
            ret = offset_transfer(instance, offset + (1 << 16), buf, len, 1);
            if (0x00 > ret) return -1;
            chkaddr += ((uint32_t)(mbase_block_static_eprom_bp - mbase_block_static_eprom) << 16);
            ret = offset_transfer(instance, chkaddr,
                                  (uint8_t *)&nd_mbase_static_chksum(mbase_cb), 4, 1);
        }
    }
    return ret;
}

__attribute__((noinline))
int16_t nd_get_index_e2p_port(void *ctx, uint8_t *buf, uint8_t block_name, uint16_t id, uint16_t len)
{
    uint32_t s_index = ((RES_DEV_EEPROM << 24) + (block_name << 16) + id);
    return nd_get_index_port(ctx, s_index, buf, len);
}

__attribute__((noinline))
int16_t nd_set_index_e2p_port(void *ctx, uint8_t *buf, uint8_t block_name, uint16_t id, uint16_t len)
{
    uint32_t s_index = ((RES_DEV_EEPROM << 24) + (block_name << 16) + id);
    return nd_set_index_port(ctx, s_index, buf, len);
}

static int flash_ref(stategrid_context_t *instance, uint8_t blockname,
                     uint32_t addr_offset, uint16_t len, uint32_t *addr)
{
    const resource_block_desc_t *b = find_block(instance, RES_DEV_FLASH, blockname, NULL);
    if (b == NULL) return -1;
    uint32_t base = block_base(instance, b);
    uint32_t target = base + addr_offset;
    if (target + len > base + b->size) return -1;
    *addr = target;
    return 0;
}

int16_t nd_set_offset_flash_port(void *ctx, uint8_t blockname, uint32_t addr_offset, uint8_t *buf, uint16_t len, uint8_t check_erase)
{
    stategrid_context_t *instance = ctx;
    uint32_t addr;
    if (flash_ref(instance, blockname, addr_offset, len, &addr) < 0) return -1;
#ifndef WIN32
    if (check_erase && 0x00 > application_norflash_erase(instance, RES_DEV_FLASH, addr, len)) return -1;
#endif
    if (0x00 > nd_storage_write(instance, RES_DEV_FLASH, addr, buf, len)) return -1;
    return len;
}

int16_t nd_get_offset_flash_port(void *ctx, uint8_t blockname, uint32_t addr_offset, uint8_t *buf, uint16_t len)
{
    stategrid_context_t *instance = ctx;
    uint32_t addr;
    if (flash_ref(instance, blockname, addr_offset, len, &addr) < 0) return -1;
    if (0x00 > nd_storage_read(instance, RES_DEV_FLASH, addr, buf, len)) return -1;
    return len;
}

__attribute__((noinline))
int16_t nd_log_output_port(void *ctx, uint32_t index, uint8_t *buf,
                           uint16_t buf_size, struct circular_info_t *info)
{
    return log_output_engine((stategrid_context_t *)ctx, index, buf, buf_size, info);
}

__attribute__((noinline))
int nd_log_clean_port(void *ctx, uint32_t index)
{
    return log_clean_engine((stategrid_context_t *)ctx, index);
}

__attribute__((noinline))
int16_t nd_log_append_port(void *ctx, uint32_t index, uint8_t *buf, uint16_t unit_size)
{
    return log_append_engine((stategrid_context_t *)ctx, index, buf, unit_size);
}

__attribute__((noinline))
int16_t nd_log_append_revise_port(void *ctx, uint32_t index, uint8_t *buf, uint16_t offset, uint16_t unit_size)
{
    return log_append_revise_engine((stategrid_context_t *)ctx, index, buf, offset, unit_size);
}
