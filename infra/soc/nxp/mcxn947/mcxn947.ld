ENTRY(Reset_Handler)

MEMORY
{
  FLASH (rx)  : ORIGIN = 0x00000000, LENGTH = 512K
  RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 128K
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

  __RAM_segment_used_end__ = .;
  _vectors = vector_table;

  .smoke 0x2000FF00 (NOLOAD) : {
    KEEP(*(.smoke))
  } > RAM

  __RAM_start = ORIGIN(RAM);
  __RAM_end = ORIGIN(RAM) + LENGTH(RAM);
  _estack = ORIGIN(RAM) + LENGTH(RAM);

  ASSERT(_ebss <= 0x2000FF00, "smoke status overlaps .bss")
  ASSERT(_ebss + _Min_Stack_Size <= _estack, "RAM overflow including stack")

  /DISCARD/ : {
    *(.ARM.attributes)
  }
}
