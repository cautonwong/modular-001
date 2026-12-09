/* RNC406 reference board, Core0 image.
 * Flash window is the Core0 remap=0 view; the FLASH controller allocation
 * (FLASH_ALLOCATE1) has no register definition in the extracted manual
 * (G-RNC-003), so this 100 KiB window is a board/linker assumption. */
ENTRY(_start)

MEMORY
{
    FLASH  (rx)  : ORIGIN = 0x00200000, LENGTH = 100K
    RAM    (rwx) : ORIGIN = 0x18000000, LENGTH = 0x00080000
    SHARED (rw)  : ORIGIN = 0x180FF000, LENGTH = 0x00001000
}

SECTIONS
{
    .text : {
        KEEP(*(.text.startup))
        KEEP(*(.text.startup.*))
        *(.text*)
        *(.rodata*)
        *(.srodata*)
        . = ALIGN(4);
    } > FLASH

    .data : ALIGN(4) {
        _sdata = .;
        *(.data*)
        *(.sdata*)
        . = ALIGN(4);
        _edata = .;
    } > RAM AT > FLASH
    _sidata = LOADADDR(.data);

    .bss (NOLOAD) : ALIGN(4) {
        _sbss = .;
        *(.bss*)
        *(.sbss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM

    .shared_ipc_sram (NOLOAD) : ALIGN(64) {
        s_shared_ipc = .;
        . += 0x540;
    } > SHARED

    _estack = ORIGIN(RAM) + LENGTH(RAM);
    _Min_Stack_Size = 0x2000;
    PROVIDE(__global_pointer$ = ORIGIN(RAM) + 0x800);

    ASSERT((LOADADDR(.data) + SIZEOF(.data)) - ORIGIN(FLASH) < 100K,
           "RNC406 Core0 ROM must stay below 100 KiB")
    ASSERT(_ebss + _Min_Stack_Size <= _estack,
           "RNC406 Core0 RAM overflows into the stack reserve")
    ASSERT(_sbss >= ORIGIN(RAM) && _ebss <= _estack,
           "RNC406 Core0 .bss must fit the RAM region")
}
