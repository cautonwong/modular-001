#ifndef ND_IC_PROFILE_GENERIC_H
#define ND_IC_PROFILE_GENERIC_H

#include <stddef.h>

#include "components/protocol/dlms/include/nd_cosem_port.h"
#include "components/profiles/idis_pack3/cosem/nd_idis_profiles.h"

/* Two-pass GET seam. The count and emit passes derive every slot from one
 * nd_profile_store_snapshot, so a concurrent append or reset cannot change
 * the response between the passes. formal/tla/ProfileGet.tla models these
 * states; formal/tla/replay/profile_get_replay.c drives this API. */
typedef enum {
    ND_PG_IDLE = 0,
    ND_PG_COUNT,
    ND_PG_COUNTED,
    ND_PG_EMIT,
    ND_PG_ABORTED,
} nd_profile_get_mode_t;

typedef struct {
    nd_profile_store_snapshot_t snap;
    uint16_t cursor;
    uint16_t count;
    uint16_t emitted;
    uint8_t mode; /* nd_profile_get_mode_t */
} nd_profile_get_cursor_t;

/* A slot predicate is called before a slot is read with record == NULL: it
 * returns ND_PG_SLOT_READ to read the record and call again, SKIP to advance
 * without reading, COUNT to count a match without reading (count pass only),
 * or -1 to abort. With a record it returns 1 for a match, 0 for no match, or
 * -1 to abort. */
typedef enum {
    ND_PG_SLOT_SKIP = 0,
    ND_PG_SLOT_READ = 1,
    ND_PG_SLOT_COUNT = 2,
} nd_profile_get_slot_t;

typedef int (*nd_profile_get_match_fn)(void *ctx, uint8_t mode,
                                       uint16_t index, const uint8_t *record,
                                       size_t length);
typedef int (*nd_profile_get_emit_fn)(void *ctx, const uint8_t *record,
                                      size_t length);

/* Start captures one store snapshot and enters COUNT. */
int nd_profile_get_start(nd_profile_store_t *store,
                         nd_profile_get_cursor_t *cursor);

/* One step covers CountStep, CountAbort or CountDone at this cursor. It
 * returns -1 only when the call is invalid; an abort is the ABORTED mode. */
int nd_profile_get_count_step(nd_profile_store_t *store,
                              nd_profile_get_cursor_t *cursor,
                              nd_profile_get_match_fn match, void *match_ctx);

/* COUNTED -> EMIT with the cursor back at the first row. */
int nd_profile_get_emit_start(nd_profile_get_cursor_t *cursor);

/* One step covers EmitStep, EmitAbort or EmitDone at this cursor. A matching
 * row is handed to emit; the cursor returns to IDLE when the snapshot ends. */
int nd_profile_get_emit_step(nd_profile_store_t *store,
                             nd_profile_get_cursor_t *cursor,
                             nd_profile_get_match_fn match, void *match_ctx,
                             nd_profile_get_emit_fn emit, void *emit_ctx);

int nd_ic_profile_generic_get(void *ctx, uint8_t client_sap,
                              const nd_obis_t *ln, uint8_t attribute_id,
                              const nd_axdr_reader_t *selector,
                              nd_axdr_writer_t *out);

int nd_ic_profile_generic_action(void *ctx, uint8_t client_sap,
                                 const nd_obis_t *ln, uint8_t method_id,
                                 nd_axdr_reader_t *in, nd_axdr_writer_t *out);

#endif
