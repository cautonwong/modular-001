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
 * the ceiling. The ROM ceiling is 191,599 B + 128 B = 191,727 B, still
 * strictly below the W4-01 191,728 B ceiling. POLISH-3's 698/645 safety
 * fixes and the interrogate follow-ups measure 191,630 B (main measured
 * 191,202 B); the ceiling holds the red line with 97 B of LTO-hash headroom
 * until the W5-01 tightening owns the reduction.
 * The 102,400 B ENDSTATE ROM target remains escalated. ADR-0008 records the
 * RAM closure and approves the 128 B LTO toolchain tolerance. */
__w0_02_rom_budget = 191599;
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
       "ROM budget exceeded: 191599 B ceiling + 128 B LTO tolerance (191727 B)")
ASSERT(_ebss <= ORIGIN(RAM) + __w0_02_static_ram_budget,
       "static RAM budget exceeded: measured ceiling is 24276 B")
