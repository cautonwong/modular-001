#ifndef ND_TARGET_STATEGRID_MAPPER_645_ID_TABLE_H
#define ND_TARGET_STATEGRID_MAPPER_645_ID_TABLE_H

#include <stdint.h>

#include "components/protocol/dl645/nd645_types.h"

/* Target-side DI table and command handlers. The constants live in
 * nd645_types.h so the protocol and this table share one definition. */

extern int read_00(void *instance, unsigned long ID, uint8_t *p_rx, uint8_t *p_tx);
extern int read_02(void *instance, unsigned long ID, uint8_t *p_rx, uint8_t *p_tx);
extern int read_04(void *instance, unsigned long ID, uint8_t *p_rx, uint8_t *p_tx);
extern int read_06(void *instance, unsigned long ID, uint8_t *p_rx, uint8_t *p_tx, uint8_t *tx_len, struct context_645_t *ctx);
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
extern int response_x_byte_err_645(uint8_t *p_tx, uint16_t err, uint8_t errLen, uint8_t *tx_len);
extern uint8_t Search_DL645_Prepay_IDTab(void *instance, uint32_t id, uint8_t cmd);
extern unsigned char Date_645Format_Check(unsigned char *Addr);
extern unsigned char Time_645Format_Check(unsigned char *Addr);
extern uint8_t dl645wt_chg_data(void *instance, uint32_t addr, uint8_t format, uint8_t *pbuf, uint8_t *len);
extern uint8_t dl645rd_chg_data(void *instance, uint32_t addr, uint8_t format, uint8_t *pbuf, uint8_t *len);
extern unsigned char GetWeek645(unsigned char *Addr);
extern unsigned long SoftwareCHK(void);
extern int read_05(void *instance, unsigned long ID, uint8_t *p_rx, uint8_t *p_tx, uint8_t *tx_len);
extern int8_t security_judge_645(void *instance, uint8_t *p_rx, uint8_t *p_tx, uint8_t *tx_len, struct context_645_t *ctx);

#endif
