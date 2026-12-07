#ifndef ND_DL645_TYPES_H
#define ND_DL645_TYPES_H

#include <stdint.h>

#include "components/core/types/nd_span.h"

/* 645 wire constants and the public target surface. The engine reads and
 * writes these values only; no engine state lives here. */

/* Frame layout: 68 | addr[6] | 68 | ctrl | len | data | cs | 16. The long
 * frame (ctrl 0xFA) carries a two-byte length. */
#define ND645_START          0x68u
#define ND645_END            0x16u
#define ND645_OFFSET         0x33u
#define ND645_PREAMBLE       0xFEu
#define ND645_PREAMBLE_LEN   4u
#define ND645_ADDR_LEN       6u
#define ND645_OVERHEAD       12u   /* start + addr + start + ctrl + len + cs + end */
#define ND645_LONG_OVERHEAD  13u   /* the long frame adds one length byte */
#define ND645_LONG_CTRL      0xFAu
#define ND645_LONG_MAX       1024u

#define data_max_len 222u

#define MAX_READ_DATAFILED_LEN  (200u)
#define MAX_WRITE_DATAFILED_LEN (230u)
#define APDU_DATA_LEN           (MAX_READ_DATAFILED_LEN - 4u)
#define APDU_PUSH_DATA_LEN      (MAX_READ_DATAFILED_LEN - 4u - 1u)

_Static_assert(MAX_READ_DATAFILED_LEN + 1u <= UINT8_MAX,
               "645 read frame length must fit its one-byte field");
_Static_assert(MAX_WRITE_DATAFILED_LEN <= UINT8_MAX,
               "645 write frame length must fit its one-byte field");

#define FOLLOW_FRAM_FLAG   0x20u
#define ERR_RESPONSE_FLAG  0x40u

/* A response is at most four preamble bytes plus a full normal frame with a
 * one-byte length; the follow frame carries the same data plus one segment
 * number. */
#define ND645_RX_MAX      (ND645_LONG_OVERHEAD + ND645_LONG_MAX)
#define ND645_TX_FRAME_MAX 272u

/* Link channels, in meter order. */
enum {
    ND645_CHL_IR = 0,
    ND645_CHL_RS485_1 = 1,
    ND645_CHL_PLC = 2,
    ND645_CHL_RS485_2 = 3,
    ND645_CHL_NUM = 4
};

#define Mem_RAM       1
#define Mem_FLASH     2
#define Mem_E2PROM_BP 4
#define Mem_E2PROM    8
#define MEMVALUE      0x0F

/* Error bytes on the wire. */
#define RS_SUCCESS   0x00u
#define RS_ERR_LEN   0x01u
#define RS_ERR_OTHERS 0x01u
#define RS_ERR_ID    0x02u
#define RS_ERR_PASS  0x04u
#define RS_ERR_WR    0x04u
#define RS_ERR_BAUT  0x08u
#define RS_ERR_SEAOV 0x10u
#define RS_ERR_TOUOV 0x20u
#define RS_ERR_FEEOV 0x40u

/* New-standard remote-control result word. */
#define ERR_HALT                   0x0001u
#define ERR_ERRMAC                 0x0002u
#define ERR_OTHERR                 0x0004u
#define ERR_AUTHENTM_OVER          0x0008u
#define ERR_CMDTM_INVALID          0x0010u
#define ERR_RELAYOFF_BAODIAN       0x0020u
#define ERR_RELAYOFF_ALARM_BAODIAN 0x0040u
#define ERR_RELAYOFF_ALARM_INVALID 0x0080u
#define ERR_RELAYOFF_ALARM_RELAYOFF 0x0100u

#define CTRL_STATUE_RELAYON         0x0001u
#define CTRL_STATUE_RELAYON_EN      0x0002u
#define CTRL_STATUE_RELAYOFF        0x0004u
#define CTRL_STATUE_RELAYOFF_DT     0x0008u
#define CTRL_STATUE_RELAYOFF_ALARM  0x0010u
#define CTRL_STATUE_RELAYOFF_IMAX   0x0020u
#define CTRL_STATUE_BAODIAN_ON      0x0100u
#define CTRL_STATUE_BAODIAN_OFF     0x0200u
#define CTRL_STATUE_ALARM_ON        0x0400u
#define CTRL_STATUE_ALARM_OFF       0x0800u

/* Table info word bits. */
#define CommDataLen        0x0000003Fu
#define CommData_RAM       0x0040u * Mem_RAM
#define CommData_FLASH     0x0040u * Mem_FLASH
#define CommData_E2PROM_BP 0x0040u * Mem_E2PROM_BP
#define CommData_E2PROM    0x0040u * Mem_E2PROM
#define CommData_BCDTOHEX  0x00000400u
#define CommData_HEX       0x00000800u
#define CommData_His       0x00001000u
#define CommData_R         0x00002000u
#define CommData_W         0x00004000u
#define CommData_WR        0x00006000u
#define CommData_PROGRAM   0x00010000u
#define CommData_FACTORY   0x00020000u
#define CommData_SECONDLY  0x00040000u

#define FORMAT_00 0x00u
#define FORMAT_01 0x01u
#define FORMAT_02 0x02u
#define FORMAT_03 0x03u
#define FORMAT_04 0x04u
#define FORMAT_05 0x05u
#define FORMAT_06 0x06u
#define FORMAT_07 0x07u
#define FORMAT_08 0x08u
#define FORMAT_09 0x09u
#define FORMAT_0A 0x0Au
#define FORMAT_0B 0x0Bu
#define FORMAT_0C 0x0Cu
#define FORMAT_0D 0x0Du
#define FORMAT_0E 0x0Eu
#define FORMAT_0F 0x0Fu
#define FORMAT_10 0x10u

/* Request address classification. */
enum meter_address_type645 {
    SA_TYPE_SINGLE645 = 0,
    SA_TYPE_GENERAL645 = 1,
    SA_TYPE_BROADECAST645 = 2,
    SA_TYPE_NONE645 = 0xFF
};

union dl645_DI_t {
    struct {
        uint8_t di0;
        uint8_t di1;
        uint8_t di2;
        uint8_t di3;
    } elem;

    uint32_t di;
};

/* The frozen object port passes this link context to the target. The engine
 * fills it once per request; the target reads these fields and may set the
 * two segment limits back. It is not engine state. */
struct context_645_t {
    uint8_t channel;
    uint8_t SA;
    uint8_t ctrl;
    uint8_t password[4];
    uint16_t apdu_rx_len;
    uint8_t first_segment_MaxLen;
    uint8_t follow_segment_MaxLen;
};

/* The engine keeps the pending follow window in its own storage, so the
 * shared port scratch can serve the 698 engines between requests. Four bytes
 * of prefix hold the identifier the follow reply repeats. */
#define ND645_FOLLOW_WINDOW_MAX 260u

/* Opaque engine storage bound; nd645_engine.c asserts against it. The ARM
 * figure is the measured Cortex-M0 size, so the 32 KiB product link keeps
 * its remaining headroom after the 698 address fix. */
#if UINTPTR_MAX > 0xFFFFFFFFu
#define ND645_ENGINE_STORAGE_MAX 1664u
#else
#define ND645_ENGINE_STORAGE_MAX 1512u
#endif

#endif
