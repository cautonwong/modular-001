/* V85XXP link-check memory map, derived from V85XX_flash.icf. */
ENTRY(Reset_Handler)

/* W0-02 measured GNU link-check baseline. W1-04/W2-02/W4-01/W4-02 lower
 * these ceilings against the original W0-02 numbers, and no change may raise
 * them above the original 191,736 B.
 * W4-02 replaced the three duplicated 698 engine arenas with three compact
 * per-link slots plus one owner-serialized shared APDU work area, now held by
 * the explicit nd698_lease_t FSM. The link check measures ROM 191,096 B and
 * static RAM 24,276 B; with the 1,628 B worst-case call-graph stack the image
 * is at 25,904 B = 79.1% of RAM, so the ENDSTATE RAM+stack bound (26,214 B) is
 * the ceiling. The ROM ceiling is 191,782 B + 128 B = 191,910 B under the
 * POLISH-4 temporary waiver recorded in ADR-0008 (dated 2026-12-09): the
 * B-05..B-12 correctness fixes measure 191,782 B. The waiver expires at
 * POLISH-5, whose W5-01 unit must retire it and return ROM strictly below
 * 191,096 B while closing RAM+stack <= 26,214 B. POLISH-3 measured 191,632 B
 * and main 191,202 B.
 * The 102,400 B ENDSTATE ROM target remains escalated. ADR-0008 records the
 * RAM closure and approves the 128 B LTO toolchain tolerance. */
__w0_02_rom_budget = 191782;
__w0_02_rom_tolerance = 128;
/* Static RAM only: the 26,214 B ENDSTATE bound covers static RAM plus the
 * worst-case call-graph stack, which the linker cannot know. The measured
 * static ceiling is 24,276 B; tools/check_elf_budgets.py owns RAM+stack. */
__w0_02_static_ram_budget = 24276;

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
       "ROM budget exceeded: 191782 B ceiling + 128 B LTO tolerance (191910 B)")
ASSERT(_ebss <= ORIGIN(RAM) + __w0_02_static_ram_budget,
       "static RAM budget exceeded: measured ceiling is 24276 B")
