/* V85XXP link-check memory map, derived from V85XX_flash.icf. */
ENTRY(Reset_Handler)

/* W0-02 measured GNU link-check baseline. Non-rising ceilings: W1-04/W2-02
 * lower these, and no change may raise them.
 * W2-02 measured ROM 191,736 B and static RAM 31,906 B after the
 * single-precision metrology and iterative A-XDR length walk. The 102,400 B
 * ENDSTATE target remains escalated: the non-protocol feature floor alone is
 * above it. The ENDSTATE RAM+stack target (26,214 B) stays with the same
 * escalation because the 698 per-link engine arena is 19,236 B. */
__w0_02_rom_budget = 191736;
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

ASSERT(_sidata + SIZEOF(.data) <= __w0_02_rom_budget,
       "ROM budget exceeded: W2-02 measured ceiling is 191736 B")
ASSERT(_ebss <= ORIGIN(RAM) + __w0_02_ram_budget,
       "RAM budget exceeded: W2-02 measured static ceiling is 31906 B")
