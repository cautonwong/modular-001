# RN8615 V2 dual-core reference product

One PCB, two independent images, no NPU. Core 0 is the communications and
policy core; Core 1 is the bare-metal sampling and over-current core. The two
images exchange fixed 64-byte POD messages through the AMP SPSC rings in
Core 1's non-cacheable SRAM and ring the MAILBOX full bit as the doorbell.

## Images

| Image | Runtime | Flash | RAM | Measured ROM |
| --- | --- | --- | --- | --- |
| `core0_baremetal` | bare metal | `0x00000000` | `0x10000000` | 6,780 B |
| `core0_freertos` | FreeRTOS 11.3.3 | `0x00000000` | `0x10000000` | 10,344 B |
| `core0_threadx` | ThreadX 6.4.3 | `0x00000000` | `0x10000000` | 10,568 B |
| `core1` | bare metal | `0x80000000` | `0x90000000` | 6,844 B |

Shared AMP blob: `0x9000F000` (2 KiB reserved, 1,344 B used), `NOLOAD` in both
linker scripts. Every image asserts a load span below 100 KiB and the measured
ceilings live in `tools/elf_budgets.toml`.

## Board layer

The board is the RN8615 V2 100-pin custom board (`rn8615-v2-100pin`). Pins and
nets follow `docs/board/schematics/` and the board profile in
`docs/board-verification-plan.md` section 2:

- Core 0 console UART0: PE01 (RX) / PE02 (TX), AF6, 115200 8N1.
- Core 1 console UART1: PE04 (RX) / PE05 (TX), AF7, 115200 8N1.
- cJTAG debug: PG14/JTCK, PG15/JTMS (package pins 1/2).
- EEPROM: PF03/SCL, PF04/SDA, 7-bit address 0x50 (software I2C; hardware I2C0
  is not wired on this board).
- SPI flash: CS PB11, SCK PD07, MISO PD08, MOSI PD09, AF3.
- Supply and hold-up: `BOARD_HOLDUP_MS` 20 ms. The LVDIN divider threshold is
  a board fact; this port only enables and polls the LVD block.
- Package pins without a traced GPIO mapping (buzzer P52, backlight BG P42,
  relay P41, detect P40/P43, keys, cover P04, pulse outputs, RS485) are listed
  as unresolved in `board/board.h` instead of being guessed.

The board profile states 96 KiB + 4 KiB SRAM while the vendor linker gives
each core an 80 KiB window. The SCU split is a boot ownership decision and is
recorded as an HIL item.

## Build

The images use the pinned `riscv64-unknown-elf` GNU toolchain and a
freestanding C shim (`freestanding/`) because that toolchain ships no libc.

```sh
FREERTOS_KERNEL_DIR=<freertos-checkout> \
THREADX_KERNEL_DIR=<threadx-6.4.3-checkout> \
  cmake -S <worktree-root>/targets/energy_control/rn8615_dualcore/build \
        -B <scratch>/rn8615 -G Ninja \
        -DCMAKE_TOOLCHAIN_FILE=<worktree-root>/cmake/toolchains/riscv64-unknown-elf.cmake
cmake --build <scratch>/rn8615
```

`ci.sh` discovers this target, reads `build/toolchain`, configures the RISC-V
toolchain and runs the acceptance entry under
`tests/acceptance/test_rn8615_port.py`.

## Flash and debug

The vendor path is the Hummingbird debugger on cJTAG with OpenOCD and a
RISC-V GDB:

```sh
# Core 0 image, flash address 0x00000000.
riscv64-unknown-elf-gdb core0_freertos.elf \
  -ex "target extended-remote <test-platform>:3333" \
  -ex "monitor reset halt" -ex "load" -ex "monitor reset run"

# Core 1 image, flash address 0x80000000.
riscv64-unknown-elf-gdb core1.elf \
  -ex "target extended-remote <test-platform>:3334" \
  -ex "monitor reset halt" -ex "load" -ex "monitor reset run"
```

Core 0 releases Core 1 through `SYS_PSW1=0x82`, `CORE1_CKE=0` and
`RST_STOP_CTRL=0`; `nd_rn8615_core1_release` checks that `RST_CTRL` left the
`0x82F3` hold encoding before reporting success. The sequence follows
`docs/evidence/20261124/board-recheck-*` and `skills/rn8xxx-dual-core-release`.

## ThreadX

`core0_threadx` links the real ThreadX 6.4.3 kernel through the upstream
`ports/risc-v64/gnu` port, which is xlen-aware and builds for RV32. The port
leaves the machine trap entry, system stack anchor and timer source to the
platform, so `core0/threadx_trap.S` supplies `_tx_initialize_low_level`, the
trap frame and mtvec, and `core0/threadx_port.c` programs the SysTimer compare
and ECLIC ID7 in direct (non-vector) mode. `core0/entry_threadx.c` creates the
app thread from caller-owned static storage; it is target-local because the
shared `infra/rtos/threadx` component also carries the ThreadX Modules glue
(`module_loader.c`), and 6.4.3 has no Modules port for RV32 GNU.
`core0/tx_user.h` keeps timer processing in the ISR and compiles out optional
tables.

The kernel source stays outside the repository: point `THREADX_KERNEL_DIR` at
a 6.4.3 checkout. Measured image: 10,568 B ROM, 1,964 B RAM+stack, with the
app task stack charged 256 B + 128 B trap frame against the 1,200 B
`s_app_task` storage. No HIL or Renode run exists for this image yet, so task
execution and tick timing remain pending evidence.

## Known gaps

- No HIL: console baud, LVD threshold, mailbox IRQ wake, SRAM split and relay
  polarity are board items. The deterministic sample ramp is a bench seam.
- No Renode model exists for the Nuclei N200/N300 cores in this tree.
- The FreeRTOS ISR stack is the main stack top
  (`__freertos_irq_stack_top = _sp`); the 8 KiB stack assert covers it.
- The FreeRTOS port writes MTIMECMP as two 32-bit stores; a tick that
  observes a half-written compare value is an HIL item.
- The stack gate roots at `main` because the vector section is `.vtable`, not
  `.isr_vector`; each ELF budget adds a 256 B trap/IRQ allowance. The ThreadX
  budget separately charges `app_task` 256 B + 128 B trap frame against
  `s_app_task`.
- The ThreadX tick advances the SysTimer compare by 327 ticks at 32,768 Hz
  (about 9.98 ms, not exactly 10 ms); the drift is an HIL measurement item.
- `tools/check_elf_budgets.py` detects indirect calls with ARM `blx` patterns;
  RISC-V `jalr` call sites are not counted in `unresolved_indirect_calls`. The
  stack frames themselves come from `.su`/`.ci`, not from that heuristic.
