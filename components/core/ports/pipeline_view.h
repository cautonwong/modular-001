#ifndef ND_APPLICATION_PORTS_PIPELINE_VIEW_H
#define ND_APPLICATION_PORTS_PIPELINE_VIEW_H

#include <stddef.h>
#include <stdint.h>

/* The channel fields the protocol adapters read for one dispatch pass. The
 * target owns the context and FIFOs; the view only carries them. */
typedef struct nd_pipeline_view_t
{
    uint8_t id;
    void *ctx;
    void *in_queue;
    void *out_queue;
} nd_pipeline_view_t;

static inline void *nd_pipeline_ctx(const void *pipeline)
{
    const nd_pipeline_view_t *p = pipeline;

    return p != NULL ? p->ctx : NULL;
}

static inline uint32_t nd_pipeline_id(const void *pipeline)
{
    const nd_pipeline_view_t *p = pipeline;

    return p != NULL ? p->id : 0;
}

static inline void *nd_pipeline_in_queue(const void *pipeline)
{
    const nd_pipeline_view_t *p = pipeline;

    return p != NULL ? p->in_queue : NULL;
}

static inline void *nd_pipeline_out_queue(const void *pipeline)
{
    const nd_pipeline_view_t *p = pipeline;

    return p != NULL ? p->out_queue : NULL;
}

#endif
