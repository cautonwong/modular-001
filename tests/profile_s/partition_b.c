/* Profile S reference Partition B: linked at 0x0800C000 with no PIC/GOT; it
 * calls the fixed resident table at 0x0800B000. NDB_VERSION changes the image
 * so the checker can relink B and prove A stays byte-identical. */
#include <stdint.h>

#include "components/mod_abi/nd_mod_abi.h"

#ifndef NDB_VERSION
#define NDB_VERSION 1
#endif

extern const nd_mod_abi_v1_t nd_resident_abi_v1;

volatile uint32_t nd_b_result;
volatile uint32_t nd_b_version = NDB_VERSION;

void partition_b_entry(void)
{
    nd_b_result = nd_resident_abi_v1.read_energy(0x1234u) + NDB_VERSION;
    for (;;) {
    }
}
