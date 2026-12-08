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
| `b942d6ad` | M1a | 645 read FORMAT_05-0C/0E/10: explicit branches, read format table deleted | 1,642 | 1,552 | **190,920 B** | 119/119, diffs=0 |
| `cda278a6` | M1b | 645 write FORMAT_01-0F: explicit branches, write table and `find_check_wt_fun` deleted | 3,594 | 3,476 | **190,788 B** | 122/122, diffs=0 |
| `9065f478` | M1c | 645 parameter read: `dl645_read_di` entry, `nd_sg645_lookup` rows, one FORMAT_00-10 switch | 5,016 | 5,008 | **190,768 B** | 122/122, diffs=0 |
| `b58a0d7d` | M3a | 645 record/load DI mapping from `stategrid_645.yaml` rows; legacy capture arrays moved to the generated table | 2,092 | 2,062 | **190,736 B** | 129/129, diffs=0 |
| `d4668942`/`1b7e4299` | post-merge | 645 record read length 2 B -> 1 B; ACC-645-011..023 matrix rows and evidence revision 25 | 0 | 0 | **190,724 B** | 129/129, clean-clone ok |

`2c456b15` attribution (LTO symbols): deleted `dl645rd_date` 54 +
`dl645rd_time` 40 + `dl645rd_datetime` 84 + `dl645rd_chgtime` 122 =
300 B; added `dl645rd_tm_fields` 60 B and `read_04` 148 B. The read
function-pointer table still carries the unmigrated formats.
ACC-645-011 covers FORMAT_01/02/03/04; its pre-change artifacts are kept
in `<scratch>/w5-00-baseline/newcase-c1/work` (both comparisons diffs=0).

`b942d6ad` attribution against `2c456b15`: deleted `dl645rd_ram` 1,004 +
`dl645rd_hex_bcd` 124 + `dl645rd_loction` 116 + `dl645rd_runbyte` 102 +
`dl645rd_hex_string` 102 + `data_645read_table` 68 +
`dl645rd_blanceday` 44 + `dl645rd_meteraddr`/`dl645rd_meterno` 26 each +
`dl645rd_meterchip` 16 + `dl645rd_report_stat` 14 = 1,642 B; added
`read_04` 1,552 B (the encoders inline once no table fallback holds
them). `find_check_rd_fun`, its size constant and the read table are
gone; the write table and `find_check_wt_fun` stay for M1b.
ACC-645-012/013 cover FORMAT_05/07 and 06/08/09/0A/0B/0C/0E/10; their
pre-change artifacts are in `<scratch>/w5-00-baseline/newcase-c2/work`
(diffs=0).

`cda278a6` attribution against `b942d6ad`: deleted `data_645write_table`
68 + `dl645wt_ram` 1,368 + `dl645wt_hex_bcd` 342 + `dl645wt_date` 264 +
`dl645wt_datetime` 216 + `dl645wt_time` 212 +
`dl645wt_reset_report_state` 200 + `dl645wt_hex_string` 192 +
`dl645wt_daytable` 184 + `dl645wt_blanceday` 176 + `dl645wt_runbyte` 144
+ `dl645wt_chgtime` 106 + `dl645wt_loction` 54 + `dl645wt_meteraddr` 52
+ `dl645wt_meterchip` 16 = 3,594 B; added `write_di` +3,476 B
(3,924 -> 7,400, all encoders inline once the table fallback is gone),
net -118 B code and -132 B span. `dl645wt_chg_data` keeps the table's
null semantics: FORMAT_00/07/10 and unknown formats return 1 and the
caller falls through to `CommWrite_SpecProc`. ACC-645-014/015/016 cover
FORMAT_01-03, 04/0A/0B/0C and 06/07/08/09/0D/0E/0F (FORMAT_05 stays
covered by ACC-645-002); they were captured before `cda278a6` and the
before/after comparison is diffs=0.

Staging note: finer per-format commits were measured and rejected
because every intermediate is net positive while the read table
fallback exists: 05/07 +20 B, 05-08 +40 B, everything except 08 +128 B.
The compiler only inlines the encoders into `read_04` and drops the
table once every format is an explicit branch, so M1a lands as two
code commits, both net negative. FORMAT_0D/0F have no read table rows
(write-only), and FORMAT_00 is handled by the read_04 memory fallback
before the format call, so neither needs a case.

M1c `9065f478` attribution against `cda278a6`: deleted `read_04`
2,552 + `read_di.lto_priv.0` 2,464 = 5,016 B (the symbol also carried
`Comm_Read`, `Direct_Read`, `read_00` and `read_02` through inlining);
added `read_di.lto_priv.0` 5,008 B. net -8 B code, -20 B span.
`ctl_11_read.c`, `ctl_11_read04.c` and the read encoders in
`645id_table.c` are gone; the format switch, the display/season/holiday
DI sub-tables and the code checksum live in `dl645_read.c`. The port's
`ND_DL645_READ_DI` calls `dl645_read_di`. ACC-645-001/002/008/009/
011-016 and every parameter read case are diffs=0 against the M0
baseline and the M1b workdir.

M1c read-class reach (measured 2026-12-07, not landed):
- Folding `read_00` (energy) into `dl645_read.c` measured 190,768 B on
  the then-current 190,760 B base, +8 B; reverted, so the class keeps
  its own file.
- Stubbing `read_05`/`read_06` and deleting `ctl_11_read05.c` measured
  `_sidata` 0x2C72C = 182,060 B, a ceiling of **8,700 B** for the
  record/load read mass. The file is a 645 byte-format record packager
  over `nd_log_output_port`; its DI→record mapping
  (`get_record_645_id_info`, 1,500 B) has no rows in
  `stategrid_645.yaml` (only 0x04/0xA6/0xA8 rows exist). Deleting it
  byte-identically needs the M3 record-catalog merge (planner design
  §3.3), not a schema row extension hx can emit today.
- Those two class flips are therefore blocked; no net-positive commit
  landed.

M1b staging note: converting FORMAT_01 alone while the write table still
pins the other encoders measured 190,936 B (+16 B). As on the read side,
every intermediate keeps a table-held copy next to the branched encoder,
so M1b lands as one net-negative commit.

M0 baseline artifacts (kept):
`<scratch>/w5-00-baseline/firmware.elf`, `.map`, `.tsv`,
`<scratch>/w5-00-baseline/work` (116 cases), evidence under
`<scratch>/w5-00-baseline/evidence`.

Load span derivation: `_sidata = 0x2EA7C` = 191,100 B.

Per-wave rows are appended by each migration commit; every row records the
measured load span with the pinned toolchain. A commit must be net `<= 0`
bytes versus the previous row.

M3a `b58a0d7d` attribution against `9065f478`: deleted `get_record_645_id_info`
1,500 -> 608 (-892 code) and the legacy capture arrays (OverCurrent 200 + 100,
MeterClr 108 + 54, CoverOpen 60 + 30, DayFreeze 56 + 28 + 24, SwitchOff 36 +
18, SwitchOn 36 + 18, SwitchErr 32 + 16, PowerAbnormal 20 + 10, the Load_di2
arrays 20+20+20+10 each, the small event arrays 16/8 each = 1,200 B); added
the generated capture arrays 1,198 B and `nd_sg645_record_rows` 864 B. Net
-30 B code+data and -32 B span. The row table is data, so the mapping flip is
ROM-neutral by itself; it removes the M1c blocker (the schema had no record
rows) and hands the packager a const DI catalog. The M1c 8,700 B ceiling
covers the whole `ctl_11_read05.c` mass, so the remaining payoff is the
packager collapse, not the mapping. The guards carry the legacy semantics:
settlement rate/month checks, over-current/switch sub-index checks, program
block di0, freeze sub-item and block-only PACKAGE645_FREEZE rules, meter-type
bit3 for the two-price freeze, and the load column index ranges. The first
acceptance run on the new rows failed ACC-645-020 because voltage/current had
block 0xFF instead of single-item package_num 1; the rows were fixed and the
case passes, which is the pre-change oracle doing its job.
Pre-change M3a artifacts: `<scratch>/w5-00-baseline/m3a/work` (129 cases, including
ACC-645-017..023) and the ROM pair in `<scratch>/w5-00-after/pre-m3a` and
`<scratch>/w5-00-after/m3a-mapping/rom`.
