# rnc406_ref — dual-core RNC406 reference product

Design-level port of the RNC406 power-system AI MCU (manual Rev1.1) onto the
hfp-3.0 monorepo planes. One PCB directory, four images:

| Image | Core | Runtime | Role | Linker |
| --- | --- | --- | --- | --- |
| `core0_baremetal.elf` | Core0 (RV32I) | bare metal | IPC shell + watchdog kick | `board/rnc406_core0.ld` |
| `core0_freertos.elf` | Core0 | FreeRTOS 11.3.3 RISC-V | same app core, static task model | `board/rnc406_core0.ld` |
| `core0_threadx.elf` | Core0 | ThreadX 6.4.3 | same app core, ThreadX tick model | `board/rnc406_core0.ld` |
| `core1_baremetal.elf` | Core1 (RV32I) | bare metal | deterministic protection loop, no RTOS/AI/NPU | `board/rnc406_core1.ld` |

## Board draft (`rnc406-ref-v0-lqfp64`)

No physical board, no vendor EVB and no RNC406 Renode model exist in this
environment. The board is a design draft derived from the manual; the profile
is keyed by `BOARD_KEY` so a vendor EVB can replace `targets/edge_ai/rnc406_ref/board`
without touching the SoC package or the app core.

- Package LQFP64, 10×10 mm; A104/D104 pinout identical. VCC 2.2–3.6 V.
- UART0 console on pins 55/56 = **PF09 (TX) / PF10 (RX)** (manual 1.5.3),
  both at **AF05** (manual 27.7 AF table). This board leaves the console
  unprogrammed because no serial harness exists; the pins and AF are pinned
  by the acceptance tests.
- Debug: 4-wire JTAG on PB12 (JTDO), PB13 (JTDI), PB14 (JTMS), PB15 (JTCK);
  `GPIO_DBG` reset state enables it. ISP strap PB11 (input, pull-up).
- Reset: RSTN pin 21 with the manual's external cap; no GPIO action.
- Clock: 16 MHz HOSC crystal on the draft BOM. The SoC package deliberately
  runs RCH for `RUN_HF` and RCL for `RUN_LP`/`BATTERY`; HOSC/PLL programming
  is a board clock-tree decision and remains a documented gap. The machine
  timer uses the mtimectl.CLKSRC reset default (0 = RCL 32 kHz, 1 = system
  clock; manual 5.1.2.4), so `BOARD_MTIMER_HZ` is 32768.
- IPC: one 4 KiB shared-SRAM bank at physical offset `0x000FF000`
  (Core0 non-cacheable alias `0x100FF000`, Core1 non-cacheable alias
  `0x900FF000`). Core0 owns SRAM
  `0x0..0x7FFFF`, Core1 `0x80000..0xFBFFF`.
- NPU boundary: clock gate `SYSCTL0.MOD4_CKE.NPU_CKE`, reset
  `MOD4_RST.NPU_RST_REQ`, raw NACC window. NACC control/status bit encodings
  are delegated to the vendor library and are not invented (G-RNC-016).
- Memory partition and the dual-core FLASH split are board assumptions; the
  FLASH allocation and SCU SRAM MPC registers have no manual definition
  (G-RNC-003, G-RNC-052). `BOARD_HOLDUP_MS` is a 10 ms draft.

## Build

```sh
export RISCV_TOOLCHAIN_DIR=<riscv64-unknown-elf-gnu-root>   # bin/ holds the prefixed tools
export THREADX_KERNEL_DIR=<threadx-6.4.3-checkout>
cmake -S targets/edge_ai/rnc406_ref/build -B <scratch>/rnc406 -G Ninja \
      -DCMAKE_TOOLCHAIN_FILE=<worktree-root>/cmake/toolchains/riscv64-unknown-elf.cmake \
      -DFREERTOS_KERNEL_DIR=<worktree-root>/infra/third_party/freertos/FreeRTOS-KernelV11.3.3 \
      -DTHREADX_KERNEL_DIR=<threadx-6.4.3-checkout>
cmake --build <scratch>/rnc406
PATH=<riscv64-unknown-elf-gnu-root>/bin:$PATH \
  python3 tools/check_elf_budgets.py --build-root <scratch> \
  --only rnc406_ref_core0_baremetal --only rnc406_ref_core0_freertos \
  --only rnc406_ref_core0_threadx --only rnc406_ref_core1_baremetal
```

The target CMakeLists requires both kernels and fails closed when either path
is missing; it does not stub or skip a runtime. Flash/debug wiring (OpenOCD +
RISC-V JTAG) is not available in this environment, so no flash command is
claimed.

## Measured budgets (tools/elf_budgets.toml)

| Image | ROM load span | RAM region | RAM+stack measured |
| --- | ---: | ---: | ---: |
| core0_baremetal | 7,928 B | 512 KiB | 1,480 B |
| core0_freertos | 11,264 B | 512 KiB | 5,456 B |
| core0_threadx | 12,088 B | 512 KiB | 4,008 B |
| core1_baremetal | 2,120 B | 496 KiB | 264 B |

Every linker script asserts the 100 KiB load span; all four are far below it.
`rom_tolerance = 0`: a ceiling rise needs a new measurement and review.

## Acceptance matrix

`tests/acceptance/test_rnc406_contract.py` is the target's acceptance entry
(`ci_matrix` runs it after the target build):

| Case | Observable | Status |
| --- | --- | --- |
| `rnc406.dual-core-contract` | board key, shared-IPC aliases vs both linkers, disjoint flash/RAM windows, pointer-free 64 B message, no cross-core private include | pass |
| `rnc406.soc-register-facts` | derived windows, PMU release sequence, RCH/RCL-only clock profiles, direct-mode trap/ECLIC dispatch, NPU boundary without guessed bits | pass |
| `rnc406.runtime-matrix` | three runtimes in `product.toml`, three core0 entries, external kernels, measured ELF entries under 100 KiB | pass |
| `rnc406.linked-images` | four ELFs expose `xTaskCreateStatic`/`vTaskStartScheduler`, `_tx_thread_schedule`/`tx_application_define`, `nd_rnc406_trap_entry`; map shows the `.shared_ipc_sram` blob | pass |
| `rnc406.board-facts` | UART0 PF09/PF10 at AF05, `BOARD_MTIMER_HZ` 32768 with the mtimectl.CLKSRC RCL default | pass |

## Gaps, resolved facts and evidence boundary

- **No RNC406 silicon, EVB, HIL or Renode model.** Every physical behaviour
  (PLL/HOSC lock, PMU sequencing, UART baud, NPU inference, WDT timing,
  LVD threshold, shared-SRAM cross-core access) is **pending HIL**. Renode
  gates report SKIP with this reason; nothing here is marked Verified.
- G-RNC-003: FLASH controller/`FLASH_ALLOCATE1` has no register definition;
  the linker split is a board assumption.
- G-RNC-007: PMP minimum granularity is inconsistent; only a machine-mode
  NAPOT region is programmed.
- G-RNC-016: NPU NACC bit encodings are vendor-library territory; only the
  clock/reset/raw window is implemented.
- G-RNC-047 is resolved: the manual (ch27) defines 100 GPIOs in seven
  16-bit ports, PA..PG. G-RNC-049 is narrowed: UART0 TX/RX are PF09/PF10 at
  AF05 (27.7); pin muxes beyond the pins this board uses are not
  cross-checked. G-RNC-050 is resolved by mtimectl.CLKSRC (5.1.2.4).
- G-RNC-052: SCU SRAM/MPC allocation is not defined in the extraction; the
  Core0/Core1 SRAM partition and cross-core visibility are board assumptions.
- The ThreadX RISC-V port used here is the upstream 6.4.3 `ports/risc-v64/gnu`
  context code (the port header selects the 32-bit register store/load path);
  the chip-specific low-level glue lives in `core0/threadx_trap.S` and
  `core0/threadx_port.c`. It is compile/link verified only, not executed.
