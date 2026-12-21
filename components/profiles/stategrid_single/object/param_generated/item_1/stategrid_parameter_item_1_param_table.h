/* Native C11 State Grid 698 parameter item table (direct-copy domain). */
#ifndef ND_SCHEMA_STATEGRID_PARAMETER_ITEM_1_PARAM_TABLE_H
#define ND_SCHEMA_STATEGRID_PARAMETER_ITEM_1_PARAM_TABLE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef ND_PARAM_TABLE_TYPES_DEFINED
#define ND_PARAM_TABLE_TYPES_DEFINED

typedef struct {
    uint16_t first_id;
    uint16_t last_id;
    uint32_t size;
    const uint8_t *data;
} nd_param_default_t;

typedef struct {
    uint16_t first_id;
    uint16_t last_id;
} nd_param_init_range_t;

typedef struct {
    int32_t  return_code;
    uint32_t addr;
    uint32_t size;
    uint32_t offset;
} nd_param_info_t;

#endif /* ND_PARAM_TABLE_TYPES_DEFINED */

#ifndef ND_PARAM_COMPACT_T_DEFINED
#define ND_PARAM_COMPACT_T_DEFINED
typedef struct {
    uint16_t first_id;
    uint8_t  count;   /* ids covered by this row, 1..255 */
    uint8_t  len;     /* bytes per id, 1..255 */
    uint16_t addr;    /* base offset in the parameter block */
} nd_param_compact_t;
typedef struct {
    uint16_t row;     /* index into nd_param_compact_t rows */
    const uint8_t *data;
} nd_param_compact_default_t;
_Static_assert(sizeof(nd_param_compact_t) == 6u, "compact parameter row must be 6 bytes");
#endif /* ND_PARAM_COMPACT_T_DEFINED */

_Static_assert(sizeof(nd_param_info_t) == 16u, "parameter info tuple must be 16 bytes");

#define ND_SG_PARAMETER_1_PARAM_RANGE_COUNT  (14u)
#define ND_SG_PARAMETER_1_PARAM_BLOCK_BYTES (374u)
#define ND_SG_PARAMETER_1_PARAM_ID_CAPACITY  (65536u)
#define ND_SG_PARAMETER_1_PARAM_ID_COUNT     (14u)
#define ND_SG_PARAMETER_1_PARAM_DEFAULT_COUNT (1u)
#define ND_SG_PARAMETER_1_PARAM_INIT_COUNT    (1u)

/* Default-data side table symbols (sorted, defined by the profile). */
extern const uint8_t init_EC_SaveDiff_E[];

static inline uint32_t nd_sg_parameter_1_param_block_bytes(void) {
    return ND_SG_PARAMETER_1_PARAM_BLOCK_BYTES;
}

/* Compact range table: first id, id count, bytes per id, prefix-sum address. */
static const nd_param_compact_t k_sg_parameter_1_param_rows[14] = {
    { 0x0406u, 1u, 2u, 190u }, /* ids 0x0406..0x0406 */
    { 0x044Cu, 1u, 30u, 68u }, /* ids 0x044C..0x044C */
    { 0x044Du, 1u, 30u, 100u }, /* ids 0x044D..0x044D */
    { 0x044Eu, 1u, 8u, 132u }, /* ids 0x044E..0x044E */
    { 0x044Fu, 1u, 8u, 142u }, /* ids 0x044F..0x044F */
    { 0x0450u, 1u, 8u, 152u }, /* ids 0x0450..0x0450 */
    { 0x0451u, 1u, 4u, 162u }, /* ids 0x0451..0x0451 */
    { 0x0452u, 1u, 16u, 168u }, /* ids 0x0452..0x0452 */
    { 0x0453u, 1u, 2u, 186u }, /* ids 0x0453..0x0453 */
    { 0x07D0u, 1u, 160u, 198u }, /* ids 0x07D0..0x07D0 */
    { 0x07D1u, 1u, 12u, 360u }, /* ids 0x07D1..0x07D1 */
    { 0x07E4u, 1u, 2u, 194u }, /* ids 0x07E4..0x07E4 */
    { 0x0BB8u, 1u, 60u, 0u }, /* ids 0x0BB8..0x0BB8 */
    { 0x0BB9u, 1u, 4u, 62u }, /* ids 0x0BB9..0x0BB9 */
};

_Static_assert(sizeof(k_sg_parameter_1_param_rows) / sizeof(k_sg_parameter_1_param_rows[0]) == ND_SG_PARAMETER_1_PARAM_RANGE_COUNT, "compact parameter row count drift");

/* Default-data side table: a row index into the compact table plus
 * the init symbol. First id and size come from that row.
 */
static const nd_param_compact_default_t k_sg_parameter_1_param_defaults[1] = {
    { 11u, init_EC_SaveDiff_E },
};

/* Direct-copy init ranges; every other default follows the prefix/repeat rule. */
static const nd_param_init_range_t k_sg_parameter_1_param_init_ranges[1] = {
    { 0x0000u, 0xFFFFu },
};

static inline int nd_sg_parameter_1_param_find(uint16_t id) {
    size_t lo = 0u, hi = ND_SG_PARAMETER_1_PARAM_RANGE_COUNT;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2u;
        uint32_t first = (uint32_t)k_sg_parameter_1_param_rows[mid].first_id;
        if ((uint32_t)id < first) {
            hi = mid;
        } else if ((uint32_t)id >= first + (uint32_t)k_sg_parameter_1_param_rows[mid].count) {
            lo = mid + 1u;
        } else {
            return (int)mid;
        }
    }
    return -1;
}

static inline const nd_param_compact_t *nd_sg_parameter_1_param_range(uint16_t id) {
    int idx = nd_sg_parameter_1_param_find(id);
    return (idx >= 0) ? &k_sg_parameter_1_param_rows[(size_t)idx] : NULL;
}

static inline int nd_sg_parameter_1_param_lookup(uint16_t id, nd_param_info_t *out) {
    const nd_param_compact_t *row = nd_sg_parameter_1_param_range(id);
    if (out != NULL) {
        out->return_code = -1;
        out->addr = 0u;
        out->size = 0u;
        out->offset = 0u;
    }
    if (row == NULL) {
        return -1;
    }
    if (out != NULL) {
        out->return_code = 1;
        out->addr = (uint32_t)row->addr;
        out->size = (uint32_t)row->count * row->len + 2u;
        out->offset = (uint32_t)(id - row->first_id) * row->len;
    }
    return 0;
}

static inline int nd_sg_parameter_1_param_check(void) {
    size_t i, j;
    uint32_t total = 0u;
    if (ND_SG_PARAMETER_1_PARAM_RANGE_COUNT == 0u) {
        return -1;
    }
    for (i = 0u; i < ND_SG_PARAMETER_1_PARAM_RANGE_COUNT; ++i) {
        const nd_param_compact_t *row = &k_sg_parameter_1_param_rows[i];
        uint32_t row_bytes;
        if (row->count == 0u || row->len == 0u) {
            return -1;
        }
        row_bytes = (uint32_t)row->count * (uint32_t)row->len + 2u;
        if ((uint32_t)row->first_id + (uint32_t)row->count > 65536u) {
            return -1;
        }
        if ((uint32_t)row->addr + row_bytes > ND_SG_PARAMETER_1_PARAM_BLOCK_BYTES) {
            return -1;
        }
        if (i > 0u) {
            const nd_param_compact_t *prev = &k_sg_parameter_1_param_rows[i - 1u];
            uint32_t prev_end = (uint32_t)prev->first_id + (uint32_t)prev->count;
            if (prev_end > (uint32_t)row->first_id) {
                return -1;
            }
        }
        for (j = 0u; j < i; ++j) {
            uint32_t other = (uint32_t)k_sg_parameter_1_param_rows[j].addr;
            uint32_t other_end = other + (uint32_t)k_sg_parameter_1_param_rows[j].count * (uint32_t)k_sg_parameter_1_param_rows[j].len + 2u;
            if (other < (uint32_t)row->addr + row_bytes && (uint32_t)row->addr < other_end) {
                return -1;
            }
        }
        total += row_bytes;
        if (total > 65535u) {
            return -1;
        }
    }
    if (total != ND_SG_PARAMETER_1_PARAM_BLOCK_BYTES) {
        return -1;
    }
    for (i = 0u; i < ND_SG_PARAMETER_1_PARAM_DEFAULT_COUNT; ++i) {
        uint16_t row = k_sg_parameter_1_param_defaults[i].row;
        if (row >= ND_SG_PARAMETER_1_PARAM_RANGE_COUNT) {
            return -1;
        }
        if (k_sg_parameter_1_param_defaults[i].data == NULL) {
            return -1;
        }
        if (i > 0u && k_sg_parameter_1_param_rows[k_sg_parameter_1_param_defaults[i - 1u].row].first_id >= k_sg_parameter_1_param_rows[row].first_id) {
            return -1;
        }
    }
    for (i = 0u; i < ND_SG_PARAMETER_1_PARAM_INIT_COUNT; ++i) {
        if (k_sg_parameter_1_param_init_ranges[i].first_id > k_sg_parameter_1_param_init_ranges[i].last_id) {
            return -1;
        }
        if (i > 0u && k_sg_parameter_1_param_init_ranges[i - 1u].last_id >= k_sg_parameter_1_param_init_ranges[i].first_id) {
            return -1;
        }
    }
    return 0;
}

#ifdef __cplusplus
}
#endif

#endif /* ND_SCHEMA_STATEGRID_PARAMETER_ITEM_1_PARAM_TABLE_H */
