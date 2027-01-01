#ifndef __RESOURCE_TOOL_H__
#define __RESOURCE_TOOL_H__
#include <stdint.h>
#include "components/core/ports/resource_access.h"

typedef struct stategrid_context_t stategrid_context_t;

enum resource_map_mode_e
{
    RESOURCE_MAP_GET = 0,
    RESOURCE_MAP_SET = 1,
    RESOURCE_MAP_ACTION = 2,
};

#define RES_ALIGN_TYPE uint32_t

typedef int16_t (*resource_supply_fn)(stategrid_context_t *, uint16_t,
                                      uint32_t *, uint32_t *, uint32_t *);

struct log_manager_t
{
    uint16_t r_ptr;
    uint16_t w_ptr;
    uint16_t num;
    uint16_t unit_size;
    uint16_t max_num;
};

typedef struct resource_block_desc_t
{
    uint8_t dev;
    uint8_t name;
    uint8_t rel_dev;
    uint8_t rel_name;
    uint32_t base; /* RAM offset from the arena base; fixed address otherwise */
    uint32_t size;
    resource_supply_fn hook;
} resource_block_desc_t;

typedef struct resource_device_desc_t
{
    uint8_t dev;
    uint8_t pad;
    uint16_t page_size;
    uint32_t size;
    uint32_t used;
} resource_device_desc_t;

typedef struct resource_table_t
{
    const resource_device_desc_t *devices;
    uint8_t device_count;
    const resource_block_desc_t *blocks;
    uint8_t block_count;
} resource_table_t;

int stategrid_res_init(stategrid_context_t *instance,
                       const resource_table_t *table);
stategrid_context_t *stategrid_context_create(uint8_t device_name,
    uint32_t first_addr, uint32_t size, uint32_t resource_blok_size,
    uint8_t resource_block_name);

int16_t nd_get_block(stategrid_context_t *instance, uint32_t res,
                     uint8_t *buf, uint32_t buf_size);
int16_t nd_set_block(stategrid_context_t *instance, uint32_t res,
                     uint8_t *buf, uint32_t buf_size);
int16_t get_block_frist_addr(stategrid_context_t *instance,
                             uint8_t device_name, uint8_t block_name,
                             uint32_t *addr);
int get_device_used(stategrid_context_t *instance, uint8_t device_name,
                    uint32_t *used);

void *nd_malloc(stategrid_context_t *instance, uint8_t block_name, uint32_t size);
int16_t nd_size(void *instance, uint8_t *buf, uint32_t id);

#ifndef __arm__
int16_t nd_log_output_port(void *ctx, uint32_t index, uint8_t *buf,
                           uint16_t buf_size, struct circular_info_t *info);
int nd_log_clean_port(void *ctx, uint32_t index);
int16_t nd_log_append_port(void *ctx, uint32_t index, uint8_t *buf,
                           uint16_t unit_size);
int16_t nd_log_append_revise_port(void *ctx, uint32_t index, uint8_t *buf,
                                  uint16_t offset, uint16_t unit_size);
#endif
uint16_t nd_log_append_rollback(void *instance, uint32_t index,
                                uint8_t public_flash_name,
                                uint32_t last_time, uint32_t curr_time);
int16_t nd_get_index_port(void *ctx, uint32_t index, uint8_t *buf, uint16_t size);
int16_t nd_set_index_port(void *ctx, uint32_t index, uint8_t *buf, uint16_t size);
int16_t nd_get_offset_port(void *ctx, uint32_t offset, uint8_t *buf, uint16_t len);
int16_t nd_set_offset_port(void *ctx, uint32_t offset, uint8_t *buf, uint16_t len);
int16_t nd_get_index_e2p_port(void *ctx, uint8_t *buf, uint8_t block_name,
                              uint16_t id, uint16_t len);
int16_t nd_set_index_e2p_port(void *ctx, uint8_t *buf, uint8_t block_name,
                              uint16_t id, uint16_t len);
int16_t nd_set_offset_flash_port(void *ctx, uint8_t blockname,
                                 uint32_t addr_offset, uint8_t *buf,
                                 uint16_t len, uint8_t check_erase);
int16_t nd_get_offset_flash_port(void *ctx, uint8_t blockname,
                                 uint32_t addr_offset, uint8_t *buf,
                                 uint16_t len);

#endif
