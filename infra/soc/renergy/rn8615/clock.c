#include "soc.h"

#include "rn8615_regs.h"

/* SYSFREQ_STA encodes the core clock in three bits (manual 4.6.2.15). */
static uint32_t decode_freq(uint32_t code)
{
    static const uint32_t table[7] = {
        32768u, 1843200u, 3686400u, 7372800u, 14745600u, 29491200u, 58982400u
    };

    return code < 7u ? table[code] : 0u;
}

uint32_t nd_rn8615_sys_clock_hz(void)
{
    uint32_t status = *nd_rn8615_reg32(ND_RN8615_SYSTEM_BASE,
                                       ND_RN8615_SYS_SYSFREQ_STA);
#if defined(ND_RN8615_CORE1)
    return decode_freq((status >> 4) & 0x7u);
#else
    return decode_freq(status & 0x7u);
#endif
}

int nd_rn8615_clock_set_profile(nd_rn8615_clock_profile_t profile)
{
    volatile uint32_t *div = nd_rn8615_reg32(ND_RN8615_SYSTEM_BASE,
                                             ND_RN8615_SYS_CORE_DIV);

    /* Only core 0 owns the documented CORE0 divide encodings. Core 1 keeps
     * the boot clock until the board defines its own profile table. */
    volatile uint32_t *psw = nd_rn8615_reg32(ND_RN8615_SYSTEM_BASE,
                                             ND_RN8615_SYS_PSW1);

    if (profile > ND_RN8615_CLOCK_DIV8) {
        return -1;
    }
#if defined(ND_RN8615_CORE1)
    if (profile != ND_RN8615_CLOCK_FULL) {
        return -1;
    }
    *psw = ND_RN8615_SYS_PSW_UNLOCK;
    *div = 0u;
    *psw = 0u;
    return 0;
#else
    *psw = ND_RN8615_SYS_PSW_UNLOCK;
    *div = (uint32_t)profile;
    *psw = 0u;
    return 0;
#endif
}
