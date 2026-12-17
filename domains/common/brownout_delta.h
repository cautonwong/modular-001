#ifndef ND_DOMAIN_COMMON_BROWNOUT_DELTA_H
#define ND_DOMAIN_COMMON_BROWNOUT_DELTA_H

#include <stddef.h>
#include <stdint.h>

/* Two-tier power-fail record: only this fixed 128-byte delta is written in
 * the brownout window; full snapshots stay off that path. */

#define ND_BROWNOUT_DELTA_BYTES 128u
#define ND_BROWNOUT_DELTA_MAGIC 0x4244u /* "BD" */
#define ND_BROWNOUT_DELTA_VERSION 1u
#define ND_BROWNOUT_PULSE_SLOTS 13u

typedef struct {
    uint16_t magic;            /* 0 */
    uint8_t version;           /* 2 */
    uint8_t layout_flags;      /* 3 */
    uint32_t gen_seq;          /* 4 */
    uint16_t fwd_pulses[ND_BROWNOUT_PULSE_SLOTS]; /* 8, 26 bytes */
    uint16_t rev_pulses[ND_BROWNOUT_PULSE_SLOTS]; /* 34, 26 bytes */
    uint32_t flags;            /* 60 */
    uint16_t tariff;           /* 64 */
    uint16_t tariff_rsv;       /* 66 */
    uint32_t power_ts_lo;      /* 68 */
    uint32_t power_ts_hi;      /* 72 */
    uint8_t tail_rsv[48];      /* 76 */
    uint32_t crc32;            /* 124 */
} nd_brownout_delta_t;

_Static_assert(sizeof(nd_brownout_delta_t) == ND_BROWNOUT_DELTA_BYTES,
               "brownout delta must stay 128 bytes");
_Static_assert(offsetof(nd_brownout_delta_t, gen_seq) == 4u,
               "gen_seq offset");
_Static_assert(offsetof(nd_brownout_delta_t, fwd_pulses) == 8u,
               "fwd_pulses offset");
_Static_assert(offsetof(nd_brownout_delta_t, rev_pulses) == 34u,
               "rev_pulses offset");
_Static_assert(offsetof(nd_brownout_delta_t, flags) == 60u, "flags offset");
_Static_assert(offsetof(nd_brownout_delta_t, power_ts_lo) == 68u,
               "power_ts offset");
_Static_assert(offsetof(nd_brownout_delta_t, tail_rsv) == 76u,
               "tail_rsv offset");
_Static_assert(offsetof(nd_brownout_delta_t, crc32) == 124u, "crc offset");

/* Worst-case page-write plus one verification read. Callers compare the
 * result with BOARD_HOLDUP_MS / 2 in a compile-time assert. */
uint32_t nd_brownout_delta_write_ms(uint32_t page_write_ms,
                                    uint32_t page_bytes);
#define ND_BROWNOUT_MAX_WRITE_MS(page_ms, page_bytes) \
    (((ND_BROWNOUT_DELTA_BYTES + (page_bytes) - 1u) / (page_bytes)) \
         * (page_ms) \
     + 1u)

void nd_brownout_delta_init(nd_brownout_delta_t *delta);
void nd_brownout_delta_seal(nd_brownout_delta_t *delta);
int nd_brownout_delta_valid(const nd_brownout_delta_t *delta);
int nd_brownout_delta_decode(const void *bytes, size_t length,
                             nd_brownout_delta_t *out);

/* Picks the valid slot with the newer gen_seq; NULL when both are invalid.
 * The younger comparison is wrap-safe. */
const nd_brownout_delta_t *nd_brownout_delta_newest(
    const nd_brownout_delta_t *first, const nd_brownout_delta_t *second);

/* tail_rsv[0..3] carries the pulse-store base generation at capture time in
 * little-endian order. Zero means no recorded checkpoint (legacy record). */
void nd_brownout_delta_set_base_generation(nd_brownout_delta_t *delta,
                                           uint32_t generation);
uint32_t nd_brownout_delta_base_generation(const nd_brownout_delta_t *delta);

#endif
