#ifndef ND_TARGETS_EDGE_AI_RNC406_REF_COMMON_SHARED_IPC_H
#define ND_TARGETS_EDGE_AI_RNC406_REF_COMMON_SHARED_IPC_H

#include "components/ipc/amp/dualcore.h"

/* Both linker scripts place this 64-byte-aligned control block inside the
 * board's .shared_ipc_sram bank (Core0 alias 0x180FF000, Core1 alias
 * 0x980FF000). The region is reserved by the linker, not by a C object. */
extern nd_amp_ipc_storage_t s_shared_ipc;

#endif
