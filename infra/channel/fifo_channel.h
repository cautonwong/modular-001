#ifndef ND_INFRA_CHANNEL_FIFO_CHANNEL_H
#define ND_INFRA_CHANNEL_FIFO_CHANNEL_H

#include "components/services/channel/nd_channel.h"

struct fifo_t;

typedef struct {
    struct fifo_t *fifo;
} nd_fifo_channel_t;

void nd_fifo_channel_init(nd_channel_t *channel, nd_fifo_channel_t *storage,
                          struct fifo_t *fifo);

struct fifo_t *nd_fifo_channel_fifo(const nd_channel_t *channel);

#endif
