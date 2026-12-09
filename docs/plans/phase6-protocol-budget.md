# Phase 6 protocol line budget: 698 + 645 under 3,000

Date: 2026-12-01. Base: `820ee3f1`.

**Measurement.** Metric used throughout:
`find components/protocol/dl698 components/protocol/dl645 -name '*.c' -exec cat {} + | wc -l`.
Today the same code is `find application/adapters -name '*.c' -exec cat {} + | wc -l`
= **9,432** newlines. The reviewer's 9,433 is logical lines: exactly one file,
`application/adapters/dl698/fr_698_action.c`, has no final newline, so `wc -l`
counts its 180 lines as 179. Both numbers describe the same tree; this budget
uses the newline metric consistently. `components/protocol` also holds DLMS
(5 `.c`, 821); the moved `application/ports` shims (442 `.c`) go to
`components/core/ports`; the metric excludes both. Do not widen it.

All target numbers are **estimates**; only current numbers are measured. C1
(the move into `components/protocol`) is decided in
`docs/plans/phase6-design-c-move.md` and is not re-litigated here.

## 0. Verdict and the arithmetic that drives it

The 3,571-line focus set (report six 1,798, `fr_axdr.c` 1,507,
`record_capture_view.c` + `event_oad_view.c` 266) cannot be brought under
3,000 by in-place rewriting. Its wire part is only 764 lines; the other 2,786
are business. Even compressed in place to 2,630 (estimate), the full protocol
is **5,787**. The only scenario that sums under 3,000 requires migrating the
3,571 set's business **and** the security policy **and** ESAM orchestration:
**2,937**, a 63-line margin.

This is not a preference. The chain, using the per-module floors in §1:
base wire (2,427) + security policy in place (430) + ESAM in place (300) =
**3,157 > 3,000**. So at least one of policy/ESAM must leave. If only ESAM
leaves, the 3,571 set would have 143 lines of headroom; its wire alone is 510.
If only policy leaves, headroom is 273 < 510. With both gone, headroom is 573;
wire takes 510, leaving 63 for all business — less than the smallest business
block (views, 220). Every migration in §2 is therefore forced, and the 2,937
outcome needs every module at its cap.

Boundary caveat: the OAD-to-search-mark interpretation inside the RSD/RCSD
selectors (`fr_axdr.c:190-715`, 526) is counted as *record selection*, not
wire. If the reviewer rules it wire, it cannot migrate; add ~400 (its
compressed cost) and the residue is **~3,337**, over the target.

## 1. Wire-layer keep/rewrite budget (base modules)

These modules stay in protocol in every scenario; the only question is their
rewrite cap. Prefixes: `d698/` = `application/adapters/dl698/`, `d645/` =
`application/adapters/dl645/`.

| Module | Current basis (file:line, measured) | Now | Target (est) |
|---|---|---|---:|---:|
| Frozen A-XDR codec | `d698/fr_axdr_codec.c:1-438` | 438 | 438 |
| Frame/matcher/pack/segment/TX | `fr_698_frame.c` 273 + `fr_698_matcher.c` 174 + `fr_698_pack.c` 159 + `fr_698_segment.c` 202 + `fr_698_tx.c` 126 + `fr_698.c` 36 + `fr_698_state.c` 26 | 996 | 460 |
| Session/connect wire | `d698/fr_698_connect.c:1-844` | 844 | 310 |
| Security wire (header parse, request glue, status getters, MAC tail) | `d698/fr_698_security.c:19-54,313-340,344-394,405-454` (165) + `security_encoder.c:1-35` | 200 | 140 |
| GET/SET/ACTION dispatch to the 8-method ports | `fr_698_get.c` 442 + `fr_698_set.c` 358 + `fr_698_gatekeeper.c` 310 | 1,110 | 575 |
| 645 frame/pack/dispatch/follow/password | `fr_645.c` 691 + `fr_645_pack.c` 127 + `fr_645_matcher.c` 110 + `fr_645_addr.c` 35 + `fr_645_data.c` 17 + `fr_645_password.c` 14 | 994 | 410 |
| Small wire helpers | `dl698_time.c` 73 + `parameter_port.c` 21 | 94 | 94 |
| **Base total** | | **4,676** | **2,427** |

Rewrite arguments: codec is frozen (CBMC 324 properties,
`phase6-design-a.md:207-212`); frame uses one CRC (three copies today:
`fr_698_matcher.c:6-16`, `fr_698_pack.c:8-21`, `fr_698_frame.c:22-26`) and one
head builder (`fr_698_pack.c:58-94` vs `:96-127` differ only by four `0xfe`);
connect dedupes the 38-byte response header repeated at
`fr_698_connect.c:132-170`, `:247-276`, `:371-400` and replaces
`Func_security[]` (`:95-117`, call `:718`) with a switch; dispatch deletes the
`nd_get/set/action` fallbacks (`fr_698_get.c:104-107`,
`fr_698_set.c:107-115,342`) and routes record GET through the record port;
645 replaces the 205-line control switch (`fr_645.c:379-643`) with a table and
merges the five frame helpers; helpers are already lean.

## 2. The 3,571 lines: A (in place) vs B (migrate)

`A now` is the line count if the file stays in protocol and is rewritten;
`A target` is its estimated result. `B protocol` is what stays if the business
migrates; `Target impl` is the estimated cost of the target port
implementation. Wire/business splits are function-level, cited below.

| File | Now | Wire stay (target) | Business (target) | Dead | A target | B protocol | Target impl |
|---|---:|---:|---:|---:|---:|---:|---:|
| `fr_report.c` | 941 | ACK `:369-438` 70 (30) | state/policy (`:24-941` minus ACK) 871 (600) | 0 | 630 | 30 | 600 |
| `report_retry.c` | 140 | 0 | retry state 140 (120) | 0 | 120 | 0 | 120 |
| `report_policy.c` | 89 | 0 | policy 89 (80) | 0 | 80 | 0 | 80 |
| `report_list.c` | 117 | parse/encode `:3-58` 55 (30) | list state `:60-117` 62 (50) | 0 | 80 | 30 | 50 |
| `report_encoder.c` | 215 | encoder 215 (190) | 0 | 0 | 190 | 190 | 0 |
| `fr_report_frames.c` | 296 | layout calls in `:15-129,186-295` 120 (60) | record/policy sourcing (interleaved) 176 (150) | 0 | 210 | 60 | 150 |
| **Report six** | **1,798** | **460 (310)** | **1,338 (1,000)** | 0 | **1,310** | **310** | **1,000** |
| `fr_axdr.c` | 1,507 | structural `:18-185,920-1055` 304 (200) | selectors `:190-715` 526, capture/pack `:716-919` 204, helpers/package `:1056-1507` 452 (900 total) | 21 | **1,100** | **200** | **930** |
| `event_oad_view.c` | 154 | 0 | event OAD catalog `:6-158` (130) | 0 | 130 | 0 | 130 |
| `record_capture_view.c` | 112 | 0 | capture OAD map `:3-70` (90) | 0 | 90 | 0 | 90 |
| **3,571 set** | **3,571** | **764 (510)** | **2,786 (2,120)** | **21** | **2,630** | **510** | **2,150** |

Function-level evidence for the split:

- **Wire that must stay (764).** `fr_axdr.c`: `fr_698_rx_remaining`
  (`:18`), `record_component_len` (`:29`), `axdr_record_len_get` (`:41`),
  `get_octet_string` (`:73`), `check_698DateTime_valid` (`:167`),
  `rsd_decode`/`rcsd_decode` structure (`:920-1055`). Report: bounded encoder
  (`report_encoder.c:1-215`), APDU layout calls
  (`fr_report_frames.c:48-105,240-290`), list wire parse/encode
  (`report_list.c:17-58`), REPORT-Response decode (`fr_report.c:369-438`).
  These encode/decode bytes and take no product policy; moving them would
  gut the protocol component.
- **In-place-compressible business (2,786 -> 2,120, 24%).** `fr_axdr.c`
  selectors (`decode_rsd_event_selector_1:190`, `decode_rsd_freeze_selector_1:289`,
  `_2:349`, `event_2:532`, `selector_9:699`), capture/package
  (`check_capture_exist:716`, `_record_data_package_01:803`,
  `record_data_package:1214`); report state (`report_2015state_judge:24`,
  `active_report_handle:912`, `get_report_apdu:936`), retry (`nd_report_retry_next:9`), list state
  (`nd_report_list_find:60`, `_remove:89`, `_insert_front:99`), frame
  sourcing (`active_report_3011_pro:15`, `active_report_normal_pro:186`);
  the two OAD catalogs. All of it is product/record policy and all of it can be
  compacted in place, but none of it can disappear in place.
- **Dead (21).** `fr_axdr.c:1-17,186-189`.

Because S4 leaves only 63 lines of headroom and the smallest business block is
views at 220, the whole 2,786-line business class is **only-migrate**: it can
be compressed in place (to 2,120) but it cannot stay if the total is to be
under 3,000. The 764 wire lines are the only part of the 3,571 set that stays.

Port shape (user decision): each S4 block becomes a **protocol-defined port
implemented under `targets/`**. Domain is used only for pure rules that are
not wire, never as a default receiver.

- `record_read`: protocol header `nd_dl698_record_port.h`; target
  implementation `targets/metering/stategrid_single/app/dl698_record_port.c`, forwarding
  to `mapper_698` record code; ~930 lines. The OAD-to-record-key/selector
  interpretation goes into this implementation; structural A-XDR decode stays
  in protocol.
- report: protocol report port (state/commit/retry semantics); target
  implementation `targets/metering/stategrid_single/app/dl698_report_port.c` (scheduler
  and list state); ~1,000 lines. `report_encoder` and frame layout stay wire in
  protocol.
- `security_verify`: protocol port; target implementation
  `targets/metering/stategrid_single/security/security_verify_port.c`, using
  `domains/common/security` only for pure rules; ~380 lines. The policy table moves
  into the implementation.
- ESAM: protocol port; target implementation
  `targets/metering/stategrid_single/security/esam_port.c` over the existing chip API;
  ~380 lines.
- View catalogs (event/record OAD maps): move into the target port
  implementations; ~220 lines.

Display OAD conversion is already target-owned (`display.c:426,489`), 0
protocol lines. Connect's product state is reached through the meter-base port
(moved to `components/core/ports`), so its 844 lines are wire and rewrite in
place; no session-policy block leaves.

Port signatures, opaque contexts, composition-root binding points and unit
tests are specified in `phase6-design-c-move.md` §4.1. All four are const
function-pointer tables with `void *ctx`, bound once in
`targets/metering/stategrid_single/app/stategrid_meter_entry.c`; each gets a fake-port
unit test plus a target-implementation unit test. The two object port headers
stay byte-for-byte (sha256 each phase). The 645 password/report hooks use
callbacks (`read_password`, `report_append`), not new structs.

Outside the 3,571 set, two more candidate blocks decide the outcome:

| Block | Now | A target (in place) | Target impl (est) | Why it is a candidate |
|---|---:|---:|---:|---|
| Security policy: `fr_698_security.c` 289 + `security_mode_map.c` 223 | 512 | 430 | 380 | `domains/common/security` owns the pure rules (`security_mode.c` 52, `security_request.c` 58); the adapter's table and request builder move into `targets/.../security_verify_port.c`. |
| ESAM orchestration: `fr_698_esam_flow.c` 232 + `fr_698_esam_encode.c` 91 + `fr_698_esam_input.c` 61 | 384 | 300 | 380 | The chip API already lives in the target (`targets/metering/stategrid_single/security/fr_698_esam.c:391`); the adapter calls `fr_698_handle_esam` directly (`fr_698_esam_flow.c:51`, `fr_698_esam_encode.c:38`). Move behind `esam_port`. |

New ports, only if the corresponding block migrates: `record_read`
(protocol consumer; opaque ctx; replaces `GET_record_sel_1/2/9`) and
`security_verify` (verify input -> decoded APDU + MAC match). Both are const
function-pointer structs bound once in the composition root. The two object
port headers stay byte-for-byte (sha256 each phase). The 645 password/report
hooks use callbacks (`read_password`, `report_append`), not new structs.

## 3. Deletion list

| Item | file:line | Lines | Basis |
|---|---|---:|---|
| `fr_698_action.c` | whole file; handler `:103` | 180 | `fr_handle_action_request` has no caller; ACTION is routed to `fr_handle_set_action_request` (`fr_698_gatekeeper.c:251-253`). File has no final newline (hence 9,432 vs 9,433). |
| `fr_698_client.c` | `:8` | 70 | Only `tests/unit/test_fr_698_client.c:83` references it. |
| `fr_698_comm.c/.h` | `.c:13-30`, `.h:5-14` | 39 | The `fr_698_get/set/action` macros and fallbacks die with §1 dispatch. `check_oad` (`fr_698_comm.c:32-39`) has target callers (`action_5_Frozen.c:71`, `action_3_Event.c:223`); move its 8 lines to the target mapper, not delete. |
| `fr698_inital` | `fr_698_state.c:20-26` | 6 | No caller; proto `fr_698_internal.h:25`. Inside the frame basis, not additive. |
| `legacy_message.h` | whole file | 0 `.c` | No reference anywhere. |
| `GET_record_sel_*` trampolines | `record_sel_1.c` 13, `_2.c` 13, `_9.c` 10, `_0.c` 9, `_11.c` 8 | 0 protocol (53 target) | Bodies only call `record_data_package`; `_0`/`_11` have no caller. Replaced by `record_read`; unit fakes at `test_dl698_object_port.c:104-140` and `test_fr_698_get_len.c:54-95` are rewritten. |
| 645 dead externs | `fr_645_context.h:79-93` | 0 `.c` (15 header) | Each symbol appears only in that header. |
| Duplicate CRC, dispatch tables, duplicate `break` | `fr_698_matcher.c:6-16`; `fr_698_pack.c:8-21`; `fr_698_frame.c:22-26`; `fr_698_connect.c:95-117`; `fr_698_esam_flow.c:19-41`; `fr_698_set.c:244-249`; `fr_645.c:569-570` | ~90 | Removed inside the rewrites listed in §1; already in the 5,440 basis, not counted again. |

Outright deletions counted below: 180 + 70 + 39 + 21 = **310** (6 lines of
`fr698_inital` and ~90 of CRC/tables/fallback are inside rewritten files).
`security_mode_map.c` 223 is not deleted; it moves only in scenario B (§4).

## 4. Scenario sums

Wire basis in place = base 4,676 + 3,571-set wire 764 = 5,440. Deleted = 310.
Moved = 3,571-set business 2,786 + policy 512 + ESAM 384 = **3,682**.
Check: 5,440 + 3,682 + 310 = 9,432.

| Scenario | Migrated blocks | Protocol total (est) | Gap to 3,000 |
|---|---|---:|---:|
| S0: nothing migrates (all rewritten in place) | - | 2,427+2,630+430+300 = **5,787** | +2,787 |
| S1: 3,571 business only | 2,786 | 2,427+510+430+300 = **3,667** | +667 |
| S2: S1 + ESAM | +384 | 2,427+510+430 = **3,367** | +367 |
| S3: S1 + security policy | +512 | 2,427+510+300 = **3,237** | +237 |
| S4: S1 + both | +896 | 2,427+510 = **2,937** | **-63** |

S4 is the only scenario under 3,000. It is also necessary in every block:
from 2,937, keeping views costs +220 (3,157), keeping ESAM +300 (3,237),
keeping policy +430 (3,367), keeping `fr_axdr` business +900 (3,837), keeping
report business +1,000 (3,937). There is no cheaper mix.

Target implementation cost for S4 is **+2,910** (est): report 1,000 +
`fr_axdr` 930 + views 220 + policy 380 + ESAM 380. The repo total is then
821 DLMS + 2,937 protocol + 2,910 target impl + 442 common = 7,110 versus
today's 10,253 (31% lower); the 698+645 code alone drops 69%. The gain is
smaller than the protocol number suggests because the moved lines are
rewritten, not erased.

The smallest honest residue if the user forbids any one migration: **3,237**
(the cheapest to keep in place is ESAM at 300; keeping the security policy
instead gives 3,367), 237 over. If the RSD selector ruling in §0 goes the
other way, S4 becomes **~3,337** and fails.

## 5. Risks and sequencing

Uncertainty, largest first (target/basis): 645 410/994 (59% cut), connect
310/844 (63%), dispatch 575/1,110 (48%), frame 460/996 (54%), `fr_axdr`
business 900/1,182 (24%, but the RSD boundary decides whether it may move at
all), report business 1,000/1,338 (25%). The base module targets are the
least certain in absolute terms: if connect, dispatch and 645 each overrun by
10%, the base rises by ~130 and S4 breaches. The 63-line margin is the
headline risk; treat 3,000 as a hard gate, not a goal.

Phase order, each phase behavior-identical and independently landable:

1. **C1 move** into `components/protocol` (no behavior change).
2. **P1 ports + record**: add `record_read`, move `fr_axdr` business + views,
   rewrite dispatch. Highest line impact and the new contract.
3. **P2 report** move; wire encoder stays.
4. **P3 frame** (single CRC, merged pack/segment).
5. **P4 session/security**: `security_verify`, ESAM move, policy to
   `domains/common/security`.
6. **P5 645**.
7. **P6 cleanup + gate**.

Per-phase cap is the touched module's target in §1/§2; a phase over cap by
>5% stops and re-plans. The final gate is the §0 command <= 3,000 on the two
directories. Without an executor the rule is not enforced: extend the retired
`check:adapters-size` or add `tools/check_protocol_budget.py` with
`--self-check` and a baseline, per AGENTS.md.

Oracle every phase: stategrid acceptance `verdict=clean` (114 cases); corpus
226 runs / 2,413 artifacts byte-identical except `trace.txt`; `host:strict`
and `host:sim-san`; CBMC 324 properties; sha256 unchanged on
`nd_dl698_object_port.h` and `nd_dl645_object_port.h`; IDIS ROM/link numbers
unchanged.

RAM: `STG_698_CHANNEL_SIZE` is `sizeof(context_698_t)`; every added phase
field must remove a dead field (`fr_698_context.h:152-153`), and each phase
records `sizeof(context_698_t)` and the stategrid ELF sections (design A §7.3).
