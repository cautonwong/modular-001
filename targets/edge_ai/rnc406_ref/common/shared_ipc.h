#ifndef ND_TARGETS_EDGE_AI_RNC406_REF_COMMON_SHARED_IPC_H
#define ND_TARGETS_EDGE_AI_RNC406_REF_COMMON_SHARED_IPC_H

#include "components/ipc/amp/dualcore.h"

/* Both linker scripts place this 64-byte-aligned control block inside the
 * board's .shared_ipc_sram bank through the non-cacheable aliases (Core0
 * 0x100FF000, Core1 0x900FF000). The region is reserved by the linker, not
 * by a C object. */
extern nd_amp_ipc_storage_t s_shared_ipc;

#endif
