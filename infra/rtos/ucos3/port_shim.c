#include "cpu_core.h"

/* uC/CPU replacement helpers that need a translation unit. */

CPU_INT08U CPU_CntLeadZeros(CPU_INT32U value)
{
    CPU_INT08U count = 0u;

    if (value == 0u) {
        return 32u;
    }
    while ((value & 0x80000000u) == 0u) {
        value <<= 1;
        count++;
    }
    return count;
}
