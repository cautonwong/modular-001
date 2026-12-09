#ifndef ND_DL698_TYPES_H
#define ND_DL698_TYPES_H

#include <stdint.h>

#include "components/core/types/nd_span.h"

/* 698 wire constants and the public target surface. The engine reads and
 * writes these values only; no engine state lives here. */

/* Control field. */
#define ND698_IS_SCRAMBLER(ctrl) ((((ctrl) >> 3) & 0x01) != 0)
#define ND698_DIR(ctrl)          (((ctrl) >> 7) & 0x01)
#define ND698_PRM(ctrl)          (((ctrl) >> 6) & 0x01)
#define ND698_ADDR_TYPE(ctrl)    (((ctrl) & 0xC0) >> 6)
#define ND698_IS_CMD(ctrl)       (((ctrl) & 0x03) != 3)
#define ND698_FC_CODE(ctrl)      ((ctrl) & 0x07)

/* Segmentation field. */
#define ND698_IS_SEGMENT(ctrl)   ((((ctrl) >> 5) & 0x01) != 0)
#define ND698_CLR_SEGMENT(ctrl)  ((ctrl) &= (uint8_t)~0x20u)
#define ND698_SET_SEGMENT(ctrl)  ((ctrl) |= 0x20u)
#define ND698_SEGMENT_NO(s)      ((s) & 0x0fffu)
#define ND698_SEGMENT_TYPE(s)    (((s) >> 14) & 0x03u)
#define ND698_SEGMENT_FIRST      0u
#define ND698_SEGMENT_LAST       1u
#define ND698_SEGMENT_CONFIRM    2u
#define ND698_SEGMENT_MIDDLE     3u

/* Address field. */
#define ND698_SA_TYPE(sa)        (((sa) & 0xC0) >> 6)
#define ND698_SA_LOGIC(sa)       (((sa) & 0x30) >> 4)
#define ND698_SA_LOGIC_TYPE(sa)  (((sa) & 0x20) >> 5)
#define ND698_SA_LEN(sa)         ((sa) & 0x0f)
#define ND698_CA_IS_TERMINAL(ca) (((ca) & 0xF0) == 0)
#define ND698_APDU_OFFSET(sa)    (9 + ND698_SA_LEN(sa))

enum {
    ND698_SA_SINGLE = 0,
    ND698_SA_GENERAL = 1,
    ND698_SA_GROUP = 2,
    ND698_SA_BROADCAST = 3
};

/* OAD helpers. */
#define ND698_OAD_OIA1(oad)       ((uint8_t)(((oad) & 0xF0000000u) >> 28))
#define ND698_OAD_ATTRIBUTE(oad)  ((uint8_t)(((oad) & 0x00001F00u) >> 8))
#define ND698_OAD_INDEX(oad)      ((uint8_t)((oad) & 0x000000FFu))
#define ND698_OAD_SCHEM(oad)      ((uint8_t)(0x07u & (uint8_t)((oad) >> 13)))
#define ND698_OAD_OI(oad)         ((uint16_t)(((oad) & 0xFFFF0000u) >> 16))
#define ND698_OAD_IGNORE_SCHEM(oad) ((uint32_t)((oad) & 0xFFFF1FFFu))

/* Link order on the meter. */
enum {
    ND698_CHL_IR = 0,
    ND698_CHL_RS485_1 = 1,
    ND698_CHL_PLC = 2,
    ND698_CHL_RS485_2 = 3,
    ND698_CHL_NUM = 4
};

#define ND698_MAX_APDU     2000u
#define ND698_MAX_APDU_RX  2048u
#define ND698_REQ_RCSD_MAX 30u

/* Opaque engine storage bound; nd698_engine.c asserts against it. The slot
 * keeps only per-link state; request and response bytes live in the shared
 * nd698_apdu_work_t the caller provides. */
#if UINTPTR_MAX > 0xFFFFFFFFu
#define ND698_ENGINE_STORAGE_MAX 1024u
#else
#define ND698_ENGINE_STORAGE_MAX 704u
#endif
#define ND698_SECURITY_EXDATA_LEN 101u

/* A-XDR type tags. */
enum {
    ND698_TYPE_NULL = 0,
    ND698_TYPE_ARRAY = 1,
    ND698_TYPE_STRUCTURE = 2,
    ND698_TYPE_BOOL = 3,
    ND698_TYPE_BIT_STRING = 4,
    ND698_TYPE_DOUBLE_LONG = 5,
    ND698_TYPE_DOUBLE_LONG_UNSIGNED = 6,
    ND698_TYPE_OCTET_STRING = 9,
    ND698_TYPE_VISIBLE_STRING = 10,
    ND698_TYPE_UTF8_STRING = 12,
    ND698_TYPE_INTEGER = 15,
    ND698_TYPE_LONG = 16,
    ND698_TYPE_UNSIGNED = 17,
    ND698_TYPE_LONG_UNSIGNED = 18,
    ND698_TYPE_LONG64 = 20,
    ND698_TYPE_LONG64_UNSIGNED = 21,
    ND698_TYPE_ENUM = 22,
    ND698_TYPE_FLOAT32 = 23,
    ND698_TYPE_FLOAT64 = 24,
    ND698_TYPE_DATE_TIME = 25,
    ND698_TYPE_DATE = 26,
    ND698_TYPE_TIME = 27,
    ND698_TYPE_DATE_TIME_S = 28,
    ND698_TYPE_OI = 80,
    ND698_TYPE_OAD = 81,
    ND698_TYPE_ROAD = 82,
    ND698_TYPE_OMD = 83,
    ND698_TYPE_TI = 84,
    ND698_TYPE_TSA = 85,
    ND698_TYPE_MAC = 86,
    ND698_TYPE_RN = 87,
    ND698_TYPE_REGION = 88,
    ND698_TYPE_SCALER_UNIT = 89,
    ND698_TYPE_RSD = 90,
    ND698_TYPE_CSD = 91,
    ND698_TYPE_MS = 92,
    ND698_TYPE_SID = 93,
    ND698_TYPE_SID_MAC = 94,
    ND698_TYPE_COMDCB = 95,
    ND698_TYPE_RCSD = 96,
    ND698_TYPE_VQDS = 97,
    ND698_TYPE_USER_HIGH_ENERGY_INTEGER = 241,
    ND698_TYPE_USER_HIGH_ENERGY_UNSIGNED = 242,
    ND698_TYPE_USER_NOT_CARE = 243,
    ND698_TYPE_USER_SPECIAL_PROCESS = 244,
    ND698_TYPE_USER_PUSH_PROCESS = 245,
    ND698_TYPE_USER_ERROR = 255
};

/* Service codes on the wire. */
enum {
    ND698_SVC_LINK_REQUEST = 1,
    ND698_SVC_LINK_RESPONSE = 129,
    ND698_SVC_CONNECT_REQUEST = 2,
    ND698_SVC_RELEASE_REQUEST = 3,
    ND698_SVC_GET_REQUEST = 5,
    ND698_SVC_SET_REQUEST = 6,
    ND698_SVC_ACTION_REQUEST = 7,
    ND698_SVC_REPORT_RESPONSE = 8,
    ND698_SVC_SECURITY_REQUEST = 16,
    ND698_SVC_SECURITY_RESPONSE = 144,
    ND698_SVC_ERROR_RESPONSE = 238
};

/* Data access result. Values are wire codes; the engine converts them once
 * at the response boundary. */
enum {
    DAR_SUCCESS = 0,
    DAR_HARDWARE_INVALID = 1,
    DAR_TEMP_INVALID = 2,
    DAR_RW_REJECT = 3,
    DAR_OBJECT_UNDEF = 4,
    DAR_IC_ERROR = 5,
    DAR_OBJECT_NOT_EXIST = 6,
    DAR_TYPE_NOT_MATCH = 7,
    DAR_BUFFER_OVERFLOW = 8,
    DAR_BLOCK_DATA_UNUSED = 9,
    DAR_BLOCK_TRANSFER_CANCEL = 10,
    DAR_NOT_IN_BLOCK_TRANSFER_STATE = 11,
    DAR_BLOCK_WRITE_CANCEL = 12,
    DAR_BLOCK_WRITE_STATE_NOT_EXIST = 13,
    DAR_BLOCK_NUM_INVALID = 14,
    DAR_UNAUTHORIZED = 15,
    DAR_COMM_SPEED_CANNOT_CHANGE = 16,
    DAR_TIME_ZONE_EXCEED = 17,
    DAR_DAY_INTERVAL_EXCEED = 18,
    DAR_TARIFF_NUM_EXCEED = 19,
    DAR_SECURITY_AUTH_NOT_MATCH = 20,
    DAR_REPEAT_TOPUP = 21,
    DAR_ESAM_CHECK_FAILED = 22,
    DAR_SECURITY_AUTH_FAILED = 23,
    DAR_CUSTOMER_NUM_NOT_MATCH = 24,
    DAR_TOPUP_TIMES_ERROR = 25,
    DAR_TOPUP_EXCEED_MAX_VALUE = 26,
    DAR_ADDRESS_ABNORMAL = 27,
    DAR_SYMMETRIC_DESCRYPT_ERROR = 28,
    DAR_ASYMMETRIC_DESCRYPT_ERROR = 29,
    DAR_SIGNATURE_ERROR = 30,
    DAR_METER_SUSPEND = 31,
    DAR_TIME_TAG_INVALID = 32,
    DAR_REQUEST_TIMEOUT = 33,
    DAR_ESAM_P1P2_ERROR = 34,
    DAR_ESAM_LC_ERROR = 35,
    DAR_EX_TAG_ERROR = 251,
    DAR_EX_OI_INVALID = 252,
    DAR_EX_STORAGE_DEPTH_ERROR = 253,
    DAR_EX_READ_WRITE_ERROR = 254,
    DAR_OTHERS_ERROR = 255
};

/* 38-byte CONNECT wire body; the identity and byte order of the legacy
 * struct are part of the network contract. */
typedef struct {
    uint16_t pro_ver;
    uint8_t protocal_conformance[8];
    uint8_t function_conformance[16];
    uint16_t send_frm_size;
    uint16_t recv_frm_size;
    uint8_t client_win_size;
    uint16_t client_apdu_size;
    uint32_t connect_time;
    uint8_t connect_mode;
} nd698_connect_t;

/* CONNECT mechanism result bytes (wire values). */
enum {
    DL698_SEC_SUCCESS = 0,
    DL698_SEC_PASSWORD_ERR = 1,
    DL698_SEC_SYMMETRIC_DECODE_ERR = 2,
    DL698_SEC_ASYMMETRIC_DECODE_ERR = 3,
    DL698_SEC_SIGNATURE_ERR = 4,
    DL698_SEC_VERSION_NOT_MATCH = 5,
    DL698_SEC_ESM_ERR = 6,
    DL698_SEC_OTHERS_ERR = 255
};

/* Report masks and 2015 status bits (target policy contract). */
#define RPT_2015_ESAM_ERR           (1u << 30)
#define RPT_2015_RTC_BATTERY_LOW    (1u << 28)
#define RPT_2015_MEMORIZER_ERR      (1u << 26)
#define RPT_2015_READ_BATTERY_LOW   (1u << 23)
#define RPT_2015_OVERDRAFT          (1u << 22)
#define RPT_2015_SWITCH_OFF_SUCCEES (1u << 17)
#define RPT_2015_SWITCH_ON_SUCCEES  (1u << 16)

/* Internal result: status for control flow, DAR only when an error answer is
 * built at the response boundary. */
typedef enum {
    ND698_STATUS_OK = 0,
    ND698_STATUS_SILENT,
    ND698_STATUS_ERROR
} nd698_status_t;

typedef struct {
    nd698_status_t status;
    int dar;
} nd698_result_t;

/* Write an octet-string OI header (TYPE 0x09, length 2, OI). */
uint8_t nd698_axdr_put_oid(uint8_t *buf, uint16_t oi);

/* ------------------------------------------------------------------ *
 * Target-visible compatibility surface, one definition each. The names
 * and values are the pre-rewrite public surface that target code still
 * uses; S4 replaces the include paths, not the values.
 * ------------------------------------------------------------------ */

#define CA_TYPE_TER(ca)     (((ca) & 0xF0u) == 0u)
#define DIR(ctrl)           (((ctrl) >> 7) & 0x01)
#define SA_TYPE(sa)         (((sa) & 0xC0u) >> 6)
#define is_scrambler_set(ctrl) ((((ctrl) >> 3) & 0x01) != 0)

#define get_OAD_OIA1(oad)       ((uint8_t)(((oad) & 0xF0000000u) >> 28))
#define get_OAD_Class(oad)      ((uint8_t)(((oad) & 0xF0000000u) >> 28))
#define get_OAD_Attribute(oad)  ((uint8_t)(((oad) & 0x00001F00u) >> 8))
#define get_OAD_Index(oad)      ((uint8_t)((oad) & 0x000000FFu))
#define get_OAD_Schem(oad)      ((uint8_t)(0x07u & (uint8_t)((oad) >> 13)))
#define get_OAD_OI(oad)         ((uint16_t)(((oad) & 0xFFFF0000u) >> 16))
#define ignore_OAD_Schem(oad)   ((uint32_t)((oad) & 0xFFFF1FFFu))

enum {
    SA_TYPE_SINGLE = 0,
    SA_TYPE_GENERAL = 1,
    SA_TYPE_GROUP = 2,
    SA_TYPE_BROADECAST = 3
};

/* A-XDR tag names used by target encoders. Values match ND698_TYPE_*. */
enum {
    TYPE_null = ND698_TYPE_NULL,
    TYPE_array = ND698_TYPE_ARRAY,
    TYPE_structure = ND698_TYPE_STRUCTURE,
    TYPE_bool = ND698_TYPE_BOOL,
    TYPE_bit_string = ND698_TYPE_BIT_STRING,
    TYPE_double_long = ND698_TYPE_DOUBLE_LONG,
    TYPE_double_long_unsigned = ND698_TYPE_DOUBLE_LONG_UNSIGNED,
    TYPE_octet_string = ND698_TYPE_OCTET_STRING,
    TYPE_visible_string = ND698_TYPE_VISIBLE_STRING,
    TYPE_integer = ND698_TYPE_INTEGER,
    TYPE_long = ND698_TYPE_LONG,
    TYPE_unsigned = ND698_TYPE_UNSIGNED,
    TYPE_long_unsigned = ND698_TYPE_LONG_UNSIGNED,
    TYPE_long64 = ND698_TYPE_LONG64,
    TYPE_long64_unsigned = ND698_TYPE_LONG64_UNSIGNED,
    TYPE_enum = ND698_TYPE_ENUM,
    TYPE_date_time_s = ND698_TYPE_DATE_TIME_S,
    TYPE_date = ND698_TYPE_DATE,
    TYPE_OI = ND698_TYPE_OI,
    TYPE_OAD = ND698_TYPE_OAD,
    TYPE_OMD = ND698_TYPE_OMD,
    TYPE_RN = ND698_TYPE_RN,
    TYPE_CSD = ND698_TYPE_CSD,
    TYPE_COMDCB = ND698_TYPE_COMDCB,
    TYPE_Scaler_Unit = ND698_TYPE_SCALER_UNIT
};

/* Scaler units as carried on the wire. */
enum {
    unit_year = 1,
    unit_month = 2,
    unit_week = 3,
    unit_day = 4,
    unit_hour = 5,
    unit_minute = 6,
    unit_second = 7,
    unit_angle = 8,
    unit_tempture = 9,
    unit_currency = 10,
    unit_W = 27,
    unit_kW = 28,
    unit_VA = 29,
    unit_kVA = 30,
    unit_var = 31,
    unit_kvar = 32,
    unit_kWh = 33,
    unit_kVAh = 34,
    unit_kvarh = 35,
    unit_A = 36,
    unit_V = 38,
    unit_Hz = 47,
    unit_percent = 51,
    unit_byte = 52,
    unit_price = 54,
    unit_Ah = 55,
    unit_ohters = 254,
    unit_undefined = 255
};

enum {
    SECURITY_CHOICE_0_Plaintext = 0,
    SECURITY_CHOICE_1_Ciphertext = 1
};

enum {
    AUTH_SID_MAC = 0,
    AUTH_RN = 1,
    AUTH_RN_MAC = 2,
    AUTH_SID = 3
};

enum {
    R_3320 = 0,
    R_2015 = 1,
    R_3011_END = 2,
    R_3011_START = 3
};

#define ACTIVE_REPORT_3320       (1u << R_3320)
#define ACTIVE_REPORT_2015       (1u << R_2015)
#define ACTIVE_REPORT_3011_END   (1u << R_3011_END)
#define ACTIVE_REPORT_3011_START (1u << R_3011_START)

#define FR_698_CHL_IR       ND698_CHL_IR
#define FR_698_CHL_RS485_1  ND698_CHL_RS485_1
#define FR_698_CHL_PLC      ND698_CHL_PLC
#define FR_698_CHL_RS485_2  ND698_CHL_RS485_2
#define FR_698_CHL_NUM      ND698_CHL_NUM

#define Max698len       544
#define Max698_apdu     ND698_MAX_APDU
#define Max698_apdu_rx  ND698_MAX_APDU_RX
#define cache_max       ND698_MAX_APDU_RX
#define REQ_RCSD_MAXNUM ND698_REQ_RCSD_MAX

struct para_698_tag_t {
    uint8_t tag;
    uint8_t *ctrlblock_para;
    uint8_t datalen;
};

struct event_para_pack_t {
    struct para_698_tag_t event_para[10];
    uint8_t para_num;
};

struct frozen_obj_t {
    uint16_t PeriodId;
    uint16_t PeriodLen;
    uint16_t CaptureId;
    uint16_t CaptureLen;
    uint16_t DepthId;
    uint16_t DepthLen;
};

#endif
