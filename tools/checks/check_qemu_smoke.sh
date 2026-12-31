#!/usr/bin/env bash
# Lightweight instruction-level CPU/ISA smoke for the two ARMv8-M/RV32 cores.
# It only checks CPU/ISA behaviour: MPU register programming on Cortex-M33 and
# stack-pointer conservation across 1000 traps on RV32. SoC/board models stay
# out of scope. Missing QEMU or cross compilers are a graceful SKIP (exit 0).
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"

have() {
    command -v "$1" >/dev/null 2>&1
}

find_arm_cc() {
    if [ -n "${ARM_CC:-}" ] && command -v "$ARM_CC" >/dev/null 2>&1; then
        printf '%s\n' "$ARM_CC"
        return 0
    fi
    for candidate in arm-none-eabi-gcc arm-zephyr-eabi-gcc; do
        if command -v "$candidate" >/dev/null 2>&1; then
            printf '%s\n' "$candidate"
            return 0
        fi
    done
    return 1
}

find_riscv_cc() {
    if [ -n "${RISCV_CC:-}" ] && command -v "$RISCV_CC" >/dev/null 2>&1; then
        printf '%s\n' "$RISCV_CC"
        return 0
    fi
    for candidate in riscv64-zephyr-elf-gcc riscv32-unknown-elf-gcc \
                     riscv64-unknown-elf-gcc riscv64-linux-gnu-gcc; do
        if command -v "$candidate" >/dev/null 2>&1; then
            printf '%s\n' "$candidate"
            return 0
        fi
    done
    return 1
}

STRICT=0
if [ "${1:-}" = "--strict" ]; then
    STRICT=1
fi

ARM_QEMU="$(command -v qemu-system-arm || true)"
RISCV_QEMU="$(command -v qemu-system-riscv32 || true)"
if [ -z "$ARM_QEMU" ] && [ -z "$RISCV_QEMU" ]; then
    echo "SKIP (tool missing: qemu-system-arm/qemu-system-riscv32)"
    [ "$STRICT" -eq 1 ] && exit 1
    exit 0
fi

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

ARM_STATUS="SKIP (compiler missing)"
if [ -n "$ARM_QEMU" ] && ARM_CC="$(find_arm_cc)"; then
    cat > "$WORK/arm_startup.S" <<'ASM'
.syntax unified
.thumb
.section .vectors, "a", %progbits
.global _vectors
_vectors:
    .word _estack
    .word Reset_Handler
    .rept 62
    .word Default_Handler
    .endr
.section .text.Reset_Handler, "ax", %progbits
.global Reset_Handler
.thumb_func
Reset_Handler:
    ldr r0, =_estack
    mov sp, r0
    bl main
1:  b 1b
.thumb_func
Default_Handler:
    b Default_Handler
ASM
    cat > "$WORK/arm_mpu.c" <<'C'
#include <stdint.h>

static void write0(const char *text)
{
    register int r0 __asm__("r0") = 4;
    register const char *r1 __asm__("r1") = text;
    __asm__ volatile("bkpt 0xAB" : : "r"(r0), "r"(r1) : "memory");
}

static void exit_qemu(int code)
{
    register int r0 __asm__("r0") = 0x18;
    register int r1 __asm__("r1") = code;
    __asm__ volatile("bkpt 0xAB" : : "r"(r0), "r"(r1) : "memory");
    for (;;) {
    }
}

static volatile uint32_t *const mpu = (volatile uint32_t *)0xE000ED90u;

void main(void)
{
    mpu[1] = 0u;
    mpu[12] = 0xFFu;
    mpu[2] = 0u;
    mpu[3] = 0x00040006u;
    mpu[4] = 0x0004FFE1u;
    mpu[2] = 1u;
    mpu[3] = 0x20018003u;
    mpu[4] = 0x20019FE1u;
    mpu[1] = 5u;
    __asm__ volatile("dsb 0xf\nisb 0xf" : : : "memory");
    if (mpu[1] != 5u || mpu[12] != 0xFFu || mpu[2] != 1u
        || mpu[5] != 0u) {
        exit_qemu(0x20023);
    }
    write0("ARM MPU OK\n");
    exit_qemu(0x20026);
}
C
    cat > "$WORK/arm.ld" <<'LD'
MEMORY {
    FLASH (rx) : ORIGIN = 0x00000000, LENGTH = 256K
    RAM (rwx)  : ORIGIN = 0x20000000, LENGTH = 64K
}
ENTRY(Reset_Handler)
SECTIONS {
    .text : { KEEP(*(.vectors)) *(.text*) *(.rodata*) } > FLASH
    .data : { *(.data*) } > RAM AT > FLASH
    .bss : { *(.bss*) *(COMMON) } > RAM
    _estack = ORIGIN(RAM) + LENGTH(RAM);
}
LD
    if "$ARM_CC" -mcpu=cortex-m33 -mthumb -nostdlib -ffreestanding \
            -T "$WORK/arm.ld" "$WORK/arm_startup.S" "$WORK/arm_mpu.c" \
            -o "$WORK/arm_mpu.elf" > "$WORK/arm_build.log" 2>&1; then
        if timeout 5 "$ARM_QEMU" -M mps2-an505 -nographic \
                -semihosting-config enable=on,target=native \
                -kernel "$WORK/arm_mpu.elf" > "$WORK/arm_run.log" 2>&1 \
                && grep -q "ARM MPU OK" "$WORK/arm_run.log"; then
            ARM_STATUS="PASS"
        else
            echo "check_qemu_smoke: ARMv8-M MPU smoke failed" >&2
            tail -n 20 "$WORK/arm_run.log" >&2 || true
            exit 1
        fi
    else
        echo "check_qemu_smoke: ARM build failed" >&2
        tail -n 20 "$WORK/arm_build.log" >&2 || true
        exit 1
    fi
fi

RISCV_STATUS="SKIP (compiler missing)"
if [ -n "$RISCV_QEMU" ] && RISCV_CC="$(find_riscv_cc)"; then
    cat > "$WORK/rv32.S" <<'ASM'
.section .text.start, "ax", %progbits
.global _start
_start:
    la sp, _stack_top
    la t0, trap_handler
    csrw mtvec, t0
    la t0, trap_count
    sw zero, 0(t0)
    mv s0, sp
    li s1, 1000
loop:
    ecall
    addi s1, s1, -1
    bnez s1, loop
    bne sp, s0, fail
    la t0, trap_count
    lw t1, 0(t0)
    li t2, 1000
    bne t1, t2, fail
    la t0, pass_msg
    li t1, 0x10000000
1:  lbu t2, 0(t0)
    beqz t2, 2f
    sb t2, 0(t1)
    addi t0, t0, 1
    j 1b
2:  li t0, 0x100000
    li t1, 0x5555
    sw t1, 0(t0)
    j 2b
fail:
    la t0, fail_msg
    li t1, 0x10000000
1:  lbu t2, 0(t0)
    beqz t2, 2f
    sb t2, 0(t1)
    addi t0, t0, 1
    j 1b
2:  li t0, 0x100000
    li t1, 0x3333
    sw t1, 0(t0)
    j 2b
trap_handler:
    csrr t0, mepc
    addi t0, t0, 4
    csrw mepc, t0
    la t0, trap_count
    lw t1, 0(t0)
    addi t1, t1, 1
    sw t1, 0(t0)
    mret
.section .rodata, "a"
pass_msg: .asciz "RV32 IRQ SP OK\n"
fail_msg: .asciz "RV32 IRQ SP FAIL\n"
.section .bss, "aw", %nobits
.align 4
trap_count: .space 4
.space 4096
_stack_top:
ASM
    cat > "$WORK/rv32.ld" <<'LD'
MEMORY {
    RAM (rwx) : ORIGIN = 0x80000000, LENGTH = 16M
}
ENTRY(_start)
SECTIONS {
    .text : { *(.text.start) *(.text*) *(.rodata*) } > RAM
    .data : { *(.data*) } > RAM
    .bss : { *(.bss*) *(COMMON) } > RAM
}
LD
    if "$RISCV_CC" -march=rv32imac -mabi=ilp32 -nostdlib -ffreestanding \
            -T "$WORK/rv32.ld" "$WORK/rv32.S" \
            -o "$WORK/rv32.elf" > "$WORK/rv32_build.log" 2>&1; then
        if timeout 5 "$RISCV_QEMU" -M virt -bios none -nographic \
                -kernel "$WORK/rv32.elf" > "$WORK/rv32_run.log" 2>&1 \
                && grep -q "RV32 IRQ SP OK" "$WORK/rv32_run.log"; then
            RISCV_STATUS="PASS"
        else
            echo "check_qemu_smoke: RV32 trap smoke failed" >&2
            tail -n 20 "$WORK/rv32_run.log" >&2 || true
            exit 1
        fi
    else
        echo "check_qemu_smoke: RV32 build failed" >&2
        tail -n 20 "$WORK/rv32_build.log" >&2 || true
        exit 1
    fi
fi

echo "qemu smoke: arm=${ARM_STATUS} riscv32=${RISCV_STATUS}"
