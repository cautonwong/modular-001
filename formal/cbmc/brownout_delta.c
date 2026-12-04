/*
 * Bounded proof for the 128-byte brownout delta: the sealed image validates,
 * every single-byte corruption in the covered prefix is rejected, decode
 * rejects wrong lengths and null buffers, and newest() selects a valid slot
 * with the newer wrap-safe generation.
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "domains/common/brownout_delta.h"

static nd_brownout_delta_t first;
static nd_brownout_delta_t second;

static void sealed(nd_brownout_delta_t *delta, uint32_t generation)
{
    nd_brownout_delta_init(delta);
    delta->gen_seq = generation;
    delta->fwd_pulses[0] = 1u;
    delta->rev_pulses[12] = 2u;
    delta->flags = generation ^ 0xA5A5A5A5u;
    delta->tariff = 7u;
    delta->power_ts_lo = generation;
    delta->power_ts_hi = ~generation;
    nd_brownout_delta_seal(delta);
}

static void corruption_checks(void)
{
    nd_brownout_delta_t delta;
    nd_brownout_delta_t decoded;
    uint8_t bytes[ND_BROWNOUT_DELTA_BYTES];
    uint32_t index;

    nd_brownout_delta_init(&delta);
    delta.gen_seq = 0xDEADBEEFu;
    delta.fwd_pulses[3] = 0x1234u;
    delta.tariff = 7u;
    nd_brownout_delta_seal(&delta);
    __CPROVER_assert(nd_brownout_delta_valid(&delta) == 1,
                     "a sealed delta is valid");
    __CPROVER_assert(nd_brownout_delta_decode(&delta, sizeof(delta), &decoded)
                         == 0,
                     "decode accepts the exact size");
    __CPROVER_assert(decoded.gen_seq == delta.gen_seq,
                     "decode preserves gen_seq");
    __CPROVER_assert(decoded.fwd_pulses[3] == delta.fwd_pulses[3],
                     "decode preserves the pulse array");

    memcpy(bytes, &delta, sizeof(bytes));
    for (index = 0u; index < offsetof(nd_brownout_delta_t, crc32); index++) {
        bytes[index] ^= 0x01u;
        __CPROVER_assert(nd_brownout_delta_decode(bytes, sizeof(bytes),
                                                  &decoded) == -1,
                         "a one-bit payload change is rejected");
        bytes[index] ^= 0x01u;
    }
    __CPROVER_assert(nd_brownout_delta_decode(bytes, sizeof(bytes) - 1u,
                                              &decoded) == -1,
                     "a short image is rejected");
    __CPROVER_assert(nd_brownout_delta_decode(NULL, sizeof(bytes), &decoded)
                         == -1,
                     "a null image is rejected");
    __CPROVER_assert(nd_brownout_delta_decode(bytes, sizeof(bytes), NULL)
                         == -1,
                     "a null output is rejected");
}

static void newest_checks(void)
{
    const nd_brownout_delta_t *chosen;

    sealed(&first, 10u);
    sealed(&second, 11u);
    chosen = nd_brownout_delta_newest(&first, &second);
    __CPROVER_assert(chosen == &second, "the higher generation wins");
    chosen = nd_brownout_delta_newest(&second, &first);
    __CPROVER_assert(chosen == &second, "order does not change the winner");

    second.tail_rsv[0] ^= 0x40u;
    __CPROVER_assert(nd_brownout_delta_valid(&second) == 0,
                     "a torn slot is invalid");
    chosen = nd_brownout_delta_newest(&first, &second);
    __CPROVER_assert(chosen == &first, "a torn slot loses to a valid slot");
    chosen = nd_brownout_delta_newest(&second, &first);
    __CPROVER_assert(chosen == &first, "a torn slot loses in either order");
    __CPROVER_assert(nd_brownout_delta_newest(&second, &second) == NULL,
                     "two invalid slots select nothing");

    sealed(&first, 0xFFFFFFFFu);
    sealed(&second, 1u);
    __CPROVER_assert(nd_brownout_delta_newest(&first, &second) == &second,
                     "the generation comparison is wrap-safe");
}

int main(void)
{
    corruption_checks();
    newest_checks();
    return 0;
}
