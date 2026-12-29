#include "components/core/rt_timing/nd_jitter_hist.h"

#include <stddef.h>
#include <stdint.h>

_Static_assert(ND_JITTER_HIST_BUCKETS == 8u,
               "bucket edge table must match the bucket count");

/* Upper edge of buckets 0..6; bucket 7 collects everything above 1000 us. */
static const uint32_t jitter_bucket_edges[ND_JITTER_HIST_BUCKETS - 1u] = {
    10u, 25u, 50u, 100u, 200u, 500u, 1000u
};

typedef struct {
    char *out;
    uint32_t cap;
    uint32_t len;
} jitter_dump_writer_t;

static uint32_t jitter_sat_add_u32(uint32_t value, uint32_t delta)
{
    if (delta > UINT32_MAX - value) {
        return UINT32_MAX;
    }
    return value + delta;
}

static uint32_t jitter_bucket_index(uint32_t elapsed_us)
{
    uint32_t index;
    for (index = 0u; index < (uint32_t)(ND_JITTER_HIST_BUCKETS - 1u);
         index++) {
        if (elapsed_us <= jitter_bucket_edges[index]) {
            return index;
        }
    }
    return ND_JITTER_HIST_BUCKETS - 1u;
}

void nd_jitter_hist_init(nd_jitter_hist_t *hist)
{
    uint32_t index;
    if (hist == NULL) {
        return;
    }
    hist->samples = 0u;
    hist->min_us = 0u;
    hist->max_us = 0u;
    hist->over_budget_count = 0u;
    hist->budget_us = 0u;
    for (index = 0u; index < ND_JITTER_HIST_BUCKETS; index++) {
        hist->bucket_counts[index] = 0u;
    }
}

void nd_jitter_hist_record(nd_jitter_hist_t *hist, uint32_t elapsed_us,
                           uint32_t budget_us)
{
    uint32_t bucket;
    if (hist == NULL) {
        return;
    }
    hist->budget_us = budget_us;
    bucket = jitter_bucket_index(elapsed_us);
    hist->bucket_counts[bucket] =
        jitter_sat_add_u32(hist->bucket_counts[bucket], 1u);
    hist->samples = jitter_sat_add_u32(hist->samples, 1u);
    if (hist->samples == 1u || elapsed_us < hist->min_us) {
        hist->min_us = elapsed_us;
    }
    if (elapsed_us > hist->max_us) {
        hist->max_us = elapsed_us;
    }
    if (budget_us > 0u && elapsed_us > budget_us) {
        hist->over_budget_count =
            jitter_sat_add_u32(hist->over_budget_count, 1u);
    }
}

static void jitter_dump_char(jitter_dump_writer_t *writer, char value)
{
    if (writer->len + 1u < writer->cap) {
        writer->out[writer->len] = value;
    }
    writer->len++;
}

static void jitter_dump_text(jitter_dump_writer_t *writer, const char *text)
{
    while (*text != '\0') {
        jitter_dump_char(writer, *text);
        text++;
    }
}

static void jitter_dump_u32(jitter_dump_writer_t *writer, uint32_t value)
{
    char digits[10];
    uint32_t count = 0u;
    if (value == 0u) {
        jitter_dump_char(writer, '0');
        return;
    }
    while (value > 0u && count < (uint32_t)sizeof(digits)) {
        digits[count] = (char)('0' + (char)(value % 10u));
        value /= 10u;
        count++;
    }
    while (count > 0u) {
        count--;
        jitter_dump_char(writer, digits[count]);
    }
}

int32_t nd_jitter_hist_dump(const nd_jitter_hist_t *hist, char *out,
                            uint32_t cap)
{
    jitter_dump_writer_t writer;
    uint32_t index;
    if (hist == NULL || out == NULL || cap == 0u) {
        return -1;
    }
    writer.out = out;
    writer.cap = cap;
    writer.len = 0u;
    jitter_dump_text(&writer, "jitter samples=");
    jitter_dump_u32(&writer, hist->samples);
    jitter_dump_text(&writer, " min_us=");
    jitter_dump_u32(&writer, hist->min_us);
    jitter_dump_text(&writer, " max_us=");
    jitter_dump_u32(&writer, hist->max_us);
    jitter_dump_text(&writer, " budget_us=");
    jitter_dump_u32(&writer, hist->budget_us);
    jitter_dump_text(&writer, " over_budget=");
    jitter_dump_u32(&writer, hist->over_budget_count);
    jitter_dump_text(&writer, " bins=");
    for (index = 0u; index < ND_JITTER_HIST_BUCKETS; index++) {
        if (index > 0u) {
            jitter_dump_char(&writer, ',');
        }
        jitter_dump_u32(&writer, hist->bucket_counts[index]);
    }
    out[writer.len < cap ? writer.len : cap - 1u] = '\0';
    if (writer.len > (uint32_t)INT32_MAX) {
        return -1;
    }
    return (int32_t)writer.len;
}
