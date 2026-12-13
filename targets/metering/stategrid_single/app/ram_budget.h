#ifndef ND_TARGET_STATEGRID_METER_APP_RAM_BUDGET_H
#define ND_TARGET_STATEGRID_METER_APP_RAM_BUDGET_H

#include <stddef.h>
#include <stdint.h>

#include "components/protocol/dl698/nd698_engine.h"
#include "components/protocol/dl698/nd698_types.h"
#include "components/protocol/dl645/nd645_types.h"
#include "components/core/fifo/fifo.h"
#include "components/profiles/stategrid_single/persistence/meter_record.h"
#include "targets/metering/stategrid_single/tools/app_resource_tool/resource_tool.h"
#include "targets/metering/stategrid_single/app/stategrid_context.h"

/*
 * stategrid_meter allocates every object from one arena. The first
 * STG_RAM_METADATA_SIZE bytes hold the context, the block devices and the
 * resource-block metadata; each add_block takes its size out of the rest.
 * __nd_malloc rounds every request up to 4 bytes, so each term below rounds
 * the same way. The static asserts fail the build when a block's inner
 * allocations no longer fit or the blocks no longer fit the arena. sizeof is
 * the compiling toolchain's: the host simulation and the Cortex-M0 build each
 * check their own layout.
 */
/* The arena is the sum of its blocks plus a small margin, so the ARM link
 * fails if a block grows past the part's RAM instead of reserving slack. */
#define STG_RAM_ARENA_MARGIN 256u
/* The relay load-control arena lives in the context, so the metadata block
 * carries its 128-byte buffer on top of the 2 KiB. The instance work area
 * (the shared event/report scratch and the commit ring) also lives in the
 * context. The block is sized from its own measured contents (each term is
 * ALIGN4 of the compiling layout) plus a 32-byte guard; the arena keeps its
 * 256-byte end margin. */
#define STG_WORK_AREA_BYTES ((uint32_t)sizeof(stg_work_area_t))
#define STG_RAM_METADATA_SIZE (STG_RAM_METADATA_USED + 32u)
#define STG_RAM_CACHE_BLOCK_SIZE 2108u
#define STG_RAM_MBASE_BLOCK_SIZE 1600u

/*
 * RS485-1, the PLC module and IR carry the three 698 channels this product
 * has; a fourth channel is not a product configuration. The 698 block is
 * sized from this count and stategrid_meter_entry.c asserts the channel
 * table has the same number of links, so adding a channel means bumping
 * this count, which resizes the block and re-checks the budget.
 */
#define STG_698_LINK_COUNT 3u

#define STG_ALIGN4(n) (((n) + 3u) & ~3u)

/* Product wire limit for the 698 frame layer; one request ring and one frame
 * buffer per link stay at that width. */
#define STG_698_WIRE_FRAME_MAX 544u
#define STG_698_APDU_CACHE_SIZE 2048u

/* The engine is opaque, so the budget uses the size bound its own
 * _Static_assert guarantees; the slot holds per-link state only. */
#define STG_698_ENGINE_STORAGE ND698_ENGINE_STORAGE_MAX
#define STG_698_RX_RING_SIZE STG_698_WIRE_FRAME_MAX
/* One protocol scratch serves the three 698 engines and the 645 object
 * port. The simulation and the product loop run the two protocols
 * serially, and the 645 engine keeps its follow window in its own
 * storage, so no request outlives a poll pass. 1200 is the legacy 645
 * port buffer width. */
#define STG_698_SCRATCH_SIZE 1200u
#define STG_698_TX_OFFSET 24u
#define STG_698_TX_SIZE (STG_698_WIRE_FRAME_MAX + 32u)
/* One APDU work area (request + response) is shared by the three links; a
 * link owns it for a transaction, including a segmented one. */
#define STG_698_WORK_BUFFER_SIZE ND698_MAX_APDU_RX

#define STG_698_CHANNEL_SIZE                  \
    (STG_ALIGN4(STG_698_ENGINE_STORAGE)       \
     + 2u * STG_ALIGN4(sizeof(struct fifo_t)) \
     + STG_ALIGN4(STG_698_WIRE_FRAME_MAX)     \
     + STG_ALIGN4(STG_698_TX_SIZE)            \
     + STG_ALIGN4(STG_698_RX_RING_SIZE))

/* One scratch span, one frame buffer and one APDU work area are shared by
 * the three links. */
#define STG_698_SHARED_SIZE                                      \
    (STG_ALIGN4(STG_698_SCRATCH_SIZE) + STG_ALIGN4(STG_698_TX_SIZE) \
     + STG_ALIGN4(sizeof(nd698_apdu_work_t))                     \
     + 2u * STG_ALIGN4(STG_698_WORK_BUFFER_SIZE))

#define STG_698_BLOCK_SIZE \
    ((uint32_t)(STG_698_SHARED_SIZE + STG_698_LINK_COUNT * STG_698_CHANNEL_SIZE))

/* The single 645 link owns its engine, including the follow window. The
 * port scratch and the wire frame buffer are shared with the 698 links. */
#define STG_645_ENGINE_STORAGE ND645_ENGINE_STORAGE_MAX
#define STG_645_BLOCK_SIZE ((uint32_t)STG_ALIGN4(STG_645_ENGINE_STORAGE))

/*
 * Cache block contents: the RTC and key FIFOs, the APDU buffer and one
 * 8-byte FIFO per 698 channel in communication_channel_init.
 */
#define STG_RAM_CACHE_RTC_SIZE 4u
#define STG_RAM_CACHE_KEY_SIZE 8u
#define STG_RAM_CACHE_APDU_SIZE ((uint32_t)STG_698_APDU_CACHE_SIZE)
#define STG_RAM_CACHE_CHANNEL_SIZE 8u
#define STG_RAM_CACHE_USED                                      \
    (STG_ALIGN4(STG_RAM_CACHE_RTC_SIZE)                          \
     + STG_ALIGN4(STG_RAM_CACHE_KEY_SIZE)                        \
     + STG_ALIGN4(STG_RAM_CACHE_APDU_SIZE)                       \
     + STG_698_LINK_COUNT * STG_ALIGN4(STG_RAM_CACHE_CHANNEL_SIZE))

_Static_assert(STG_RAM_CACHE_USED <= STG_RAM_CACHE_BLOCK_SIZE,
               "stategrid_meter cache block allocations exceed the block");

/*
 * Metadata contents: the context, four block_device_t records (the RAM
 * device, the EEPROM and flash devices, and the 698 map) and eighteen
 * resource_block_t records (the root block, eight add_block, three
 * add_inside_block and six register_parameter/register_log).
 */
#define STG_RAM_METADATA_DEVICES 4u
#define STG_RAM_METADATA_BLOCKS 18u
#define STG_RAM_METADATA_USED                                            \
    (STG_ALIGN4(sizeof(stategrid_context_t))                             \
     + STG_RAM_METADATA_DEVICES * STG_ALIGN4(sizeof(struct block_device_t)) \
     + STG_RAM_METADATA_BLOCKS * STG_ALIGN4(sizeof(struct resource_block_t)))

_Static_assert(STG_RAM_METADATA_USED <= STG_RAM_METADATA_SIZE,
               "stategrid_meter metadata allocations exceed the metadata block");

/*
 * The mbase block holds the static, cache and persistent sections placed by
 * add_inside_block at offsets 0, static size and static plus cache size.
 */
#define STG_RAM_MBASE_STATIC_SIZE                                        \
    ((uint32_t)(nd_mbase_offset_static_section_end()                     \
                - nd_mbase_offset_static_section_start() + 1u))
#define STG_RAM_MBASE_CACHE_SIZE                                        \
    ((uint32_t)(nd_mbase_offset_cache_section_end()                      \
                - nd_mbase_offset_cache_section_start() + 1u))
#define STG_RAM_MBASE_PERSISTENT_SIZE                                   \
    ((uint32_t)(nd_mbase_offset_persistent_section_end()                 \
                - nd_mbase_offset_persistent_section_start() + 1u))
#define STG_RAM_MBASE_USED                                              \
    (STG_RAM_MBASE_STATIC_SIZE + STG_RAM_MBASE_CACHE_SIZE               \
     + STG_RAM_MBASE_PERSISTENT_SIZE)

_Static_assert(STG_RAM_MBASE_USED <= STG_RAM_MBASE_BLOCK_SIZE,
               "stategrid_meter mbase sections exceed the mbase block");

#define STG_RAM_ARENA_SIZE                                            \
    (STG_RAM_METADATA_SIZE + STG_RAM_CACHE_BLOCK_SIZE                 \
     + STG_698_BLOCK_SIZE + STG_645_BLOCK_SIZE                        \
     + STG_RAM_MBASE_BLOCK_SIZE + STG_RAM_ARENA_MARGIN)

_Static_assert(STG_RAM_METADATA_SIZE + STG_RAM_CACHE_BLOCK_SIZE
                       + STG_698_BLOCK_SIZE + STG_645_BLOCK_SIZE
                       + STG_RAM_MBASE_BLOCK_SIZE
                   <= STG_RAM_ARENA_SIZE,
               "stategrid_meter RAM blocks exceed the nd_memory arena");

#endif /* ND_TARGET_STATEGRID_METER_APP_RAM_BUDGET_H */
