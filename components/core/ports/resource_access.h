#ifndef ND_APPS_RESOURCE_ACCESS_H
#define ND_APPS_RESOURCE_ACCESS_H

#include <stdint.h>

#define get_res(device_name, block_name) (uint32_t)(((device_name) << 24) + ((block_name) << 16))

/* Direct EEPROM parameter and region ports. Cardinality 1: the firmware
 * target implements them without the resource block table. Parameter ids are
 * the 16-bit parameter_item ids; region selects STATIC, STATIC_BP or PERSIST. */
#define SG_EE_STATIC    0u
#define SG_EE_STATIC_BP 1u
#define SG_EE_PERSIST   2u

#ifdef __arm__
int16_t sg_param_read_arm(uint16_t param_id, void *buf, uint16_t len);
int16_t sg_param_write_arm(uint16_t param_id, const void *buf, uint16_t len);
int16_t sg_param1_io_arm(uint16_t param_id, void *buf, uint16_t len,
                         uint8_t is_write);
int16_t sg_ee_region_io_arm(uint8_t reg_wr, uint16_t off, void *buf,
                            uint16_t len);
#define sg_param_read(ctx, id, buf, len)             ((void)(ctx), sg_param_read_arm((id), (buf), (len)))
#define sg_param_write(ctx, id, buf, len)            ((void)(ctx), sg_param_write_arm((id), (buf), (len)))
#define sg_param1_io(ctx, id, buf, len, wr)          ((void)(ctx), sg_param1_io_arm((id), (buf), (len), (wr)))
#define sg_ee_region_io(ctx, reg, off, buf, len, wr) ((void)(ctx), sg_ee_region_io_arm((uint8_t)(((reg) << 1) | ((wr) != 0u)), (off), (buf), (len)))
#else
int16_t sg_param_read(void *ctx, uint16_t param_id, void *buf, uint16_t len);
int16_t sg_param_write(void *ctx, uint16_t param_id, const void *buf, uint16_t len);
int16_t sg_param1_io(void *ctx, uint16_t param_id, void *buf, uint16_t len,
                     uint8_t is_write);
int16_t sg_ee_region_io(void *ctx, uint8_t region, uint16_t off, void *buf,
                        uint16_t len, uint8_t is_write);
#endif

#define CIRCULAR_OFFSET_SEQUENCE 0x01
#define CIRCULAR_OFFSET_TIME 0x06

struct circular_info_t
{
    uint8_t mode;
    uint16_t unit_size;
    uint32_t start_mark;
    uint32_t end_mark;
    uint16_t read_ptr;
    uint16_t curr_num;
    uint16_t valid_num;
};

/* Consumer-owned resource-store capability. Cardinality 1: one resource store
 * per image, implemented directly by the firmware target; host tests link
 * fakes. ctx is the product context, opaque here. */
#ifdef __arm__
int16_t nd_log_output_port_arm(uint32_t index, uint8_t *buf, uint16_t buf_size,
                               struct circular_info_t *info);
int nd_log_clean_port_arm(uint32_t index);
int16_t nd_log_append_port_arm(uint32_t index, uint8_t *buf, uint16_t unit_size);
int16_t nd_log_append_revise_port_arm(uint32_t index, uint8_t *buf,
                                      uint16_t offset, uint16_t unit_size);
#define nd_log_output_port(ctx, idx, buf, sz, info) ((void)(ctx), nd_log_output_port_arm((idx), (buf), (sz), (info)))
#define nd_log_clean_port(ctx, idx)                 ((void)(ctx), nd_log_clean_port_arm((idx)))
#define nd_log_append_port(ctx, idx, buf, sz)       ((void)(ctx), nd_log_append_port_arm((idx), (buf), (sz)))
#define nd_log_append_revise_port(ctx, idx, buf, off, sz) ((void)(ctx), nd_log_append_revise_port_arm((idx), (buf), (off), (sz)))
#else
int16_t nd_log_output_port(void *ctx, uint32_t index,
                           uint8_t *buf, uint16_t buf_size,
                           struct circular_info_t *info);
int nd_log_clean_port(void *ctx, uint32_t index);
int16_t nd_log_append_port(void *ctx, uint32_t index,
                           uint8_t *buf, uint16_t unit_size);
int16_t nd_log_append_revise_port(void *ctx, uint32_t index, uint8_t *buf,
                                  uint16_t offset, uint16_t unit_size);
#endif
int16_t nd_get_index_port(void *ctx, uint32_t index,
                          uint8_t *buf, uint16_t size);
int16_t nd_set_index_port(void *ctx, uint32_t index,
                          uint8_t *buf, uint16_t size);
int16_t nd_get_offset_port(void *ctx, uint32_t offset,
                           uint8_t *buf, uint16_t len);
int16_t nd_set_offset_port(void *ctx, uint32_t offset,
                           uint8_t *buf, uint16_t len);
int16_t nd_get_index_e2p_port(void *ctx, uint8_t *buf,
                              uint8_t block_name, uint16_t id, uint16_t len);
int16_t nd_set_index_e2p_port(void *ctx, uint8_t *buf,
                              uint8_t block_name, uint16_t id, uint16_t len);
int16_t nd_set_offset_flash_port(void *ctx,
                                 uint8_t blockname, uint32_t addr_offset,
                                 uint8_t *buf, uint16_t len,
                                 uint8_t check_erase);
int16_t nd_get_offset_flash_port(void *ctx,
                                 uint8_t blockname, uint32_t addr_offset,
                                 uint8_t *buf, uint16_t len);

#endif
