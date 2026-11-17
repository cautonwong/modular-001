#ifndef ND_EVENTS_RECORD_MESSAGE_H
#define ND_EVENTS_RECORD_MESSAGE_H

#include <stdint.h>

struct instance_t;

void nd_record_message_send(struct instance_t *instance, uint16_t record_id);

#endif
