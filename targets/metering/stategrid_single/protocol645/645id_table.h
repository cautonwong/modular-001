#ifndef ND_TARGET_STATEGRID_MAPPER_645_ID_TABLE_H
#define ND_TARGET_STATEGRID_MAPPER_645_ID_TABLE_H

#include <stdint.h>

#include "components/protocol/dl645/nd645_types.h"
#include "components/profiles/stategrid_single/include/nd_sg645_access.h"
#include "components/profiles/stategrid_single/include/nd_sg645_record.h"
#include "components/profiles/stategrid_single/include/nd_sg_generated.h"

extern int read_00(void *instance, unsigned long ID, uint8_t *p_rx, uint8_t *p_tx);
extern int read_02(void *instance, unsigned long ID, uint8_t *p_rx, uint8_t *p_tx);
int dl645_table_get(uint32_t id, uintptr_t *addr, uint16_t *format,
                    uint32_t *info);
int nd_sg645_lookup(uint32_t di, uintptr_t *addr, uint16_t *format,
                    uint32_t *info);
extern signed char ctl_freeze(void *instance, uint8_t chl, uint8_t *p_rx);
extern signed char chg_baut(void *instance, uint8_t *p_rx, struct context_645_t *ctx);
extern signed char CommRemoteCtl_Process(void *instance, uint8_t *p_rx, uint8_t *p_tx, uint8_t *tx_len, struct context_645_t *ctx, uint16_t RemotCtrResult);
extern int upgrade_file_handle(void *instance, uint8_t *data, uint16_t len, uint8_t *data_tx, uint8_t *tx_len);
extern signed char ft_adj_get_meter(void *instance, uint8_t *p_rx, uint8_t *p_tx, uint8_t *len);
extern unsigned long GetTotalSec(unsigned char *Addr);
extern unsigned char ChangeTime_Format_Check(unsigned char *Addr);
extern signed char ft_adj_set_meter(void *instance, uint8_t *p_rx, uint8_t *p_tx, uint8_t *len);
extern unsigned char Comm485Baut_Check(unsigned char Baut);
extern uint8_t Search_DL645_Prepay_IDTab(void *instance, uint32_t id, uint8_t cmd);
uint8_t dl645_baud_code(uint8_t raw);
extern unsigned char Date_645Format_Check(unsigned char *Addr);
extern unsigned char Time_645Format_Check(unsigned char *Addr);
extern unsigned char GetWeek645(unsigned char *Addr);
extern int8_t security_judge_645(void *instance, uint8_t *p_rx, uint8_t *p_tx, uint8_t *tx_len, struct context_645_t *ctx);

#endif
