/* V85XXP link-check memory map, derived from V85XX_flash.icf. */
ENTRY(Reset_Handler)

/* W0-02 measured GNU link-check baseline. Non-rising ceilings: W1-04/W2-02/
 * W4-01 lower these, and no change may raise them.
 * W4-01 retired the app legacy directories and the adapter/view wrappers and
 * measured ROM 191,436 B, static RAM 31,892 B on the link check. The ceiling
 * tightens to 191,500 B; the 102,400 B ENDSTATE target remains escalated: the
 * non-protocol feature floor alone is above it. The ENDSTATE RAM+stack target
 * (26,214 B) stays with the same escalation because the 698 per-link engine
 * arena is 19,236 B.
 * ADR-0008 keeps the budget non-rising at 191,500 B plus the approved 128 B
 * LTO toolchain tolerance that tools/elf_budgets.toml already applies. */
__w0_02_rom_budget = 191500;
__w0_02_rom_tolerance = 128;
__w0_02_ram_budget = 31906;

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x00000000, LENGTH = 256K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 32K
}

_estack = ORIGIN(RAM) + LENGTH(RAM);
CSTACK$$Base = ORIGIN(RAM);
CSTACK$$Limit = _estack;

SECTIONS
{
    .vectors : {
        KEEP(*(.vectors))
    } > FLASH

    .text : {
        *(.text*)
        *(.rodata*)
    } > FLASH

    .data : {
        _sdata = .;
        *(.data*)
        _edata = .;
    } > RAM AT> FLASH
    _sidata = LOADADDR(.data);

    .bss : {
        _sbss = .;
        *(.bss*)
        *(COMMON)
        _ebss = .;
    } > RAM
}

ASSERT(_sidata + SIZEOF(.data) <=
           __w0_02_rom_budget + __w0_02_rom_tolerance,
       "ROM budget exceeded: 191500 B ceiling plus 128 B LTO tolerance")
ASSERT(_ebss <= ORIGIN(RAM) + __w0_02_ram_budget,
       "RAM budget exceeded: W2-02 measured static ceiling is 31906 B")
