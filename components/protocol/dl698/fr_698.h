#ifndef FR_698_H
#define FR_698_H
/* Forwarding header kept until S4: the single definitions of the target
 * macros live in nd698_types.h; the port headers keep the target DTOs
 * visible exactly as the pre-rewrite surface did. */
#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl698/nd_dl698_object_port.h"
#include "components/protocol/dl698/nd_dl698_record_port.h"
#include "components/protocol/dl698/nd_dl698_report_port.h"
#include "components/protocol/dl698/nd_dl698_security_port.h"
#include "components/protocol/dl698/nd_dl698_esam_port.h"
#include "components/protocol/dl698/nd_dl698_connect_security_port.h"
/* Target-provided helpers the pre-rewrite surface declared; the target
 * defines them, this header keeps the prototypes visible until S4. */
uint32_t dt_buf_to_second(uint8_t *dt);
int second_to_dt_buf(uint32_t timesec, uint8_t *dt);
int get_event_para_pack(void *instance, uint32_t oad,
                        struct event_para_pack_t *para_pack);
uint8_t get_event_oad_class(uint32_t oad);
#endif
