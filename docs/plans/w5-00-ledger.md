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
| `2c456b15` | M1a | 645 read FORMAT_01-04: one BCD timestamp encoder, direct FORMAT_04 call | 300 | 208 | **191,008 B** | 117/117, diffs=0 |

`2c456b15` attribution (LTO symbols): deleted `dl645rd_date` 54 +
`dl645rd_time` 40 + `dl645rd_datetime` 84 + `dl645rd_chgtime` 122 =
300 B; added `dl645rd_tm_fields` 60 B and `read_04` 148 B. The read
function-pointer table still carries the unmigrated formats.
ACC-645-011 covers FORMAT_01/02/03/04; its pre-change artifacts are kept
in `/tmp/w5-00-baseline/newcase-c1/work` (both comparisons diffs=0).

M0 baseline artifacts (kept):
`/tmp/w5-00-baseline/firmware.elf`, `.map`, `.tsv`,
`/tmp/w5-00-baseline/work` (116 cases), evidence under
`/tmp/w5-00-baseline/evidence`.

Load span derivation: `_sidata = 0x2EA7C` = 191,100 B.

Per-wave rows are appended by each migration commit; every row records the
measured load span with the pinned toolchain. A commit must be net `<= 0`
bytes versus the previous row.
