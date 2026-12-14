/* RNC406 reset entry and the direct-mode machine trap entry.
 * The cores are RV32I; there is no ARM vector table. mtvec points at
 * nd_rnc406_trap_entry for bare-metal images; an RTOS variant installs its
 * own trap handler before it enables interrupts. */
    .section .text.startup
    .globl _start
    .type _start, @function
_start:
    csrci   mstatus, 8
    la      sp, _estack
    .option push
    .option norelax
    la      gp, __global_pointer$
    .option pop
    la      t0, _sidata
    la      t1, _sdata
    la      t2, _edata
1:
    bgeu    t1, t2, 2f
    lw      t3, 0(t0)
    sw      t3, 0(t1)
    addi    t0, t0, 4
    addi    t1, t1, 4
    j       1b
2:
    la      t1, _sbss
    la      t2, _ebss
3:
    bgeu    t1, t2, 4f
    sw      zero, 0(t1)
    addi    t1, t1, 4
    j       3b
4:
    call    nd_rnc406_system_init
    call    main
5:
    j       5b
    .size _start, .-_start

/* Save the caller-saved registers the C dispatcher may clobber, then let it
 * decode mcause. mret returns to the faulting or interrupted instruction. */
    .section .text.trap
    .balign 64
    .globl nd_rnc406_trap_entry
    .type nd_rnc406_trap_entry, @function
nd_rnc406_trap_entry:
    addi    sp, sp, -128
    sw      ra, 0(sp)
    sw      t0, 4(sp)
    sw      t1, 8(sp)
    sw      t2, 12(sp)
    sw      a0, 16(sp)
    sw      a1, 20(sp)
    sw      a2, 24(sp)
    sw      a3, 28(sp)
    sw      a4, 32(sp)
    sw      a5, 36(sp)
    sw      a6, 40(sp)
    sw      a7, 44(sp)
    sw      t3, 48(sp)
    sw      t4, 52(sp)
    sw      t5, 56(sp)
    sw      t6, 60(sp)
    csrr    a0, mcause
    csrr    a1, mepc
    call    nd_rnc406_trap_dispatch
    lw      ra, 0(sp)
    lw      t0, 4(sp)
    lw      t1, 8(sp)
    lw      t2, 12(sp)
    lw      a0, 16(sp)
    lw      a1, 20(sp)
    lw      a2, 24(sp)
    lw      a3, 28(sp)
    lw      a4, 32(sp)
    lw      a5, 36(sp)
    lw      a6, 40(sp)
    lw      a7, 44(sp)
    lw      t3, 48(sp)
    lw      t4, 52(sp)
    lw      t5, 56(sp)
    lw      t6, 60(sp)
    addi    sp, sp, 128
    mret
    .size nd_rnc406_trap_entry, .-nd_rnc406_trap_entry
