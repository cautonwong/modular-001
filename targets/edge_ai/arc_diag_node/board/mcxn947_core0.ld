/* W3-03 Core 0 image: comms/edge-AI on FreeRTOS.
 * Memory-map assumption recorded in board.h; not HIL-verified.
 * W4-05 reserves the upper flash and RAM spans for the Profile M module
 * slots. ND_MOD_SLOT_FLASH_BASE and ND_MOD_SLOT_RAM_BASE are defined from
 * product.toml [modules] via --defsym; the resident image and its stack must
 * stay below the slot spans so a module can never overlap resident state. */
ENTRY(Reset_Handler)

MEMORY
{
  FLASH  (rx)  : ORIGIN = 0x00000000, LENGTH = 512K
  RAM    (rwx) : ORIGIN = 0x20000000, LENGTH = 128K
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

  _text_end = .;

  _sidata = LOADADDR(.data);

  .data : {
    _sdata = .;
    *(.data*)
    . = ALIGN(4);
    _edata = .;
  } > RAM AT > FLASH

  _data_load_end = LOADADDR(.data) + SIZEOF(.data);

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

  _estack = ND_MOD_SLOT_RAM_BASE;

  ASSERT(_text_end <= ND_MOD_SLOT_FLASH_BASE,
         "Core 0 resident code overruns the module flash slots")
  ASSERT(_data_load_end <= ND_MOD_SLOT_FLASH_BASE,
         "Core 0 .data load image overruns the module flash slots")
  ASSERT(_ebss + _Min_Stack_Size <= _estack,
         "Core 0 resident RAM or stack overruns the module RAM slots")
  ASSERT(ADDR(.shared_ipc_sram) >= ORIGIN(SHARED)
         && ADDR(.shared_ipc_sram) + SIZEOF(.shared_ipc_sram)
            <= ORIGIN(SHARED) + LENGTH(SHARED),
         "Core 0 shared IPC SRAM overflow")

  /DISCARD/ : {
    *(.ARM.attributes)
  }
}
