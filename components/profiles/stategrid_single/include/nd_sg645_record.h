#ifndef ND_PROFILES_STATEGRID_645_RECORD_H
#define ND_PROFILES_STATEGRID_645_RECORD_H

#include <stdint.h>

struct context_645_t;

struct rsd_info_t {
    uint8_t select;
    uint8_t mode;
    uint8_t last_no;
    uint32_t start_mark;
    uint32_t end_mark;
    uint32_t interval;
    uint32_t interval_special;
};

#define RECORED_FILL_NO_OBJ_645     0xFF
#define RECORED_FILL_UNGENERATEED_645 0xFF
#define RECORED_FILL_NO_DATA_645    0x00

int nd_sg645_read_05(void *instance, unsigned long ID, uint8_t *p_rx,
                     uint8_t *p_tx, uint8_t *tx_len);
int nd_sg645_read_06(void *instance, unsigned long ID, uint8_t *p_rx,
                     uint8_t *p_tx, uint8_t *tx_len, struct context_645_t *ctx);
int response_x_byte_err_645(uint8_t *p_tx, uint16_t err, uint8_t errLen,
                            uint8_t *tx_len);

/* Target-implemented record primitives shared with the 698 record port. */
int nd_record_package_01_dialect(void *instance, uint8_t *des, uint8_t *src,
                                 uint32_t *req, uint32_t *rsrc,
                                 uint16_t *caplen, uint8_t mode, uint8_t dialect);
int nd_record_645_package(void *instance, uint8_t *scratch, uint32_t oad,
                          uint16_t last_no, const uint32_t *columns,
                          uint8_t rcsd_n, const uint16_t *caplen, uint8_t *out);
uint8_t select_record_time_check(uint8_t *src, uint8_t non_period,
                                 struct rsd_info_t *rsd_info);
void v85xxp_clear_watchdog(void);

#endif /* ND_PROFILES_STATEGRID_645_RECORD_H */
