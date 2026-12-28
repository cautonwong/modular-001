/* Shared RV32 ThreadX interrupt entry.
 *
 * _tx_thread_context_save allocates and saves its own 32-register frame and
 * _tx_thread_context_restore consumes that single frame, so this entry must
 * not allocate another frame (which leaked 128 bytes on every trap). The
 * chip wrapper defines ND_THREADX_TRAP_ENTRY and ND_THREADX_TRAP_HANDLER. */
    .section .text
    .balign 64
    .globl ND_THREADX_TRAP_ENTRY
    .type ND_THREADX_TRAP_ENTRY, @function
ND_THREADX_TRAP_ENTRY:
    call    _tx_thread_context_save
    csrr    a0, mcause
    csrr    a1, mepc
    csrr    a2, mtval
    call    ND_THREADX_TRAP_HANDLER
    call    _tx_thread_context_restore
    j       .
    .size ND_THREADX_TRAP_ENTRY, .-ND_THREADX_TRAP_ENTRY
