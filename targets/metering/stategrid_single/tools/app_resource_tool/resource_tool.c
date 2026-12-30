#include "resource_tool.h"
#include "components/core/utils/utils.h"
#include "components/profiles/stategrid_single/include/resource_ids.h"
#include "components/profiles/stategrid_single/include/resource_blocks.h"
#include "components/profiles/stategrid_single/include/port.h"
#include "components/profiles/stategrid_single/persistence/meter_base_view.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "targets/metering/stategrid_single/app/sg_param_store.h"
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

#define EE_OFF_PARAM1    SG_EE_OFF_PARAM1
#define EE_OFF_PARAM1_BP SG_EE_OFF_PARAM1_BP
#define EE_OFF_PARAM     SG_EE_OFF_PARAM
#define EE_OFF_STATIC    SG_EE_OFF_STATIC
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
      1024u, NULL },
    { RES_DEV_EEPROM, mbase_block_parameter_1_bp, 0, 0, EE_OFF_PARAM1_BP,
      1024u, NULL },
    { RES_DEV_EEPROM, mbase_block_parameter, 0, 0, EE_OFF_PARAM,
      15u * 1024u, NULL },
    { RES_DEV_EEPROM, mbase_block_static_eprom, 0, 0, EE_OFF_STATIC,
      STG_RAM_MBASE_STATIC_SIZE, NULL },
    { RES_DEV_EEPROM, mbase_block_static_eprom_bp, 0, 0, EE_OFF_STATIC_BP,
      STG_RAM_MBASE_STATIC_SIZE, NULL },
    { RES_DEV_EEPROM, mbase_block_persistent_eprom, 0, 0, EE_OFF_PERSIST,
      STG_RAM_MBASE_PERSISTENT_SIZE, NULL },
    { RES_DEV_EEPROM, mbase_block_event, RES_DEV_EEPROM, mbase_block_parameter,
      EE_OFF_EVENT, 26u * 1024u, NULL },
    { RES_DEV_FLASH, mbase_block_event_flash1, RES_DEV_EEPROM, mbase_block_parameter,
      FL_OFF_FREEZE1, FL_SIZE_FREEZE1, NULL },
    { RES_DEV_FLASH, mbase_block_event_flash2, RES_DEV_EEPROM, mbase_block_parameter,
      FL_OFF_FREEZE2, FL_SIZE_FREEZE2, NULL },
    { RES_DEV_FLASH, public_block_flash, 0, 0, FL_OFF_PUBLIC,
      FL_SIZE_PUBLIC, NULL },
};

static const resource_table_t k_resource_table = {
    k_devices, (uint8_t)eleof(k_devices), k_blocks, (uint8_t)eleof(k_blocks)
};
_Static_assert(eleof(k_blocks) <= eleof(((stategrid_context_t *)0)->resource_used),
               "k_blocks exceeds stategrid_context_t.resource_used slots");

#endif

static const resource_device_desc_t *find_device(const stategrid_context_t *in,
                                                  uint8_t dev)
{
    const resource_table_t *table = in == NULL ? NULL : in->resource_table;
    if (table == NULL) return NULL;
    const resource_device_desc_t *d = table->devices;
    for (uint8_t i = 0; i < table->device_count; i++, d++) {
        if (d->dev == dev) return d;
    }
    return NULL;
}

static const resource_block_desc_t *find_block(const stategrid_context_t *in,
                                               uint8_t dev, uint8_t name,
                                               uint8_t *index)
{
    const resource_table_t *table = in == NULL ? NULL : in->resource_table;
    if (table == NULL) return NULL;
    const resource_block_desc_t *b = table->blocks;
    for (uint8_t i = 0; i < table->block_count; i++, b++) {
        if (b->dev == dev && b->name == name) {
            if (index != NULL) *index = i;
            return b;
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
    if (instance == NULL || table == NULL) return -1;
    if (table->block_count > eleof(instance->resource_used)) return -1;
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
    uint8_t idx;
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
    if (b == NULL || buf == NULL || buf_size == 0u || buf_size > b->size) return -1;
    uint32_t addr = block_base(instance, b);
    int rc = write ? nd_storage_write(instance, dev, addr, buf, (uint16_t)buf_size)
                   : nd_storage_read(instance, dev, addr, buf, (uint16_t)buf_size);
    return rc == 0 ? 1 : -1;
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

static uint32_t mark_at(stategrid_context_t *instance,
                        const struct search_tempinfo_t *info, uint16_t ptr)
{
    uint8_t buf[4] = { 0 };
    uint32_t addr = info->addr + info->offset + ptr * info->unit_size;
    (void)nd_storage_read(instance, info->device_name, addr, buf, 0x04);
    return buf_to_uint32_msb(buf);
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

static uint16_t search_dispatch(uint8_t use_enum, stategrid_context_t *instance, uint32_t key, uint16_t start, uint16_t end, struct search_tempinfo_t *tempinfo, uint8_t direct)
{
    return use_enum ? search_enum_way(instance, key, start, end, tempinfo, direct)
                    : search_mid_way(instance, key, start, end, tempinfo, direct);
}

static int16_t __search_circular(stategrid_context_t *instance, struct circular_info_t *info, struct log_manager_t *manager, struct search_tempinfo_t *tempinfo, uint8_t use_enum)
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
    uint32_t t1 = mark_at(instance, tempinfo, ptr[0]);
    uint32_t t2 = mark_at(instance, tempinfo, ptr[1]);
    if (info->end_mark < info->start_mark) goto zero;
    if (cnt == 0x00) {
        if (info->start_mark <= t1) info->start_mark = t1;
        if (info->end_mark >= t2) info->end_mark = t2;
        if ((info->start_mark > t2) || (info->end_mark < t1)) goto zero;
    } else {
        uint32_t t3 = mark_at(instance, tempinfo, ptr[2]);
        uint32_t t4 = mark_at(instance, tempinfo, ptr[3]);
        if (info->start_mark <= t3) info->start_mark = t3;
        if (info->end_mark >= t2) info->end_mark = t2;
        if ((info->start_mark > t4) && (info->start_mark <= t1)) info->start_mark = t1;
        if ((info->end_mark >= t4) && (info->end_mark < t1)) info->end_mark = t4;
        if ((info->start_mark > t2) || (info->end_mark < t3)) goto zero;
    }
    start_ptr = search_dispatch(use_enum, instance, info->start_mark, ptr[0], ptr[1], tempinfo, 0x00);
    if ((start_ptr == 0xFFFF) && (cnt == 0x02)) {
        start_ptr = search_dispatch(use_enum, instance, info->start_mark, ptr[2], ptr[3], tempinfo, 0x00);
        start_mark = 1;
    }
    end_ptr = search_dispatch(use_enum, instance, info->end_mark, ptr[0], ptr[1], tempinfo, 0x01);
    if ((end_ptr == 0xFFFF) && (cnt == 0x02)) {
        end_ptr = search_dispatch(use_enum, instance, info->end_mark, ptr[2], ptr[3], tempinfo, 0x01);
        end_mark = 1;
    }
    if (start_ptr != 0xFFFF && end_ptr != 0xFFFF) {
        info->read_ptr = start_ptr;
        if (end_ptr >= start_ptr) {
            info->valid_num = end_ptr - start_ptr + 0x01;
            return 0x00;
        }
        if ((cnt == 0x02) && (start_mark == 1) && (end_mark == 0)) {
            info->valid_num = end_ptr + tempinfo->max_num - start_ptr + 0x01;
            return 0x00;
        }
    }
zero:
    info->read_ptr = 0; info->valid_num = 0;
    return 0x00;
}

static int16_t search_circular(stategrid_context_t *instance, uint8_t device_name, uint32_t addr, struct circular_info_t *info, struct log_manager_t *manager, uint32_t max_num)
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
            return __search_circular(instance, info, manager, &tempinfo, 0);
        case 0x03:
            tempinfo.offset = 0x04;
            return __search_circular(instance, info, manager, &tempinfo, 1);
        default: break;
        }
    }
    return -1;
}

#ifndef WIN32
static int application_norflash_erase(stategrid_context_t *instance, uint8_t device_name, uint32_t addr, uint32_t len)
{
    uint32_t end = addr + len;
    uint32_t sector = (addr + 0xFFFu) & ~0xFFFu;

    while (sector < end) {
        if (nd_storage_erase(instance, device_name, sector) != 0) return -1;
        sector += 0x1000u;
    }
    return 1;
}
#endif

typedef struct {
    struct log_manager_t manager;
    uint8_t dev1;
    uint8_t dev2;
    uint32_t base1;
    uint32_t base2;
    uint32_t len1;
    uint32_t depth;
    uint32_t over_num;
    int verified;
} log_pair_t;

static int log_resolve(stategrid_context_t *instance, uint32_t index, log_pair_t *out)
{
#ifdef ND_RESOURCE_TOOL_TEST
    const resource_block_desc_t *b1 = find_block(instance, (uint8_t)(index >> 24),
                                                 (uint8_t)(index >> 16), NULL);
    if (b1 == NULL || b1->hook == NULL) return -1;
    out->base1 = 0; out->len1 = 0; out->depth = 0;
    (void)b1->hook(instance, (uint16_t)index, &out->base1, &out->len1, &out->depth);
    const resource_block_desc_t *b2 = find_block(instance, b1->rel_dev, b1->rel_name, NULL);
    if (b2 == NULL || b2->hook == NULL) return -1;
    out->base2 = 0;
    uint32_t len02 = 0;
    (void)b2->hook(instance, (uint16_t)index, &out->base2, &len02, NULL);
    if (len02 != sizeof(struct log_manager_t) + 2) return -1;
    out->dev1 = b1->dev; out->dev2 = b2->dev;
    out->base1 += block_base(instance, b1);
    out->base2 += block_base(instance, b2);
    return 0;
#else
    (void)instance;
    uint8_t block = (uint8_t)(index >> 16);
    uint16_t id = (uint16_t)index;
    uint32_t base1 = 0, len1 = 0, depth = 0;
    uint32_t addr2 = 0, len02 = 0;
    switch (block) {
    case mbase_block_event:
        (void)supply_event_info(instance, id, &base1, &len1, &depth);
        base1 += EE_OFF_EVENT;
        out->dev1 = RES_DEV_EEPROM;
        break;
    case mbase_block_event_flash1:
        (void)supply_event_flash_1_info(instance, id, &base1, &len1, &depth);
        base1 += FL_OFF_FREEZE1;
        out->dev1 = RES_DEV_FLASH;
        break;
    case mbase_block_event_flash2:
        (void)supply_event_flash_2_info(instance, id, &base1, &len1, &depth);
        base1 += FL_OFF_FREEZE2;
        out->dev1 = RES_DEV_FLASH;
        break;
    default:
        return -1;
    }
    (void)supply_parameter_info(instance, id, &addr2, &len02, NULL);
    if (len02 != sizeof(struct log_manager_t) + 2) return -1;
    out->base1 = base1; out->base2 = EE_OFF_PARAM + addr2;
    out->len1 = len1; out->depth = depth;
    out->dev2 = RES_DEV_EEPROM;
    return 0;
#endif
}

static int log_manager_read(stategrid_context_t *instance, uint32_t index,
                            log_pair_t *pair)
{
    if (log_resolve(instance, index, pair) < 0) return -1;
    memset((uint8_t *)&pair->manager, 0x00, sizeof(pair->manager));
    pair->verified = 0x00 > sg_verify_data(instance, pair->base2, 0x00,
                                   (uint8_t *)&pair->manager, sizeof(pair->manager),
                                   sizeof(pair->manager) + 0x02) ? 0 : 1;
    return 0;
}

static __attribute__((noinline)) int log_prepare(stategrid_context_t *instance, uint32_t index,
                       log_pair_t *pair,
                       uint16_t unit_size)
{
    if (log_manager_read(instance, index, pair) < 0) return -1;
    struct log_manager_t *manager = &pair->manager;
    if (!pair->verified) {
        manager->max_num = (uint16_t)pair->depth;
        manager->unit_size = unit_size;
        manager->num = 0; manager->r_ptr = 0; manager->w_ptr = 0;
    }
    pair->over_num = manager->unit_size != 0 ? pair->len1 / manager->unit_size : 0;
    return 0;
}

static int copy_span(stategrid_context_t *instance, uint8_t dev,
                     uint32_t src, uint32_t dst, int32_t len, uint8_t *buf)
{
    while (len > 0) {
        uint16_t size = len > 256 ? 256 : (uint16_t)len;
        if (0x00 > nd_storage_read(instance, dev, src, buf, size)) return -1;
        if (0x00 > nd_storage_write(instance, dev, dst, buf, size)) return -1;
        src += size; dst += size; len -= size;
    }
    return 0;
}

static int write_step(stategrid_context_t *instance, uint8_t dev,
                      uint32_t addr, uint8_t value)
{
    uint8_t step[8];
    memset(step, value, 8);
    return 0x00 > nd_storage_write(instance, dev, addr, step, 8) ? -1 : 0;
}

static int16_t data_handling(stategrid_context_t *instance, uint32_t addr_a, uint32_t addr_b, int32_t len, uint8_t dev)
{
    static const uint8_t next_level[5] = { 0xFC, 0xF8, 0xF0, 0xE0, 0x00 };
    static const uint8_t k_levels[5] = { 0xFF, 0xFC, 0xF8, 0xF0, 0xE0 };
    if (instance == NULL) return -1;
    uint8_t *buf = instance->work.work.record.data;
    uint32_t flag_addr = addr_b + 4096;
    uint8_t step[8];
    if (0x00 > nd_storage_read(instance, dev, flag_addr, step, 8)) return -1;
    uint8_t stage = 0xFF, v = step[0];
    for (uint8_t i = 0; i < 5; i++) {
        if (v == k_levels[i]) { stage = i; break; }
    }
    if (stage <= 4) {
        for (uint8_t i = 1; i < 8; i++) {
            if (step[i] != v) { stage = 0xFF; break; }
        }
    }
    if (stage > 4) {
        if (0x00 > nd_storage_erase(instance, dev, flag_addr)) return -1;
        stage = 0;
    }
    for (; stage < 5; stage++) {
        if (stage >= 1) {
            uint32_t lo = (stage & 4) ? addr_b : addr_a;
            uint32_t hi = (stage & 4) ? addr_a : addr_b;
            int16_t rc = (stage & 1)
                ? (0x00 > nd_storage_erase(instance, dev, hi) ? -1 : 0)
                : copy_span(instance, dev, lo, hi, len, buf);
            if (rc < 0) return -1;
        }
        if (write_step(instance, dev, flag_addr, next_level[stage]) < 0) return -1;
    }
    return 1;
}

uint16_t nd_log_append_rollback(void *ctx, uint32_t index, uint8_t public_flash_name, uint32_t last_time, uint32_t curr_time)
{
    stategrid_context_t *instance = ctx;
    log_pair_t pair;
    if (log_manager_read(instance, index, &pair) < 0 ||
        !pair.verified) return 0;
    struct log_manager_t *manager = &pair.manager;
    if ((manager->num == 0x00) || (manager->unit_size == 0x00)) return 0x00;
    uint32_t over_num = pair.len1 / manager->unit_size;
    if (over_num == 0u) return 0x00;
    struct circular_info_t info;
    info.mode = 0x02;
    info.unit_size = manager->unit_size;
    info.start_mark = 0;
    info.read_ptr = manager->r_ptr;
    info.curr_num = 0;
    info.valid_num = manager->num;
    uint16_t num[2];
    const uint32_t ends[2] = { last_time, curr_time };
    for (uint8_t i = 0; i < 2; i++) {
        info.end_mark = ends[i];
        search_circular(instance, pair.dev1, pair.base1, &info, manager, over_num);
        num[i] = info.valid_num;
    }
    uint16_t last_num = num[0], curr_num = num[1];
    if (last_num <= curr_num) return 0;
    uint32_t w_ptr = info.read_ptr + curr_num;
    if (w_ptr >= over_num) w_ptr -= over_num;
    manager->w_ptr = (uint16_t)w_ptr;
    manager->num = curr_num;
    if (manager->num == 0) { manager->r_ptr = 0; manager->w_ptr = 0; }
    if (0x00 > sg_update_verify(instance, pair.base2, 0x00,
                             (uint8_t *)manager, sizeof(*manager),
                             sizeof(*manager) + 0x02)) return 0;
    (void)public_flash_name;
    uint32_t addr01 = pair.base1 + manager->w_ptr * manager->unit_size;
    int32_t s_len = (int32_t)(addr01 % 4096);
    addr01 -= (uint32_t)s_len;
    if (s_len > 0) {
        if (0x00 > data_handling(instance, addr01,
                                 FL_OFF_PUBLIC, s_len,
                                 pair.dev1)) return 0;
    }
    return (uint16_t)(last_num - curr_num);
}

static int16_t legacy_index_io(void *ctx, uint32_t index, uint8_t *buf,
                               uint16_t size, int write)
{
    uint8_t dev = (uint8_t)(index >> 24);
    uint8_t block = (uint8_t)(index >> 16);
    if (dev != RES_DEV_EEPROM) return -1;
    if (block == mbase_block_parameter) {
        return write ? sg_param_write(ctx, (uint16_t)index, buf, size)
                     : sg_param_read(ctx, (uint16_t)index, buf, size);
    }
    if (block == mbase_block_parameter_1) {
        return sg_param1_io(ctx, (uint16_t)index, buf, size, (uint8_t)write);
    }
    return -1;
}

int16_t nd_get_index_port(void *ctx, uint32_t index, uint8_t *buf, uint16_t size)
{
    return legacy_index_io(ctx, index, buf, size, 0);
}

int16_t nd_set_index_port(void *ctx, uint32_t index, uint8_t *buf, uint16_t size)
{
    return legacy_index_io(ctx, index, buf, size, 1);
}

static int16_t legacy_offset_io(void *ctx, uint32_t offset, uint8_t *buf,
                                uint16_t len, uint8_t write)
{
    if ((uint8_t)(offset >> 24) != RES_DEV_EEPROM) return -1;
    uint8_t block = (uint8_t)(offset >> 16);
    uint8_t region;
    if (block == mbase_block_static_eprom) region = SG_EE_STATIC;
    else if (block == mbase_block_static_eprom_bp) region = SG_EE_STATIC_BP;
    else if (block == mbase_block_persistent_eprom) region = SG_EE_PERSIST;
    else return -1;
    return sg_ee_region_io(ctx, region, (uint16_t)offset, buf, len, write);
}

int16_t nd_get_offset_port(void *ctx, uint32_t offset, uint8_t *buf, uint16_t len)
{
    return legacy_offset_io(ctx, offset, buf, len, 0);
}

int16_t nd_set_offset_port(void *ctx, uint32_t offset, uint8_t *buf, uint16_t len)
{
    return legacy_offset_io(ctx, offset, buf, len, 1);
}

__attribute__((noinline))
int16_t nd_get_index_e2p_port(void *ctx, uint8_t *buf, uint8_t block_name, uint16_t id, uint16_t len)
{
    if (block_name == mbase_block_parameter) return sg_param_read(ctx, id, buf, len);
    if (block_name == mbase_block_parameter_1) return sg_param1_io(ctx, id, buf, len, 0);
    return -1;
}

__attribute__((noinline))
int16_t nd_set_index_e2p_port(void *ctx, uint8_t *buf, uint8_t block_name, uint16_t id, uint16_t len)
{
    if (block_name == mbase_block_parameter) return sg_param_write(ctx, id, buf, len);
    if (block_name == mbase_block_parameter_1) return sg_param1_io(ctx, id, buf, len, 1);
    return -1;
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
    stategrid_context_t *instance = (stategrid_context_t *)ctx;
    log_pair_t pair;
    if (info == NULL || log_manager_read(instance, index, &pair) < 0) return -1;
    struct log_manager_t *manager = &pair.manager;
    if (info->valid_num == 0x00) {
        if (!pair.verified) return -1;
        info->unit_size = manager->unit_size;
        info->valid_num = manager->num;
        info->read_ptr = manager->r_ptr;
        if ((info->valid_num == 0x00) || (manager->unit_size == 0x00)) return 0x00;
        search_circular(instance, pair.dev1, pair.base1, info, manager,
                        pair.len1 / manager->unit_size);
    }
    uint16_t unit = info->unit_size;
    if (info->curr_num >= info->valid_num) return 0;
    if (unit > buf_size) return 0;
    if (unit == 0x00) return -1;
    uint32_t over_num = pair.len1 / unit;
    uint32_t pos = (uint32_t)info->read_ptr + info->curr_num;
    uint16_t ut_ptr = (uint16_t)(pos >= over_num ? pos - over_num : pos);
    if (0x00 > nd_storage_read(instance, pair.dev1,
                               pair.base1 + ut_ptr * unit, buf,
                               unit)) return -1;
    info->curr_num++;
    return (int16_t)unit;
}

__attribute__((noinline))
int nd_log_clean_port(void *ctx, uint32_t index)
{
    stategrid_context_t *instance = (stategrid_context_t *)ctx;
    log_pair_t pair;
    uint8_t buf[20];
    if (log_resolve(instance, index, &pair) < 0) return -1;
    memset(buf, 0x00, 20);
    uint32_t len02 = sizeof(struct log_manager_t) + 2;
    if (0x00 > nd_storage_write(instance, pair.dev2, pair.base2, buf, (uint16_t)len02)) return -1;
    return 1;
}

__attribute__((noinline))
int16_t nd_log_append_port(void *ctx, uint32_t index, uint8_t *buf, uint16_t unit_size)
{
    stategrid_context_t *instance = (stategrid_context_t *)ctx;
    log_pair_t pair;
    if (log_prepare(instance, index, &pair, unit_size) < 0) return -1;
    struct log_manager_t *manager = &pair.manager;
    uint32_t count = pair.over_num != 0u ? pair.over_num : 1u;
    if (unit_size == 0u || manager->w_ptr >= count
        || unit_size > manager->unit_size) return -1;
    uint32_t addr = pair.base1 + manager->w_ptr * manager->unit_size;
#ifndef WIN32
    if (pair.dev1 == RES_DEV_FLASH) {
        if (0x00 > application_norflash_erase(instance, pair.dev1, addr, unit_size)) return -1;
    }
#endif
    if (0x00 > nd_storage_write(instance, pair.dev1, addr, buf, unit_size)) return -1;
    if (manager->num >= manager->max_num) {
        manager->num = manager->max_num;
        manager->r_ptr++;
    } else manager->num++;
    if (manager->r_ptr >= pair.over_num) manager->r_ptr = 0;
    manager->w_ptr++;
    if (manager->w_ptr >= pair.over_num) manager->w_ptr = 0;
    if (0x00 > sg_update_verify(instance, pair.base2, 0x00,
                             (uint8_t *)manager, sizeof(*manager),
                             sizeof(*manager) + 0x02)) return -1;
    return (int16_t)unit_size;
}

__attribute__((noinline))
int16_t nd_log_append_revise_port(void *ctx, uint32_t index, uint8_t *buf, uint16_t offset, uint16_t unit_size)
{
    stategrid_context_t *instance = (stategrid_context_t *)ctx;
    log_pair_t pair;
    if (log_prepare(instance, index, &pair, unit_size) < 0) return -1;
    struct log_manager_t *manager = &pair.manager;
    if (pair.over_num == 0u) return -1;
    if ((manager->num >= manager->max_num) && (manager->w_ptr == 0x00)) {
        manager->w_ptr = (uint16_t)(pair.over_num - 0x01);
    } else {
        if (manager->w_ptr == 0x00) return -1;
        manager->w_ptr--;
    }
    if ((uint32_t)offset + unit_size > manager->unit_size) return -1;
    uint32_t addr = pair.base1 + manager->w_ptr * manager->unit_size + offset;
    if (0x00 > nd_storage_write(instance, pair.dev1, addr, buf, unit_size)) return -1;
    return (int16_t)unit_size;
}
