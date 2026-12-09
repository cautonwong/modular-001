# arc_diag_node — dual-core NPU edge-AI reference target (W3-03)

One PCB directory, two independent images:

| Image | Core | Runtime | Role | Linker script |
| --- | --- | --- | --- | --- |
| `core0.elf` | Cortex-M33 Core 0 | FreeRTOS (W3-01 entry) | comms, async NPU inference shell, power policy | `board/mcxn947_core0.ld` |
| `core1.elf` | Cortex-M33 Core 1 | bare metal | deterministic protection/sampling, isolated from AI jitter | `board/mcxn947_core1.ld` |

## Hardware assumption

The `infra/soc/nxp/mcxn947` package is register-level and has no attached
board. This target assumes a dual Cortex-M33 MCXN947 and maps:

- Core 0 flash `0x00000000`, private RAM `0x20000000..0x2001FFFF`;
- Core 1 flash `0x00080000`, private RAM `0x20020000..0x2003FFFF`;
- shared IPC SRAM `0x20040000..0x20040FFF`, non-cacheable, `.shared_ipc_sram`.

The NPU is the `infra/drivers/npu/virtual_npu` software model with an
Ethos-U-shaped submit/completion/power-gate surface. It runs on the host and
in Renode; no silicon NPU driver exists in this tree. **No HIL, no real NPU
silicon latency and no ARM instruction-level execution is claimed.**

## AI path and fail-safe

- `components/ai/runner` is a non-blocking state machine
  `AI_IDLE -> AI_PREPROCESS -> AI_DMA_SUBMIT -> AI_WAIT_NPU_IRQ ->
  AI_POSTPROCESS -> AI_DONE / AI_FAULT`. It holds `ND_ACTIVE_NPU` only during
  inference; completion or fault gates the NPU off before releasing the vote.
- `core0/wiring_ai.c` owns `s_npu_tensor_arena[128]` in `.bss`, 16-byte
  aligned, and the signed model is `models/arc_diag_v1.aim` (224 bytes,
  embedded by `core0/model_asset.c`). No heap allocation exists on the path.
- The model is an `OTA1` signed header plus an `AIM1` model header (input
  `[1,64]` INT8, output `[4]` INT8, arena 68 B). Load verifies Ed25519 over the
  48-byte prefix, the payload SHA-256, the anti-rollback counter and the
  tensor Schema hash.
- The Ed25519 port bound in this image is the real RFC 8032 verifier in
  `components/security/ed25519` (fail closed on any mismatch). The committed
  model signature is a real Ed25519 signature over the 48-byte prefix under a
  committed test key derived from SHA-256("hfp-w4-04 arc_diag test key"); the
  production bootloader provisions its own key pair. `test_ed25519` pins the
  official RFC 8032 section 7.1 vectors and the one-bit tamper negatives.
- NPU timeout, signature/schema mismatch, arena overflow and low confidence
  all report `valid = 0` through `nd_ai_diag_result_t`; the domain log is
  advisory and never bypasses deterministic protection.
- On `EVT_BROWNOUT` the NPU gate runs before the `brownout_delta_t` seal;
  `tests/unit/test_ai_runner.c` pins that order.

## Build and budgets

```sh
cmake -S targets/edge_ai/arc_diag_node/build \
      -B <scratch>/hfp-build/w3-03-onchip-npu-async/build/ci-arc_diag_node -G Ninja \
      -DCMAKE_TOOLCHAIN_FILE=$PWD/cmake/toolchains/arm-none-eabi.cmake \
      -DFREERTOS_KERNEL_DIR=<freertos-checkout>
cmake --build <scratch>/hfp-build/w3-03-onchip-npu-async/build/ci-arc_diag_node
python3 tools/check_elf_budgets.py \
    --build-root <scratch>/hfp-build/w3-03-onchip-npu-async/build/ci-arc_diag_node \
    --only arc_diag_node_core0 --only arc_diag_node_core1
```

Measured W4-05 ceilings in `tools/elf_budgets.toml` (`rom_tolerance = 0`):
Core 0 13,644 B ROM / 4,212 B RAM+stack (3.2% of 128 KiB); Core 1 2,040 B
measured under the 2,088 B cap / 352 B RAM+stack (0.3%). The real Ed25519
verifier added 4,760 B of ROM over the W3-03 stub image; the live Profile M
slot table, RBAR/RLAR pairs and ARMv8-M MPU setup added 272 B of ROM and
24 B of `.bss`. `core0.map` shows `.bss.s_npu_tensor_arena`, `k_module_slots`
and `k_module_mpu_regions`; `arm-none-eabi-nm` shows `nd_mpu_configure_slot`
and `nd_edge_ai_module_slots` in the ELF. The resident stack now tops out at
the module RAM slot base, so resident and module memory cannot overlap.

## Profile M module slots and MPU

`product.toml [modules]` reserves four 64 KiB flash and 8 KiB RAM slots.
`core0/module_slots.c` derives the static descriptor table and one ARMv8-M
RBAR/RLAR pair per slot (code AP=0b11 RX, data AP=0b01 RW+XN, usable by
unprivileged module code) from those values, with `_Static_assert` alignment
and containment checks. `core0/main.c` programs
the MPU through `infra/soc/nxp/mcxn947/mpu.c`. `tools/checks/check_renode_parity.py`
checks the Renode profiles against the built ELFs and this reservation. The
module lifecycle (ACTIVE, FAULTED, RESTARTING, INACTIVE) and the syscall
gates live in `components/mod_abi/nd_mod_slot.c`; module execution itself is
still contract-only until a module-capable RTOS toolchain and silicon are
available.

## Gaps

- No HIL, no physical NPU, no MCXN947 dual-core Renode model. The Renode NPU
  smoke (`tools/checks/check_renode_npu.py`) reports an explicit SKIP without the
  model; `--strict` makes that a failure.
- The live RTOS available here is FreeRTOS 11.3.3. The RT-Thread/Zephyr static
  entries remain contract-only per W3-01; wrapping the same app core in either
  entry is a build-system change, not an AI-runtime change.
- The NPU power rail and the Core 1 core-domain power write are board/HIL
  items; the software gate is the observed hook.
