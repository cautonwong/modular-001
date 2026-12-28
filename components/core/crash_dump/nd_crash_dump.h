#ifndef ND_CORE_CRASH_DUMP_ND_CRASH_DUMP_H
#define ND_CORE_CRASH_DUMP_ND_CRASH_DUMP_H

#include <stddef.h>
#include <stdint.h>

#define ND_CRASH_DUMP_MAGIC 0x4E444344u
#define ND_CRASH_DUMP_VERSION 1u
#define ND_CRASH_DUMP_BYTES 64u

typedef enum {
    ND_CRASH_FAULT_HARD = 1u,
    ND_CRASH_FAULT_MEMMANAGE = 2u,
    ND_CRASH_FAULT_BUS = 3u,
    ND_CRASH_FAULT_USAGE = 4u,
    ND_CRASH_FAULT_WATCHDOG = 5u,
    ND_CRASH_FAULT_ASSERT = 6u
} nd_crash_fault_kind_t;

typedef struct {
    uint32_t magic;
    uint16_t version;
    uint8_t fault_kind;
    uint8_t active_task_id;
    uint32_t pc;
    uint32_t lr;
    uint32_t sp;
    uint32_t cfsr;
    uint32_t hfsr;
    uint32_t queue_high_watermark;
    uint32_t uptime_ms;
    uint32_t reset_count;
    uint8_t reserved[20];
    uint32_t crc32;
} nd_crash_dump_record_t;

_Static_assert(sizeof(nd_crash_dump_record_t) == ND_CRASH_DUMP_BYTES,
               "crash dump record must stay 64 bytes");

uint32_t nd_crash_dump_crc32(const uint8_t *data, size_t len);
int nd_crash_dump_encode(const nd_crash_dump_record_t *rec,
                         uint8_t out[ND_CRASH_DUMP_BYTES]);
int nd_crash_dump_decode(const uint8_t in[ND_CRASH_DUMP_BYTES],
                         nd_crash_dump_record_t *out);

#endif
