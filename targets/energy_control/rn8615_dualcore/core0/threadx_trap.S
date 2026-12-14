/* ThreadX low-level glue for RN8615 core0.
 * The vendor 6.4.3 GNU port (ports/risc-v64/gnu) is xlen-aware and supplies
 * the context switch code; this file supplies the chip-specific pieces the
 * port leaves to the platform: the system stack pointer, the unused-memory
 * anchor, mtvec, and the SysTimer compare source. */
    #include "tx_port.h"

    .section .text
    .globl _tx_initialize_low_level
    .type _tx_initialize_low_level, @function
_tx_initialize_low_level:
    csrci   mstatus, 8
    csrw    0x307, zero
    addi    sp, sp, -16
    STORE   ra, 0(sp)
    la      t0, _tx_thread_system_stack_ptr
    STORE   sp, 0(t0)
    la      t0, __tx_free_memory_start
    la      t1, _tx_initialize_unused_memory
    STORE   t0, 0(t1)
    la      t0, nd_rn8615_threadx_trap_entry
    csrw    mtvec, t0
    call    nd_rn8615_threadx_port_init
    LOAD    ra, 0(sp)
    addi    sp, sp, 16
    ret
    .size _tx_initialize_low_level, .-_tx_initialize_low_level

    .section .bss
    .align  4
    .globl  __tx_free_memory_start
__tx_free_memory_start:
    .space  64

    .section .text
    .balign 64
    .globl nd_rn8615_threadx_trap_entry
    .type nd_rn8615_threadx_trap_entry, @function
nd_rn8615_threadx_trap_entry:
    addi    sp, sp, -32*REGBYTES
    STORE   ra, 28*REGBYTES(sp)
    call    _tx_thread_context_save
    csrr    a0, mcause
    csrr    a1, mepc
    csrr    a2, mtval
    call    nd_rn8615_threadx_trap_handler
    call    _tx_thread_context_restore
    j       .
    .size nd_rn8615_threadx_trap_entry, .-nd_rn8615_threadx_trap_entry
