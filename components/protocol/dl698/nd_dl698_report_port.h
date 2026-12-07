#ifndef ND_PROTOCOL_DL698_REPORT_PORT_H
#define ND_PROTOCOL_DL698_REPORT_PORT_H

#include <stdint.h>

/* The 698 adapter keeps the report wire duties: the bounded APDU encoder, the
 * report frame layout and the REPORT-Response ACK decode. The product owns the
 * report scheduling, retry and list policy. The request and response values are
 * decoded: a job names the report kind and OAD, the source fills caller-owned
 * buffers with decoded OADs, and the decoded report list is edited in place.
 * Side-effect methods are grouped by capability behind semantic action enums.
 * The table holds no state and no context member; the composition root binds
 * the static const table and a per-link context once. */

#define ND_DL698_REPORT_LIST_MAX 60u
#define ND_DL698_REPORT_MAX_RCSD 30u

/* Decoded channel values, matching the 698 link order. */
enum {
    ND_DL698_REPORT_CHANNEL_IR = 0,
    ND_DL698_REPORT_CHANNEL_RS485_1 = 1,
    ND_DL698_REPORT_CHANNEL_PLC = 2,
    ND_DL698_REPORT_CHANNEL_RS485_2 = 3,
};

typedef enum {
    ND_DL698_REPORT_NONE = 0,
    ND_DL698_REPORT_3011_START,
    ND_DL698_REPORT_3011_END,
    ND_DL698_REPORT_NORMAL
} nd_dl698_report_kind_t;

typedef struct nd_dl698_report_job {
    nd_dl698_report_kind_t kind;
    uint32_t oad;          /* 3011: 0x30110200; NORMAL: 0 (both objects) */
    uint16_t record_index; /* 3011: selector-9 record index */
} nd_dl698_report_job_t;

typedef struct nd_dl698_report_list {
    uint8_t count;
    uint32_t oad[ND_DL698_REPORT_LIST_MAX];
} nd_dl698_report_list_t;

typedef struct nd_dl698_report_query {
    uint8_t get_data;        /* 1 when the caller will transmit the frame */
    uint8_t skip_3011_start; /* fallback probe after an empty 3011 frame */
} nd_dl698_report_query_t;

typedef struct nd_dl698_report_source {
    uint8_t include_3320;
    uint8_t include_2015;
    uint8_t item_count;
    uint8_t rcsd_n;
    uint32_t mask_2015;
    uint32_t *items;     /* caller buffer, ND_DL698_REPORT_LIST_MAX words */
    uint32_t *rcsd;      /* caller buffer, ND_DL698_REPORT_MAX_RCSD + 1 words */
    uint8_t items_capacity;
    uint8_t rcsd_capacity;
} nd_dl698_report_source_t;

typedef enum {
    ND_DL698_REPORT_STATE_UPDATE_2015 = 0, /* queue mask */
    ND_DL698_REPORT_STATE_CONFIRM_2015,    /* 1: pending cleared, 0: none */
    ND_DL698_REPORT_STATE_EVENT_OUT        /* drive the output pin; the target
                                              bumps the report PIID once here
                                              when a confirmation is pending */
} nd_dl698_report_state_action_t;

typedef enum {
    ND_DL698_REPORT_LIST_ADD = 0,        /* channel, oad */
    ND_DL698_REPORT_LIST_REMOVE,         /* oad, remove_variants */
    ND_DL698_REPORT_LIST_ACTIVE_CONFIRM, /* acknowledged entries */
    ND_DL698_REPORT_LIST_CONFIRM_DONE    /* channel, oad */
} nd_dl698_report_list_action_t;

typedef enum {
    ND_DL698_REPORT_FOLLOW_ENABLED = 0,
    ND_DL698_REPORT_CHANNEL_ENABLED, /* channel */
    ND_DL698_REPORT_LATEST_OAD,      /* list -> value.oad */
    ND_DL698_REPORT_MASK_2015,       /* channel -> value.mask */
    ND_DL698_REPORT_CONFIRM_VARIANT  /* value.oad in/out, value.sub out */
} nd_dl698_report_follow_action_t;

typedef struct nd_dl698_report_value {
    uint32_t oad;  /* latest OAD out, or confirm variant OAD in/out */
    uint32_t mask; /* 2015 state mask out */
    uint8_t sub;   /* confirmation variant sub-index out */
} nd_dl698_report_value_t;

typedef enum {
    ND_DL698_REPORT_STORAGE_READ = 0, /* 3320 list parameter bytes */
    ND_DL698_REPORT_STORAGE_WRITE
} nd_dl698_report_storage_action_t;

/* Cardinality >= 2 protocol seam: targets/metering/stategrid_single/app/dl698_report_port.c
 * and the host fake in tests/unit/test_nd698_report.c. -fstack-usage: callees are
 * those implementations only. */
typedef struct nd_dl698_report_port {
    /* 1: job ready, 0: nothing due (wait/none), <0: error. */
    int (*next)(void *ctx, const nd_dl698_report_query_t *query,
                nd_dl698_report_job_t *job);
    /* 1: plan a frame, 0: policy or source says skip, <0: error. */
    int (*source)(void *ctx, const nd_dl698_report_job_t *job,
                  const nd_dl698_report_query_t *query,
                  const nd_dl698_report_list_t *list,
                  nd_dl698_report_source_t *src);
    /* Persist the retry counters/piid after a build; delivered is len > 0. */
    int (*commit)(void *ctx, const nd_dl698_report_job_t *job,
                  const nd_dl698_report_query_t *query, int delivered);
    /* Periodic 2015 status sampling (battery, ESAM, storage). */
    int (*poll)(void *ctx);
    /* 2015 state actions; mask is used by UPDATE_2015, list by EVENT_OUT. */
    int (*state)(void *ctx, nd_dl698_report_state_action_t action,
                 uint32_t mask, const nd_dl698_report_list_t *list);
    /* Decoded list edits; 1: changed (CONFIRM_DONE: 1: applied). */
    int (*list)(void *ctx, nd_dl698_report_list_action_t action,
                uint16_t channel, uint32_t oad, uint8_t remove_variants,
                nd_dl698_report_list_t *list);
    /* Follow/confirmation queries and the confirmation variant. */
    int (*follow)(void *ctx, nd_dl698_report_follow_action_t action,
                  uint16_t channel, const nd_dl698_report_list_t *list,
                  nd_dl698_report_value_t *value);
    /* 3320 list parameter storage; the protocol owns the byte codec only. */
    int (*storage)(void *ctx, nd_dl698_report_storage_action_t action,
                   uint16_t channel, uint8_t *buffer, uint16_t length);
} nd_dl698_report_port_t;

#endif /* ND_PROTOCOL_DL698_REPORT_PORT_H */
