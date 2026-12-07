/* Profile S Partition A (resident legal-metrology core).
 *
 * Pinned at the MCU flash base. The resident ABI table is placed at a fixed
 * absolute address shared with Partition B, so no PIC/GOT is needed on either
 * side. On MPU-less Cortex-M0 this is a build-time link contract plus Ed25519
 * image integrity; it is NOT runtime hardware fault trapping.
 *
 * Template values match the W3-03b reference build (Cortex-M0, 48 KiB A,
 * 0x0800B000 table, 0x0800C000 first B byte). Copy per product and adjust.
 */
ENTRY(partition_a_reset)

MEMORY
{
  FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 48K
  RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 16K
}

SECTIONS
{
  .text 0x08000000 : {
    KEEP(*(.text*))
    *(.rodata*)
    . = ALIGN(4);
  } > FLASH

  .resident_abi_table 0x0800B000 : {
    KEEP(*(.resident_abi_table))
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

  ASSERT(ADDR(.text) == 0x08000000, "Partition A must start at the flash base")
  ASSERT(ADDR(.text) + SIZEOF(.text) <= 0x0800B000,
         "Partition A code must not overlap .resident_abi_table")
  ASSERT(ADDR(.resident_abi_table) == 0x0800B000,
         "resident ABI table must stay at 0x0800B000")
  ASSERT(SIZEOF(.resident_abi_table) <= 0x1000,
         "resident ABI table must fit before Partition B at 0x0800C000")
}
