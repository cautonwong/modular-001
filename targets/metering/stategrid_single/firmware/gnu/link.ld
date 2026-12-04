/* V85XXP link-check memory map, derived from V85XX_flash.icf. */
ENTRY(Reset_Handler)

/* W0-02 measured GNU link-check baseline. Non-rising ceilings: W1-04/W2-02
 * lower these, and no change may raise them.
 * TODO(W1-04/W2-02): drive ROM below 100 KiB and static RAM plus the
 * worst-case call-graph stack to <= 80% of RAM (26,214 B for 32 KiB). */
__w0_02_rom_budget = 212552;
__w0_02_ram_budget = 32764;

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
       "ROM budget exceeded: W0-02 baseline is 212552 B")
ASSERT(_ebss <= ORIGIN(RAM) + __w0_02_ram_budget,
       "RAM budget exceeded: W0-02 static baseline is 32764 B")
