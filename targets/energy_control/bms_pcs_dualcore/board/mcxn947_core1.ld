/* W3-02 Core 1 image: bare-metal protection/sampling.
 * Assumption recorded in board.h: Core 1 flash at 0x00080000, private RAM at
 * 0x20020000, shared IPC SRAM at 0x20040000. Not HIL-verified. */
ENTRY(Reset_Handler)

MEMORY
{
  FLASH  (rx)  : ORIGIN = 0x00080000, LENGTH = 512K
  RAM    (rwx) : ORIGIN = 0x20020000, LENGTH = 128K
  SHARED (rw)  : ORIGIN = 0x20040000, LENGTH = 4K
}

_Min_Stack_Size = 0x2000;

SECTIONS
{
  .isr_vector : {
    KEEP(*(.isr_vector))
  } > FLASH

  .text : {
    *(.text.startup)
    *(.text*)
    *(.rodata*)
    . = ALIGN(4);
  } > FLASH

  .ARM.exidx : {
    *(.ARM.exidx*)
  } > FLASH

  _sidata = LOADADDR(.data);

  .data : {
    _sdata = .;
    *(.data*)
    . = ALIGN(4);
    _edata = .;
  } > RAM AT > FLASH

  .bss : {
    _sbss = .;
    *(.bss*)
    *(COMMON)
    . = ALIGN(4);
    _ebss = .;
  } > RAM

  .shared_ipc_sram (NOLOAD) : {
    KEEP(*(.shared_ipc_sram))
  } > SHARED

  _estack = ORIGIN(RAM) + LENGTH(RAM);

  ASSERT(_ebss + _Min_Stack_Size <= _estack, "Core 1 RAM overflow including stack")
  ASSERT(ADDR(.shared_ipc_sram) >= ORIGIN(SHARED)
         && ADDR(.shared_ipc_sram) + SIZEOF(.shared_ipc_sram)
            <= ORIGIN(SHARED) + LENGTH(SHARED),
         "Core 1 shared IPC SRAM overflow")

  /DISCARD/ : {
    *(.ARM.attributes)
  }
}
