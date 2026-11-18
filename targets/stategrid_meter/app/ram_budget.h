#ifndef ND_TARGET_STATEGRID_METER_APP_RAM_BUDGET_H
#define ND_TARGET_STATEGRID_METER_APP_RAM_BUDGET_H

#include <stddef.h>
#include <stdint.h>

#include "application/adapters/dl698/fr_698_context.h"
#include "infra/kernel/fifo.h"

/*
 * stategrid_meter allocates every object from one arena. The first
 * STG_RAM_METADATA_SIZE bytes hold the resource-block metadata; each
 * add_block takes its size out of the rest. nd_malloc rounds every request
 * up to 4 bytes, so the per-channel term rounds each allocation the same
 * way. The static assert fails the build when the blocks no longer fit.
 * sizeof is the compiling toolchain's: the host simulation and the
 * Cortex-M0 build each check their own layout.
 */
#define STG_RAM_ARENA_SIZE (24u * 1024u)
#define STG_RAM_METADATA_SIZE (2u * 1024u)
#define STG_RAM_CACHE_BLOCK_SIZE 2108u
#define STG_RAM_MBASE_BLOCK_SIZE (3u * 1024u)

/*
 * RS485-1, the PLC module and IR carry the three 698 channels this product
 * has; a fourth channel is not a product configuration. The 698 block is
 * sized from this count and stategrid_meter_entry.c asserts the channel
 * table has the same number of links, so adding a channel means bumping
 * this count, which resizes the block and re-checks the budget.
 */
#define STG_698_LINK_COUNT 3u

#define STG_ALIGN4(n) (((n) + 3u) & ~3u)

#define STG_698_CHANNEL_SIZE                  \
    (STG_ALIGN4(sizeof(struct context_698_t)) \
     + 3u * STG_ALIGN4(sizeof(struct fifo_t)) \
     + STG_ALIGN4(Max698_apdu) + 2u * STG_ALIGN4(Max698len))

#define STG_698_BLOCK_SIZE \
    ((uint32_t)(STG_698_LINK_COUNT * STG_698_CHANNEL_SIZE))

_Static_assert(STG_RAM_METADATA_SIZE + STG_RAM_CACHE_BLOCK_SIZE
                       + STG_698_BLOCK_SIZE + STG_RAM_MBASE_BLOCK_SIZE
                   <= STG_RAM_ARENA_SIZE,
               "stategrid_meter RAM blocks exceed the nd_memory arena");

#endif /* ND_TARGET_STATEGRID_METER_APP_RAM_BUDGET_H */
