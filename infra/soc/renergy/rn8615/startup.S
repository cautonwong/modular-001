/*
 * Reset and trap entry for the Renergy RN8615 dual-core MCU (RV32IMA).
 *
 * The boot ROM fetches the first instruction at the core flash base. The
 * first word of .vtable is the reset jump. ECLIC vector mode uses the 147
 * handler words that follow; mtvt points at vector_base and mtvec (CLIC mode
 * 3) points at the common exception entry.
 */

    .equ CSR_MTVT,         0x307
    .equ CSR_MCOUNTINHIBIT, 0x320
    .equ MSTATUS_MIE,      0x8

    .section .vtable, "a", @progbits
    .globl vector_base
    .type vector_base, @object
vector_base:
    j _start
    .align 2
    .rept 2
    .word nd_rn8615_default_isr          /* 1..2 reserved */
    .endr
    .word nd_rn8615_software_isr         /* 3 machine software */
    .rept 3
    .word nd_rn8615_default_isr          /* 4..6 reserved */
    .endr
    .word nd_rn8615_timer_isr            /* 7 machine timer */
    .rept 104
    .word nd_rn8615_default_isr          /* 8..111 */
    .endr
    .word nd_rn8615_uart0_isr            /* 112 */
    .word nd_rn8615_uart1_isr            /* 113 */
    .word nd_rn8615_uart2_isr            /* 114 */
    .rept 30
    .word nd_rn8615_default_isr          /* 115..144 */
    .endr
    .word nd_rn8615_mailbox_internal_isr /* 145 */
    .word nd_rn8615_mailbox_host_isr     /* 146 */

    .section .text.init, "ax", @progbits
    .globl _start
    .type _start, @function
_start:
    csrci mstatus, MSTATUS_MIE
    csrci CSR_MCOUNTINHIBIT, 0x5

    .option push
    .option norelax
    la gp, __global_pointer$
    .option pop
    la sp, _sp

    la t0, vector_base
    csrw CSR_MTVT, t0
    la t0, nd_rn8615_exception_entry
    ori t0, t0, 3
    csrw mtvec, t0

    /* Copy .data from its flash LMA to RAM. */
    la t0, _data_lma
    la t1, _data
    la t2, _edata
1:
    bgeu t1, t2, 2f
    lw t3, 0(t0)
    sw t3, 0(t1)
    addi t0, t0, 4
    addi t1, t1, 4
    j 1b
2:
    /* Zero .bss. */
    la t1, __bss_start
    la t2, _end
3:
    bgeu t1, t2, 4f
    sw zero, 0(t1)
    addi t1, t1, 4
    j 3b
4:
    call nd_rn8615_system_init
    call main
5:
    wfi
    j 5b

    .size _start, . - _start

    .section .note.GNU-stack, "", @progbits
