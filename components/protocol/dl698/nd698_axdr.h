#ifndef ND_DL698_AXDR_H
#define ND_DL698_AXDR_H

#include <stdint.h>

/* Structural A-XDR decode for 698 record GET. The cursor is the only state:
 * the caller owns the read-only APDU buffer; `offset` is the next byte to
 * decode. */
typedef struct {
    const uint8_t *data; /* caller-owned read-only APDU */
    uint16_t len;        /* bytes available */
    uint16_t offset;     /* next byte to decode */
} nd698_axdr_cursor_t;

typedef struct {
    uint8_t select;
    uint8_t mode;
    uint8_t last_no;
    uint32_t start_mark;
    uint32_t end_mark;
    uint32_t interval;
    uint32_t interval_special;
} nd698_rsd_info_t;

uint16_t nd698_axdr_record_len_get(const uint8_t *data, uint16_t remaining,
                                   uint16_t *rsd_len, uint16_t *rcsd_len);
uint16_t nd698_axdr_get_octet_string(nd698_axdr_cursor_t *cur,
                                     uint16_t *offset, uint16_t *len_len);
uint8_t nd698_check_datetime_valid(const uint8_t *p);

/* Writes an octet-string OI header (TYPE 0x09, length 2, OI). */
uint8_t nd698_axdr_put_oid(uint8_t *buf, uint16_t oi);

int nd698_rsd_decode(nd698_axdr_cursor_t *cur, uint32_t oad,
                     nd698_rsd_info_t *rsd);
int nd698_rcsd_decode(nd698_axdr_cursor_t *cur, uint32_t oad,
                      uint32_t *rcsd_list);

#endif
