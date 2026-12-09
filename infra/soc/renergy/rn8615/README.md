# Renergy RN8615 SoC package

Minimal register-level package for the RN831x/RN861x dual-core MCU: Core 0 is
a Nuclei N200 (secure core, flash `0x00000000`, private RAM `0x10000000`) and
Core 1 is a Nuclei N300 (application core, flash `0x80000000`, non-cacheable
RAM `0x90000000`). The family has no NPU. The package compiles with
`riscv64-unknown-elf-gcc -march=rv32imac -mabi=ilp32 -mcmodel=medany`.

## Sources

- Manual chapters: 3 (bus and memory map), 4 (SYSTEM clock/status), 5 (ECLIC,
  SysTimer, PMP), 8 (MAILBOX), 14 (M2M), 16 (WDT), 18 (UART), 27 (GPIO).
- Vendor headers in `sdk/SoC/rn831x_rn861x_dualcore_mcu/Common/Include`:
  `rn831x_rn861x_mcu_{system_core0,system_core1,uart0_5,gpio,wdt,m2m,lvdcmp,
  scu,mailbox}.h` and the `ll/` driver headers.
- Vendor GCC startup and board scripts: `startup_rn831x_rn861x.S`,
  `rn8615_gcc_flash_core{0,1}.ld`, `rn8615_debug.c` (UART pin mux).

The package does not include vendor files and has no mutable global state.

## API and ownership

`soc.h` exposes the primitives a board or target may call: system/clock init
and profiles, clock gates, PMP setup, ECLIC registration, SysTimer, WDT, LVD,
M2M SRAM copy, GPIO, UART0-7, Core1 release/hold, and the MAILBOX doorbell.

- **Compile per core.** Define `ND_RN8615_CORE1` for the application core; it
  selects the `0xA0xxxxxx` peripheral aliases and the Core1 MAILBOX window.
- **Vector mode.** `startup.S` builds the 147-entry `.vtable` and points
  `mtvt` at it with `mtvec` in CLIC mode. `nd_rn8615_irq_enable` sets a source
  to vector mode; a target may override the weak ISR symbols
  (`nd_rn8615_uart0_isr`, ...). A FreeRTOS port instead installs its own
  direct-mode trap entry and re-programs ID7 as a non-vector source.
- **No mutable module state.** The SysTimer ISR advances the compare by the
  build-time `ND_RN8615_SYSTIMER_TICK`; a product that needs a different period
  compiles a different value or owns the compare register.
- **M2M is an SRAM-offset engine.** `nd_rn8615_dma_copy` accepts only buffers
  inside the local 160 KiB SRAM window; the register holds an 18-bit offset.
- **MAILBOX is a doorbell only.** Payload travels in the AMP shared-SRAM
  rings; the package sets/clears the OUT_FULL / IN_FULL bits and re-asserts
  LINK on Core1 writes. IRQ wake routing through GIC is not implemented.
- **PMP** programs four TOR regions (flash RX, SRAM RW, peripherals RW,
  core-local RW) without locking; locking is a product/HIL decision.

## Linker

`rn8615.ld` is a single-image template for Core 0: `.vtable` at the flash base,
RX text, `.data` LMA in flash, `.bss` in RAM, stack at the RAM top, and two
asserts (RAM + 8 KiB stack fits; the flash load span is at most 100 KiB).
Dual-core products use their own board linker scripts with a `NOLOAD` shared
IPC section.
