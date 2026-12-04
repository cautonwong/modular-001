/* Profile S Partition B (field-upgradeable application).
 *
 * Linked at the fixed absolute address 0x0800C000 with no -fPIC/GOT. The
 * resident ABI table lives at the fixed absolute symbol below; calls are
 * direct absolute loads, so upgrading B never relinks or moves A.
 */
ENTRY(partition_b_entry)

MEMORY
{
  FLASH (rx)  : ORIGIN = 0x0800C000, LENGTH = 464K
  RAM   (rwx) : ORIGIN = 0x20004000, LENGTH = 48K
}

SECTIONS
{
  /* The resident table is an absolute address owned by Partition A. */
  nd_resident_abi_v1 = 0x0800B000;

  .text 0x0800C000 : {
    KEEP(*(.text*))
    *(.rodata*)
    . = ALIGN(4);
  } > FLASH

  .data : {
    *(.data*)
    . = ALIGN(4);
  } > RAM AT > FLASH

  .bss (NOLOAD) : {
    *(.bss*)
    *(COMMON)
    . = ALIGN(4);
  } > RAM

  ASSERT(ADDR(.text) == 0x0800C000, "Partition B must start at 0x0800C000")
}
