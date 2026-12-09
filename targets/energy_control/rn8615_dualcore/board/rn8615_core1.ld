/* RN8615 V2 core 1 image: hard-real-time sampling core, flash at
 * 0x80000000 and non-cacheable SRAM at 0x90000000. The shared AMP IPC blob
 * sits at 0x9000F000; the image and its stack must stay clear of it. */
OUTPUT_ARCH(riscv)
ENTRY(_start)

MEMORY
{
  FLASH  (rx)  : ORIGIN = 0x80000000, LENGTH = 512K
  RAM    (rwx) : ORIGIN = 0x90000000, LENGTH = 80K
  SHARED (rw)  : ORIGIN = 0x9000F000, LENGTH = 2K
}

_Min_Stack_Size = 0x2000;

SECTIONS
{
  .vtable : {
    KEEP(*(SORT_NONE(.vtable)))
  } > FLASH

  .text : {
    *(.text.init)
    *(.text .text.*)
    *(.rodata .rodata.*)
    *(.srodata .srodata.*)
    . = ALIGN(4);
  } > FLASH

  _data_lma = LOADADDR(.data);
  _data = ADDR(.data);
  .data : ALIGN(8) {
    *(.data .data.*)
    *(.sdata .sdata.*)
    . = ALIGN(8);
  } > RAM AT > FLASH
  _edata = .;
  __global_pointer$ = _data + 0x800;

  __bss_start = .;
  .bss (NOLOAD) : ALIGN(8) {
    *(.sbss .sbss.*)
    *(.bss .bss.*)
    *(COMMON)
    . = ALIGN(4);
  } > RAM
  _end = .;
  __image_end = .;

  .shared_ipc_sram (NOLOAD) : {
    KEEP(*(.shared_ipc_sram))
  } > SHARED

  _sp = ORIGIN(RAM) + LENGTH(RAM);

  ASSERT(__image_end <= ORIGIN(SHARED), "Core 1 image overlaps shared IPC")
  ASSERT(ORIGIN(SHARED) + LENGTH(SHARED) <= _sp - _Min_Stack_Size,
         "Core 1 shared IPC overlaps the stack")
  ASSERT(__image_end + _Min_Stack_Size <= _sp, "Core 1 RAM overflow including stack")
  ASSERT(ADDR(.shared_ipc_sram) >= ORIGIN(SHARED)
         && ADDR(.shared_ipc_sram) + SIZEOF(.shared_ipc_sram)
            <= ORIGIN(SHARED) + LENGTH(SHARED),
         "Core 1 shared IPC SRAM overflow")
  ASSERT(_data_lma + SIZEOF(.data) - ORIGIN(FLASH) <= 100K,
         "Core 1 ROM exceeds the 100 KiB budget")

  /DISCARD/ : {
    *(.comment)
    *(.note.GNU-stack)
  }
}
