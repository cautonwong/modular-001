#ifndef ND_MOD_ABI_ND_MOD_ABI_H
#define ND_MOD_ABI_ND_MOD_ABI_H

/* Public face of the schema-generated module service ABI. The layout,
 * constants, per-slot capability mask and nd_mod_ptr_in_slot come from
 * components/protocol/schemas/mod_abi.yaml; this header only pins the
 * versioned type name the architecture specifies. */
#include "components/mod_abi/generated/mod_abi.h"

typedef nd_mod_abi_t nd_mod_abi_v1_t;

_Static_assert(offsetof(nd_mod_abi_v1_t, abi_crc32) == 12u,
               "the ABI table CRC stays at offset 12");
_Static_assert(ND_MOD_ABI_MAJOR == 1u,
               "nd_mod_abi_v1_t is ABI major 1");

#endif /* ND_MOD_ABI_ND_MOD_ABI_H */
