#ifndef ND_PROFILES_STATEGRID_645_ACCESS_H
#define ND_PROFILES_STATEGRID_645_ACCESS_H

#include <stdint.h>

#include "components/protocol/dl645/nd645_types.h"

struct context_645_t;

typedef struct {
    uint32_t oad;
    uint16_t fsid;
    uint8_t sequ;
} display_645_entry_t;

enum { DISPLAY_645_TAB_COUNT = 16 };
extern const display_645_entry_t k_display_645_tab[DISPLAY_645_TAB_COUNT];

typedef unsigned char (*nd_sg645_spec_fn)(void *instance, unsigned char *prx,
                                         unsigned long ID);

int nd_sg645_read_di(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                     uint8_t *len, struct context_645_t *ctx);
int8_t nd_sg645_comm_write(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                           uint8_t *len, struct context_645_t *ctx,
                           nd_sg645_spec_fn spec);
int nd_sg645_format_io(void *instance, uint32_t id, uint32_t addr,
                       uint16_t format, int write, uint8_t *buf, uint8_t *len);
uint8_t nd_sg645_prepay_ok(void *instance, uint32_t id, uint8_t cmd);
uint8_t dl645_baud_code(uint8_t raw);

/* Target-provided primitives consumed by the shared 645 field backend. */
unsigned char ft_adj_meter(void *instance, uint8_t *p_rx);
uint8_t nd645_ir_chl_check(void *instance, uint32_t id, uint8_t chl);
int8_t security_judge_645(void *instance, uint8_t *p_rx, uint8_t *p_tx,
                          uint8_t *tx_len, struct context_645_t *ctx);
int16_t Check_para_Pro(void *instance);
uint8_t get_current_plc_baud(void *instance);
uint8_t rn8209c_get(void *instance, uint8_t *p_rx, uint8_t *p_tx);
int rn8209c_set(void *instance, uint8_t *p_rx);
unsigned char Comm485Baut_Check(unsigned char Baut);
unsigned char Date_645Format_Check(unsigned char *Addr);
unsigned char Time_645Format_Check(unsigned char *Addr);
unsigned char ChangeTime_Format_Check(unsigned char *Addr);
unsigned char SeasonTab_Format_Check(void *instance, unsigned char *Addr,
                                     unsigned char *Len);
unsigned char TouTab_Format_Check(void *instance, unsigned char *Addr,
                                  unsigned char *Len);
unsigned char GetWeek645(unsigned char *Addr);
uint8_t rtc_get_from_tm_out(void *instance, uint8_t *p);
uint8_t write_mcu_rtc_date(uint8_t addr, uint8_t *buf, uint16_t len);
uint8_t write_mcu_rtc_time(uint8_t addr, uint8_t *buf, uint16_t len);
void mcu_clear_watchdog(void);

#endif /* ND_PROFILES_STATEGRID_645_ACCESS_H */
