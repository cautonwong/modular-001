/* Default single-image map for the Renergy RN8615 Core0 package. Product
 * targets use their own board linker scripts; this file exists so the SoC
 * package can be built and smoke-checked on its own. */
OUTPUT_ARCH(riscv)
ENTRY(_start)

__ROM_BASE = 0x00000000;
__ROM_SIZE = 0x00080000;
__RAM_BASE = 0x10000000;
__RAM_SIZE = 0x00014000;

MEMORY
{
  FLASH (rx)  : ORIGIN = __ROM_BASE, LENGTH = __ROM_SIZE
  RAM   (rwx) : ORIGIN = __RAM_BASE, LENGTH = __RAM_SIZE
}

__STACK_SIZE = 0x2000;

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

  _sp = ORIGIN(RAM) + LENGTH(RAM);

  ASSERT(__image_end + __STACK_SIZE <= _sp, "RAM overflow including stack")
  ASSERT(_data_lma + SIZEOF(.data) - ORIGIN(FLASH) <= 100K,
         "ROM exceeds the 100 KiB budget")

  /DISCARD/ : {
    *(.comment)
    *(.note.GNU-stack)
  }
}
