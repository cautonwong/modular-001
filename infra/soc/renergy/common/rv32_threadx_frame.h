#ifndef ND_RV32_THREADX_FRAME_H
#define ND_RV32_THREADX_FRAME_H

#include <stddef.h>
#include <stdint.h>

/* RV32 ThreadX register frame (32 words = 128 bytes). The trap entry must not
 * allocate this frame itself: _tx_thread_context_save allocates it and
 * _tx_thread_context_restore pops it. */
typedef struct {
    uint32_t slot0;
    uint32_t slot1_to_27[27];
    uint32_t ra;      /* slot 28 */
    uint32_t slot29;
    uint32_t mepc;    /* slot 30 */
    uint32_t slot31;
} nd_rv32_threadx_frame_t;

_Static_assert(offsetof(nd_rv32_threadx_frame_t, ra) == 28u * sizeof(uint32_t),
               "RV32 ThreadX frame RA slot drifted");
_Static_assert(offsetof(nd_rv32_threadx_frame_t, mepc) == 30u * sizeof(uint32_t),
               "RV32 ThreadX frame mepc slot drifted");
_Static_assert(sizeof(nd_rv32_threadx_frame_t) == 32u * sizeof(uint32_t),
               "RV32 ThreadX frame must stay 32 words");

#endif
