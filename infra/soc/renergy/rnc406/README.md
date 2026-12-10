# RNC406 SoC package

Register-level primitives for the dual RV32I N320 RNC406 power-system AI MCU
(manual Rev1.1). The package is compile/link verified by
the `targets/edge_ai/rnc406_ref` images; no RNC406 silicon, Renode model or
HIL rig exists in this environment, so every physical behaviour stays
**pending HIL**.

Derived windows (manual ch06, remap=0):

| Region | Core0 | Core1 |
| --- | --- | --- |
| Boot ROM | `0x0000_0000` (128 KiB) | shared |
| Code flash | `0x0020_0000` | `0x8000_0000` |
| SRAM (cacheable) | `0x1800_0000` | `0x9800_0000` |
| SRAM (non-cacheable) | `0x1000_0000` | `0x9000_0000` |
| LP SRAM / AON | `0x1F00_0000` / `0x1F00_C000` | - |
| NPU window | `0x3003_0000` | `0xB003_0000` |

Primitives: reset/trap entry, clock source and divider selection, PMU
Core1/MEM/LPRAM power commands, machine-mode PMP, LPTIMER, TC0/TC1, WDT0,
CMP_LVD, UART0..7, GPIOA..G, GIC inter-core doorbells, ECLIC pending
dispatch and the NPU clock/reset/raw window.

Known gaps (do not invent values):

- `G-RNC-003`: the FLASH controller (`FLASH_ALLOCATE1`) has no register
  definition in the extracted manual. The product linker split is a board
  assumption; dual-core flash allocation cannot be programmed here.
- `G-RNC-016`: the NPU NACC control/status bit encodings are delegated to a
  vendor library that is not in the workspace. This package exposes only the
  clock, reset and register window; it does not guess the start/done bits.
- `G-RNC-007`: PMP minimum granularity is inconsistent in the manual. The
  package programs one NAPOT region for machine mode and makes no U-mode
  claim.
- `G-RNC-047` is resolved: the manual (ch27) defines 100 GPIOs in seven
  16-bit ports, PA..PG. `G-RNC-049` is narrowed: the UART0 mux is PF09/PF10
  at AF05 (27.7); board pin choices beyond that stay in the product board.
  `G-RNC-050` is resolved: mtimectl.CLKSRC (5.1.2.4) selects RCL 32 kHz
  (0, reset default) or the system clock (1).
- HOSC/PLL programming is a board clock-tree decision and is not started
  here; profiles select RCH or RCL only.
