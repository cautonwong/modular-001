# W5-00 ROM ledger — State Grid under 100 KiB

Red line: State Grid ROM load span `< 102,400 B`, measured as `_sidata`
(`arm-none-eabi-objcopy -O binary` span) with the pinned toolchain.

- Toolchain: Zephyr SDK 1.0.1 `arm-zephyr-eabi` GCC 14.3.0, official SHA256
  `21b85981cb5a1818d9bc53d82af80f208946ec038b982ff1907287572ed3a634`;
  CMake 4.2.1. The apt `gcc-arm-none-eabi` 10.3-2021.07 must not be used.
- Linker check: `python3 tools/checks/check-firmware-link.py
  --product meter_electricity_single_phase_cn --elf <out> --symbols <tsv>
  --map <map>`.
- Oracle: `python3 tools/checks/compare_acceptance.py <before-work>
  <after-work>` (trace.txt excluded), baseline workdir captured at M0.

| commit | wave | change | deleted | added | load span | oracle |
|---|---|---|---:|---:|---:|---|
| `9d11eff8` | M0 | oracle tool port | 0 | host-only tool | **191,100 B** | 116/116 clean (baseline) |

M0 baseline artifacts (kept):
`/tmp/w5-00-baseline/firmware.elf`, `.map`, `.tsv`,
`/tmp/w5-00-baseline/work` (116 cases), evidence under
`/tmp/w5-00-baseline/evidence`.

Load span derivation: `_sidata = 0x2EA7C` = 191,100 B.

Per-wave rows are appended by each migration commit; every row records the
measured load span with the pinned toolchain. A commit must be net `<= 0`
bytes versus the previous row.
