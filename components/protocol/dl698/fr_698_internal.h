#ifndef ND_APPLICATION_DL698_FR_698_INTERNAL_H
#define ND_APPLICATION_DL698_FR_698_INTERNAL_H

#include <stdint.h>
#include "fr_698.h"

/* The frame layer cannot size this request; dispatch it unchanged and let the
 * service handler reject it. Never use for a max length: only for requests
 * whose variable part makes the APDU tail unknowable before rejection. */
#define FRM_LEN_DEFER (-2)

int __get_apdu_data_len(struct context_698_t* ctx);
uint16_t fr_698_rx_remaining(const struct context_698_t *ctx);
int fr_698_object_get(void * instance, struct context_698_t *ctx,
                      uint32_t oad, uint8_t *out, uint16_t capacity,
                      uint8_t no_context);
int fr_segments_handle(void * instance, void * pipeline,
                       nd_dl698_msg_t* mesg);
int handle_scrambler(void * instance, void * pipeline,
                     nd_dl698_msg_t* mesg);
int __fr_segment_tx_handle(void * instance,
                           void * pipeline, nd_dl698_msg_t* mesg);
int __fr_send_handle(void * instance, void * pipeline,
                     nd_dl698_msg_t* mesg);
int fr_check_service_and_choice(void * instance,
                                void * pipeline,
                                nd_dl698_msg_t* mesg);

int fr_ctx_clear(void * instance, void * pipeline,
                 nd_dl698_msg_t* mesg);

int fr_security_request(void * instance, void * pipeline,
                        nd_dl698_msg_t* mesg);
int fr_handle_connect(void * instance, void * pipeline,
                      nd_dl698_msg_t* mesg);
int fr_handle_disconnect(void * instance,
                         void * pipeline, nd_dl698_msg_t* mesg);
int fr_handle_get_request(void * instance,
                          void * pipeline, nd_dl698_msg_t* mesg);
int fr_handle_set_action_request(void * instance,
                                 void * pipeline,
                                 nd_dl698_msg_t* mesg);
int fr_follow_report_optional(void * instance,
                              void * pipeline,
                              nd_dl698_msg_t* mesg);
int get_CONNECT_Request_len(void * instance,
                            void * pipeline,
                            nd_dl698_msg_t* mesg);
int get_GET_Request_len(void * instance,
                        void * pipeline, nd_dl698_msg_t* mesg);
int get_SET_and_ACTION_Request_len(void * instance,
                                   void * pipeline,
                                   nd_dl698_msg_t* mesg);
int support_broadcast_addr_cmd_check(uint8_t cmd, uint32_t oad);

/* One CRC-16/X-25 update step for the 698 frame layer. */
uint16_t nd698_crc16(uint16_t crc, uint8_t byte);
uint16_t nd698_crc16_finish(uint16_t crc);

/* Frame matcher: one byte per call. */
enum nd698_frame_result
{
    ND698_FRAME_NEED_MORE = 0,
    ND698_FRAME_HEADER_OK,
    ND698_FRAME_FRAME_OK,
    ND698_FRAME_REJECT,
};
enum nd698_frame_result nd698_frame_step(struct context_698_t *ctx,
                                         uint8_t byte);
int nd698_frame_match_byte(void *pctx, uint8_t *b);

int fr_pack_698_head(void * instance, void * pipeline,
                     nd_dl698_msg_t* mesg);
int fr_pack_698_apdu(void * instance, void * pipeline,
                     nd_dl698_msg_t* mesg);
int fr_pack_698_tail(void * instance, void * pipeline,
                     nd_dl698_msg_t* mesg);
uint16_t nd698_segment_tx_step(struct context_698_t *ctx, uint16_t apdu_len,
                               uint16_t max_len);
int fr_rx_698_end(void * instance, void * pipeline,
                  nd_dl698_msg_t* mesg);
int fr_timetag_check(void * instance, void * pipeline,
                     nd_dl698_msg_t* mesg);
int fr_pack_698_check(void * instance, void * pipeline,
                      nd_dl698_msg_t* mesg);
int fr_addr_handle(void * instance, void * pipeline,
                   nd_dl698_msg_t* mesg);
int fr_apdu_effective_check(void * instance,
                            void * pipeline,
                            nd_dl698_msg_t* mesg);
int fr_timeTag_optional(void * instance,
                        void * pipeline,
                        nd_dl698_msg_t* mesg);

#endif
