#ifndef ND_OBJ_RECORD_H
#define ND_OBJ_RECORD_H

#include <stddef.h>
#include <stdint.h>

/* The record catalog: one row per OAD record object, generated from
 * tools/objcat/dl698_record_ids.csv. The table carries the five storage ids,
 * the save device/block, the record lengths, the record head and an acc_time
 * accessor id; the address resolution mirrors get_record_id_info without
 * calling the mapper. */
enum {
    ND_OBJ_RECORD_EVENT = 0,
    ND_OBJ_RECORD_FREEZE,
    ND_OBJ_RECORD_REPORT_MODE,
    ND_OBJ_RECORD_FACTORY
};

typedef struct nd_obj_record {
    uint16_t oi;
    uint8_t kind;
    uint8_t save_device;
    uint8_t save_block;
    uint8_t scheme;    /* 1: add the OAD scheme to save_id and seq_id */
    uint8_t acc_time;  /* generated ND_OBJ_ACC_* accessor id, 0 = none */
    uint16_t save_id;
    uint16_t capture_id;
    uint16_t seq_id;
    uint16_t period_id;
    uint16_t depth_id;
    uint16_t report_flag_id;
    uint16_t report_mode_id;
    uint16_t capture_len;
    uint16_t period_len;
    uint16_t depth_len;
    const uint32_t *record_head;
} nd_obj_record_t;

typedef struct nd_obj_record_addr {
    uint32_t save;
    uint32_t capture;
    uint32_t seq;
    uint32_t period;
    uint32_t depth;
    uint32_t report_flag;
    uint32_t report_mode;
} nd_obj_record_addr_t;

/* Look up an OAD's record row; NULL when the OAD has no record object. */
const nd_obj_record_t *nd_obj_record_find(uint32_t oad);

/* Resolve the storage addresses exactly as get_record_id_info did: save uses
 * save_device/save_block, capture and seq always use the parameter block,
 * period/depth/report only when the id is non-zero. Returns 0, or -1 when the
 * OAD has no record row. */
int nd_obj_record_resolve(uint32_t oad, nd_obj_record_addr_t *out);

/* The meter-base accumulator for the row (NULL when the row has none). */
uint32_t *nd_obj_record_acc_time(void *ctx, const nd_obj_record_t *record);

/* The capture-OAD pass/fail the legacy nd_size provided (scheme bits
 * ignored): the event-catalog and record-head OADs. */
int nd_obj_capture_oad_supported(uint32_t oad);

#endif /* ND_OBJ_RECORD_H */
