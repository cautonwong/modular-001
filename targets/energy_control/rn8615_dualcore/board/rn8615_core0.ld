/* RN8615 V2 core 0 image: comms/policy core, flash at 0x00000000 and private
 * SRAM at 0x10000000 (vendor rn8615_gcc_flash_core0.ld). Shared AMP IPC SRAM
 * is Core1's non-cacheable bank at 0x9000F000 and is NOLOAD in both images. */
OUTPUT_ARCH(riscv)
ENTRY(_start)

MEMORY
{
  FLASH  (rx)  : ORIGIN = 0x00000000, LENGTH = 512K
  RAM    (rwx) : ORIGIN = 0x10000000, LENGTH = 80K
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
  __freertos_irq_stack_top = _sp;

  ASSERT(__image_end + _Min_Stack_Size <= _sp, "Core 0 RAM overflow including stack")
  ASSERT(ADDR(.shared_ipc_sram) >= ORIGIN(SHARED)
         && ADDR(.shared_ipc_sram) + SIZEOF(.shared_ipc_sram)
            <= ORIGIN(SHARED) + LENGTH(SHARED),
         "Core 0 shared IPC SRAM overflow")
  ASSERT(_data_lma + SIZEOF(.data) - ORIGIN(FLASH) <= 100K,
         "Core 0 ROM exceeds the 100 KiB budget")

  /DISCARD/ : {
    *(.comment)
    *(.note.GNU-stack)
  }
}
