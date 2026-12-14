# bms_pcs_dualcore — dual-core AMP reference target (W3-02)

One PCB directory, two independent images:

| Image | Core | Runtime | Role | Linker script |
| --- | --- | --- | --- | --- |
| `core0.elf` | Cortex-M33 Core 0 | FreeRTOS (W3-01 entry) | comms, Modbus RTU server, policy, power gate | `board/mcxn947_core0.ld` |
| `core1.elf` | Cortex-M33 Core 1 | bare metal | deterministic protection/sampling, M-Bus demand, trip | `board/mcxn947_core1.ld` |

## Hardware assumption

The `infra/soc/nxp/mcxn947` package is register-level and has no attached
board. This target assumes a dual Cortex-M33 MCXN947 and maps:

- Core 0 flash `0x00000000`, private RAM `0x20000000..0x2001FFFF`;
- Core 1 flash `0x00080000`, private RAM `0x20020000..0x2003FFFF`;
- shared IPC SRAM `0x20040000..0x20040FFF`, non-cacheable, `.shared_ipc_sram`.

The same physical shared blob is included by both images as `NOLOAD`; Core 0
initializes it, Core 1 only attaches. **No HIL or silicon measurement exists**
and Renode has no MCXN947 dual-core model in this environment, so the
`tools/checks/check_renode_dualcore.py` smoke reports an explicit SKIP (exit 2, or 1
under `--strict`). Do not claim real dual-core execution.

## Cross-core contract

`components/ipc/amp` provides the static opaque mailbox: one cache-line POD
message (`nd_ipc_msg_t`, schema `modules/nd-core/schemas/ipc_amp.yaml`),
two SPSC rings with free-running indices, explicit DMB/DSB barriers and weak
cache/doorbell hooks (`nd_port_ipc_dcache_clean`, `nd_port_ipc_dcache_inv`,
`nd_port_ipc_doorbell_ring`) that `board/board.c` overrides for `SEV`.

Boot: Core 0 initializes the blob and calls `nd_amp_release_core1`; Core 1
attaches, waits for release, marks ready and publishes idle when parked. Core 0
may gate the Core 1 power domain only when `nd_amp_core0_can_gate` sees ready,
idle and both rings empty. The target maps the gate to the SoC SRAM-domain
power gate; the Cortex-M33 core power write is a HIL item.

No mutable domain object, pointer or handle crosses the cores. Each core owns
its own `protection_t` / app instance; only the POD mailbox slots and the
control words are shared.

## Build and budgets

```sh
cmake -S targets/energy_control/bms_pcs_dualcore/build \
      -B <scratch>/hfp-build/w3-02-dual-core-amp -G Ninja \
      -DCMAKE_TOOLCHAIN_FILE=$PWD/cmake/toolchains/arm-none-eabi.cmake \
      -DFREERTOS_KERNEL_DIR=/path/to/FreeRTOS-KernelV11.3.3
cmake --build <scratch>/hfp-build/w3-02-dual-core-amp
python3 tools/check_elf_budgets.py --build-root <scratch>/hfp-build/w3-02-dual-core-amp \
    --only bms_pcs_dualcore_core0 --only bms_pcs_dualcore_core1
```

Measured ceilings live in `tools/elf_budgets.toml` (`rom_tolerance = 0`):
Core 0 6,432 B ROM / 2,576 B RAM+stack; Core 1 2,088 B ROM / 352 B RAM+stack.
The W4-04 table-driven Modbus server (`components/protocol/modbus`, schema
`targets/energy_control/bms_pcs_dualcore/schemas/modbus_bms.yaml`) replaces the target-local
8-byte codec and accounts for the +1,168 B ROM / +92 B RAM+stack delta.

## Gaps

- No UART/CAN driver in the minimal MCXN947 package: `board_comm_recv` is a
  seam, so the Modbus RTU server is proven by the host unit test, the 10k-run
  libFuzzer target and not by a wire capture. CANopen is not implemented; the
  fieldbus service used is the existing M-Bus `services.mbus`.
- The hardware mailbox/IPCC register model and Core 1 core-domain power gate
  are HIL items; `SEV` is the doorbell stand-in.
- Renode dual-core smoke is SKIP until a platform model exists.
