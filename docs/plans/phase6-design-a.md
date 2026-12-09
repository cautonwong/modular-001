# Phase 6 design A: in-place 698/645 engine rewrite

Date: 2026-12-01. Base: `01805b8c`, clean tree.
Scope: `application/adapters` (`dl645`, `dl698`). Inventory:
`docs/plans/adapters-rewrite-inventory.md`; line numbers measured here at
`01805b8c`.

This is the "in-place engine rewrite" candidate. Every new source file stays
under `application/adapters`; no protocol mechanism moves to
`components/protocol`. It organizes each protocol instance as pure codec,
frame codec, session state machine, command adapter to the consumer-defined
object port, and report state machine. Code shrinks by deleting dead paths and
merging duplicate wire layers.

## 1. Module map

### 1.1 Data shapes, named first

The engine instance is the per-link record the target already allocates: three
`context_698_t` links bound at
`targets/metering/stategrid_single/app/stategrid_meter_entry.c:231-245` and one
`ctx_645_server` bound at `stategrid_meter_entry.c:696-724`. No second
allocation is introduced. State is grouped in that record; the public struct
gate (`check:public-structs`) forbids new aggregate definitions in
`application/**/*.h`, so machine state and event/effect types are file-local to
the owning `.c`; internal headers carry only enums and prototypes.

- **Framing state** (`context_698_t`): `rx_phase` and `tx_phase` enums replace
  the numeric `step` and the `segment_tx` flag bits used today
  (`fr_698_matcher.c:28`, `fr_698_segment.c:170`); `hcs`, `fcs`, length, SA/CA/
  address bytes, `nd_block_t rx_block`, `rx_frames[6]` stay per link.
- **Session state** (`context_698_t`): `session_phase` (idle, connect,
  authenticating, established, releasing, rejected), client index, security/
  verification choices, time tag, connect config. Authentication is a
  sub-state.
- **Request/response value objects**: the existing
  `nd_dl698_object_req_t`/`nd_dl698_object_rsp_t`
  (`nd_dl698_object_port.h:17-44`) and `nd_dl645_request_t`
  (`nd_dl645_object_port.h:40-47`). Decoding fills these; no new request
  aggregate is added. The APDU window is `(offset, len)` over
  `apdu_d_rx`, never copied for GET.
- **Report state** (`context_698_t`): `report_phase` enum (idle, 3011 start,
  3011 end, normal, waiting, confirm), `nd_report_retry_t`
  (`report_retry.h:23-28`), fixed report-list arrays, channel mask. The
  existing `nd_report_retry_next` is already the step shape and is kept.
- **645 state** (`context_645_t`): `frame_phase`, `session_phase`,
  `address_mode` enums; segment number, password error counters, follow-frame
  state; one `nd_dl645_request_t` per command.

### 1.2 Explicit state machines

AGENTS.md requires `step(State, Event) -> Effects`; the caller executes the
effects.

| Machine | Transition (file-local types) | Effects |
| --- | --- | --- |
| 698 frame/matcher `nd698_frame_step(ctx, byte)` | header, length, control, SA/CA, HCS, payload, FCS, tail | consume/reject; frame-ready |
| 698 segment `nd698_segment_step(ctx, event)` | first/middle/last/confirm, TX first/middle/last | append block; emit confirm; emit TX frame |
| 698 session `nd698_session_step(ctx, event)` | connect, auth, established, release, reject | dispatch command; build response; close |
| 698 security `nd698_security_step(ctx, event)` | plaintext/cipher, verification choice, ESAM request/response | call ESAM; accept/reject APDU |
| 698 report `nd698_report_step(ctx, event)` | tick, 3011 start/end, list change, response, power-on | encode 3011/3320/2015; wait; confirm; persist |
| 645 frame/session `nd645_*_step(ctx, event)` | address, length, CS, tail; idle/follow/end | consume; follow-frame reply |

`fr_698_gatekeeper.c:240-269`, `fr_698_connect.c:717-729` and
`fr_645.c:379-586` become one dispatch step each. Argument validation and
error DAR mapping stay at the command adapter, not in the frame layer.

### 1.3 New file map

`P` = target-facing/public, `I` = internal to the component. Old files not
listed here are deleted or merged (section 2).

| File | Vis | Duty | Replaces |
| --- | --- | --- | --- |
| `dl698/fr_698.h` | P | entry points, wire types, reverse-call API | `fr_698.h` |
| `dl698/fr_698_context.h` | P | per-link engine record, bindings, phase enums | same |
| `dl698/fr_698_message.h` | P | `nd_dl698_msg_t` value object | same |
| `dl698/fr_698_esam.h` | P | frozen ESAM target API and value structs | same |
| `dl698/nd_dl698_object_port.h` | P | 8-method object port, unchanged | same |
| `dl698/parameter_port.h/.c` | P | semantic parameter port | same |
| `dl698/fr_698_report.h` | P | target-called report API | declarations in `fr_698.h`, `fr_report_frames.h` |
| `dl698/fr_698_record.h` | P | record-read API used by display/freeze | declaration in `fr_axdr.h` |
| `dl698/fr_698_internal.h` | I | module enums and prototypes only; no aggregates | same |
| `dl698/fr_698_engine.c` | I | RX, gatekeeper dispatch, TX, effects | `fr_698.c`, `fr_698_tx.c`, `fr_698_state.c`, part of gatekeeper |
| `dl698/fr_698_frame.c` | I | matcher, HCS/FCS, address, time tag, pack | itself plus `fr_698_matcher.c`, `fr_698_pack.c` |
| `dl698/fr_698_segment.c` | I | RX reassembly, scrambler, TX segmentation | same |
| `dl698/fr_698_session.c` | I | CONNECT/RELEASE, client state, dispatch | `fr_698_connect.c`, `fr_698_gatekeeper.c`, `fr_698_client.c` |
| `dl698/fr_698_security.c` | I | security header, mode policy, ESAM flow | itself plus `fr_698_esam_flow.c`, `fr_698_esam_encode.c`, `fr_698_esam_input.c` |
| `dl698/fr_698_get.c` | I | GET decode, object-port call, response encode | same |
| `dl698/fr_698_set.c` | I | SET/ACTION decode, object-port call, response encode | itself plus `fr_698_action.c` |
| `dl698/fr_axdr.c` | I | pure A-XDR value/RSD decoders | decoder half of itself |
| `dl698/fr_axdr_codec.c/.h` | I | bounded A-XDR length codec, **frozen path and names** | same |
| `dl698/fr_698_record.c` | I | record selector, capture selection, packaging | packaging half of `fr_axdr.c` |
| `dl698/record_capture_view.c` | I | record/capture OAD mapping, protocol-local enums | same |
| `dl698/event_oad_view.c` | I | event id to record OAD catalog | same |
| `dl698/fr_report.c` | I | report state machine, list maintenance, response handling | same |
| `dl698/fr_report_frames.c` | I | 3011/3320/2015 APDU layout | same |
| `dl698/report_encoder.c`, `report_list.c`, `report_policy.c`, `report_retry.c` | I | pure encoder/list/policy/retry modules | same |
| `dl698/security_mode_map.c`, `security_encoder.c` | I | const wire security policy; MAC tail encode | same |
| `dl698/dl698_time.c` | I | date/time conversions without domain | same |
| `dl645/fr_645_context.h` | P | per-link engine record; adds `read_password` and `report_append` callbacks with opaque ctx | same |
| `dl645/fr_645_message.h` | P | `nd_dl645_msg_t` | same |
| `dl645/nd_dl645_object_port.h` | P | 8-method object port, unchanged | same |
| `dl645/fr_645.h` | I | module enums/prototypes and test-visible frame primitives | same |
| `dl645/fr_645_engine.c` | I | RX/TX entries, gatekeeper | `fr_645.c` entry half |
| `dl645/fr_645_frame.c` | I | matcher, CS, address match, 0x91 data | `fr_645_matcher.c`, `fr_645_pack.c`, `fr_645_addr.c`, `fr_645_data.c` |
| `dl645/fr_645_session.c` | I | follow-frame (0x12), address mode, password state | `fr_645.c` segment/password; `fr_645_password.c` |
| `dl645/fr_645_command.c` | I | control code to semantic action, port call, response shaping | `fr_645.c:379-643` |
| `dl645/fr_645_wire.h` | I | wire constants only; target mapper declarations move to the target | constants half of `645id_table.h` |

## 2. Old-file disposition

Actions: K keep, R rewrite, S split, M merge, D delete. All 77 files listed
(38 `.c`, 37 `.h`, 2 manifests).

### dl698 (58 files)

| File | Lines | Action | Target |
| --- | ---: | --- | --- |
| `fr_698.c` | 36 | M | `fr_698_engine.c` |
| `fr_698.h` | 479 | S | `fr_698.h`, `fr_698_report.h`, `fr_698_record.h` |
| `fr_698_action.c` | 180 | D | dead; `fr_698_set.c` |
| `fr_698_client.c` | 70 | D | no production caller; `fr_698_session.c` if revived |
| `fr_698_comm.c` | 39 | D | gone with macros |
| `fr_698_comm.h` | 22 | D | gone with macros |
| `fr_698_connect.c` | 844 | M | `fr_698_session.c`, `fr_698_security.c` |
| `fr_698_context.h` | 155 | R | same |
| `fr_698_esam.h` | 86 | K | same |
| `fr_698_esam_encode.c` | 91 | M | `fr_698_security.c` |
| `fr_698_esam_flow.c` | 232 | M | `fr_698_security.c` |
| `fr_698_esam_flow.h` | 8 | D | merged |
| `fr_698_esam_input.c` | 61 | M | `fr_698_security.c` |
| `fr_698_esam_input.h` | 20 | D | merged |
| `fr_698_frame.c` | 273 | R | same (absorbs matcher/pack) |
| `fr_698_gatekeeper.c` | 310 | M | `fr_698_session.c`, `fr_698_engine.c` |
| `fr_698_get.c` | 442 | R | same |
| `fr_698_internal.h` | 84 | R | same |
| `fr_698_matcher.c` | 174 | M | `fr_698_frame.c` |
| `fr_698_matcher.h` | 5 | D | `fr_698_internal.h` |
| `fr_698_message.h` | 26 | K | same |
| `fr_698_pack.c` | 159 | M | `fr_698_frame.c` |
| `fr_698_pack.h` | 12 | D | `fr_698_internal.h` |
| `fr_698_security.c` | 454 | R | same |
| `fr_698_segment.c` | 202 | R | same |
| `fr_698_set.c` | 358 | R | same |
| `fr_698_state.c` | 26 | M | `fr_698_engine.c` (`fr698_inital` deleted: no caller) |
| `fr_698_tx.c` | 126 | M | `fr_698_engine.c` |
| `fr_axdr.c` | 1507 | S | `fr_axdr.c` + `fr_698_record.c` |
| `fr_axdr.h` | 100 | R | same (types/prototypes) |
| `fr_axdr_codec.c` | 438 | K | same, frozen for CBMC |
| `fr_axdr_codec.h` | 8 | K | same |
| `fr_report.c` | 941 | R | same |
| `fr_report_frames.c` | 296 | R | same |
| `fr_report_frames.h` | 31 | D | `fr_698_report.h` |
| `legacy_message.h` | 29 | D | no production caller |
| `nd_dl698_object_port.h` | 60 | K | same |
| `parameter_port.c` | 21 | K | same |
| `parameter_port.h` | 37 | K | same |
| `record_capture_view.c` | 112 | R | same (drop domain enums) |
| `record_capture_view.h` | 14 | R | same |
| `report_encoder.c` | 215 | K | same |
| `report_encoder.h` | 35 | K | same |
| `report_list.c` | 117 | K | same |
| `report_list.h` | 23 | K | same |
| `report_policy.c` | 89 | K | same |
| `report_policy.h` | 35 | K | same |
| `report_retry.c` | 140 | K | same |
| `report_retry.h` | 59 | K | same |
| `security_encoder.c` | 35 | K | same |
| `security_encoder.h` | 11 | K | same |
| `security_mode_map.c` | 223 | R | same (drop domain includes) |
| `security_mode_map.h` | 24 | R | same |
| `event_oad_view.c` | 154 | K | same |
| `event_oad_view.h` | 28 | K | same |
| `dl698_time.c` | 73 | R | same |
| `dl698_time.h` | 12 | M | `fr_698_internal.h` |
| `component.yaml` | 6 | R | same (drop unused domain deps) |

### dl645 (19 files)

| File | Lines | Action | Target |
| --- | ---: | --- | --- |
| `645id_table.h` | 174 | S | `fr_645_wire.h`; target declarations move to `targets/metering/stategrid_single/mapper_645/` |
| `component.yaml` | 6 | K | same |
| `ctl_other.h` | 35 | D | target declarations move to target |
| `fr_645.c` | 691 | S | `fr_645_engine.c`, `fr_645_command.c`, `fr_645_session.c` |
| `fr_645.h` | 22 | R | same (internal) |
| `fr_645_addr.c` | 35 | M | `fr_645_frame.c` |
| `fr_645_addr.h` | 10 | D | `fr_645.h` |
| `fr_645_context.h` | 102 | R | same |
| `fr_645_data.c` | 17 | M | `fr_645_frame.c` |
| `fr_645_data.h` | 11 | D | `fr_645.h` |
| `fr_645_matcher.c` | 110 | M | `fr_645_frame.c` |
| `fr_645_matcher.h` | 5 | D | `fr_645.h` |
| `fr_645_message.h` | 32 | K | same |
| `fr_645_pack.c` | 127 | M | `fr_645_frame.c` |
| `fr_645_pack.h` | 14 | D | `fr_645.h` |
| `fr_645_password.c` | 14 | M | `fr_645_session.c` |
| `fr_645_password.h` | 9 | D | `fr_645.h` |
| `fr_645_report.h` | 20 | D | `report_append` callback; target-owned declaration |
| `nd_dl645_object_port.h` | 68 | K | same |

## 3. A-XDR strategy

Keep the proven codec; rewrite only the business around it.

- `fr_axdr_codec.c/.h` stay at the same paths with the same functions
  (`axdr_decode`, `axdr_len_encode`, `axdr_get_len`, `nd_dl698_ti_to_second`).
  `formal/cbmc/axdr_698_len.c:14` includes the header and
  `tools/check_formal.sh:106-111` compiles exactly that translation unit, so
  the CBMC proof (three-byte string, nine-bit string, two-byte scalar accepted
  whole or rejected whole) remains valid with no harness edit.
- The other CBMC harnesses are outside this tree: the fixed-size skipper uses
  `components/protocol/dlms/include/nd_axdr.h` (`formal/cbmc/axdr_skip.c:11`),
  energy-pulse headers use their own parser, and the two Frama-C/Eva proofs
  target `domains/common/store.c` (`formal/frama-c/byte_store_eva.c`,
  `sector_store_eva.c`). None reference the adapter, so none change.
- `fr_axdr.c` splits by responsibility. Pure code: `axdr_decode` paths,
  `get_octet_string`, date/time conversion, RSD/CSD selectors 1/2/9 and
  `record_component_len` (the BUG-05 stack-copy fix at `fr_axdr.c:29-39`).
  Business code: `record_data_package` and `_record_data_package_01` read
  `ctx->resource`, `ctx->record_storage`, `ctx->platform`, `ctx->object_size`
  and call target capture/support helpers (`fr_axdr.c:1258`, `:1271`,
  `:1309`, `:1352`, `:1358`). That half moves to `fr_698_record.c`.
- `read_record_data_form_698_protocol` stays a public wrapper over
  `fr_698_record.c` because target display/freeze adapters call it
  (`targets/metering/stategrid_single/app/display_data_adapter.c:35`,
  `freeze_data_adapter.c:176`).
- If a later slice needs A-XDR outside 698, extract it then with its own proof;
  it is not part of this rewrite.

## 4. Port adaptation

The two object ports are served unchanged.

- **698**: `nd_dl698_object_port.h` keeps its 8 methods and request/response
  value objects. `fr_698_get.c` and `fr_698_set.c` map OIA1 to a method with
  an explicit `switch` (today `fr_698_get.c:65-88`,
  `fr_698_set.c:69-91`) and call it with a filled request. OAD stays the wire
  key; OI and OIA1 are derived from it. The target's composition-root switch
  owns the OI/DI mapping; the adapter owns no product table.
- **Remove the fallbacks**: every class either maps to a method or is rejected
  with `DAR_OBJECT_NOT_EXIST`; the `fr_698_get/set/action` calls at
  `fr_698_get.c:105`, `fr_698_set.c:109/113`, `fr_698_set.c:342` and
  `fr_698_action.c:69/73/165` disappear. GET classes 0x2/0x4 are added to the
  get map; the target `parameter` method already serves them
  (`targets/metering/stategrid_single/app/dl698_object_port.c:108-164`).
  ACTION-then-GET (choice 3) calls the GET command path through the same port.
- **Delete `fr_698_comm.h/.c`** and the `nd_get`/`nd_set`/`nd_action`
  declarations. The adapter no longer names them.
- **Remove the record trampoline**: the adapter calls `record_data_package`
  directly. `GET_record_sel_1/2/9` only call back into it
  (`targets/metering/stategrid_single/mapper_698/map_698_record/record_sel_1.c:10-13`,
  `record_sel_2.c:10`, `record_sel_9.c:7`); delete the three functions, their
  prototypes (`fr_698.h:471-473`), target files and unit fakes.
- **`resource_map_698`**: the adapter stops calling it; registration at
  `stategrid_meter_entry.c:887` dies with the target mapper's own `nd_get`
  call sites (for example `mapper_645/645id_table.c:1504`,
  `ctl_11_read00.c:60`, `mapper_698/map_698_set/set_4_Parameter.c:108`,
  `event_data_adapter.c:148`), which are target code outside this rewrite.
  A zero-residue scan becomes a gate only when that count is zero.
- **645**: `nd_dl645_object_port.h` keeps its 8 semantic-action methods. The
  control-code to action mapping stays an explicit switch (today
  `fr_645.c:379-586`). DI stays the 645 wire key in `fr_645_command.c`; the port
  receives only the semantic action. 0x12 follow-frame is session state, not
  a port action; 0x13 read-address is answered inside the adapter
  (`docs/design/consumer-port.md:150`). Raw control bytes never enter the
  port.
- **No lookup tables**: replace the `Func_security[]` mode table
  (`fr_698_connect.c:112-117`, called at `:718`) and `Func_verification[]`
  table (`fr_698_esam_flow.c:36-41`, called at `:231`) with explicit
  switches; replace `support_broadcast_action_cmd_tab`
  (`fr_698_set.c:244-249`) with a switch. The const security-mode and
  IR-readable policy data (`security_mode_map.c:31/60/68/79`) are wire policy
  values, not handler dispatch, and remain const data.
- **645 password**: remove `password_index` (`fr_645_context.h:74`) and the
  raw resource read at `fr_645.c:117-119`. The context carries
  `read_password(void *ctx, uint8_t level, uint8_t out[4])`; the target
  implements it with its existing offsets (`stategrid_meter_entry.c:205-217`).
- **645 report hook**: remove `report_push_data_judge(instance, ...)` at
  `fr_645.c:630` and its declaration (`fr_645_report.h:19`). The context
  carries `report_append(void *ctx, uint8_t *buf, uint16_t capacity)`; the
  target binds it with an opaque product context. No `instance` channel.
- New port aggregates are deliberately not added: `check:public-structs`
  rejects new struct definitions in `application/**/*.h`. The 698 record/
  report hooks extend the baselined `nd_record_storage_port_t`/
  `nd_dl698_parameter_port_t` or use typed context callbacks with opaque ctx.
  A real new port needs a gate exception and belongs with candidate B.

## 5. Phased migration

Order is risk-first. P0 is evidence only; each later phase is independently
landable and keeps the public entry points and object ports unchanged.

**Oracle for every phase**: stategrid acceptance `verdict=clean` (recorded
baseline 114 cases), the protocol corpus 226 runs / 2,413 artifacts
byte-identical except `trace.txt` (workdir path and arena), `host:strict`
(ASan/UBSan), `host:sim-san`, and the lane below. IDIS products do not
link these adapters and must keep their ROM/link numbers unchanged.

| Phase | Work | Evidence lane | Est. |
| --- | --- | --- | --- |
| P0 Oracle | Re-run and archive the 114 acceptance cases and 226 corpus runs; add per-entry RX→TX golden captures; record stategrid ELF sections. No source change. | `./ci.sh`, acceptance, corpus diff | 1–2 d |
| P1 698 command/port closure (highest risk: irreversible contract, no corpus for demand/aggregate) | Rewrite `fr_698_get.c`/`fr_698_set.c`; add GET 0x2/0x4 to the port map; delete fallbacks, `fr_698_comm.*`, `fr_698_action.c`; ACTION-then-GET through the port; broadcast table to switch; add an OIA1 coverage test. | `host:strict` unit `test_fr_698_get_len`, `test_dl698_object_port`, new coverage test; acceptance; corpus | 4–6 d |
| P2 Report/record (highest state risk, least unit coverage) | Split `fr_axdr.c` into `fr_axdr.c` + `fr_698_record.c`; rewrite report into the step machine; remove `GET_record_sel_*`; remove domain includes; initialize `remain_size` in `gs_record.c:705` and prove with corpus + ASan. | unit `test_fr_axdr*`, `test_event_catalog`, `test_record_capture`, `test_protocol_corpus`; acceptance; corpus | 5–7 d |
| P3 Frame/segment | Merge matcher/pack into `fr_698_frame.c`; rewrite `fr_698_segment.c` with RX/TX phase enums; update tests that include helper headers. | unit `test_fr_698_matcher/pack/frame/segment`; corpus | 3–4 d |
| P4 Session/security | Rewrite connect/gatekeeper into `fr_698_session.c` + `fr_698_engine.c`; merge ESAM flow into `fr_698_security.c`; replace both function tables with switches; keep `fr_698_esam.h` frozen. | unit `test_fr_698_connect_len`, `test_fr_698_gatekeeper`, `test_security_mode`, `test_esam`; acceptance; corpus | 4–6 d |
| P5 645 | Split `fr_645.c` into `fr_645_engine.c`/`fr_645_command.c`/`fr_645_session.c`; merge helpers into `fr_645_frame.c`; move target prototypes out of `645id_table.h`/`ctl_other.h` and update target includes; replace `password_index` and `report_push_data_judge`; the duplicate `break` at `fr_645.c:569-570` disappears. | unit `test_fr_645_*`, `test_dl645_object_port_*`; acceptance; corpus | 3–5 d |
| P6 Cleanup/zero residue | Delete dead files and helper headers, prune context fields, shrink `component.yaml` deps, add zero-residue checks for `nd_get/set/action`, `fr_698_comm`, `GET_record_sel_`, and publish final `wc`/ELF numbers. | `./ci.sh`; gate list | 2–3 d |

Residuals:

- **`remain_size` UB**: target-owned, fixed in P2 before report bytes are
  compared. The claim becomes "same bytes under a defined value", so P2
  evidence includes a repeat run and ASan.
- **Display OAD conversion ownership**: `display_id_to_oad` /
  `display_oad_to_id` (`targets/metering/stategrid_single/app/display.c:426/489`) stay
  target-owned. P6 moves them to the target's 698 mapper boundary or records
  the deferral against `docs/plans/phase5b-display-port-spec.md:47-49`; OAD
  never becomes an adapter display table.
- **`report_push_data_judge` instance channel**: P5, via the opaque
  `report_append` callback.
- **`password_index` callback**: P5, via `read_password`; the adapter reads
  no resource offset.
- **`resource_map_698`**: adapter path removed in P1; full deletion remains
  blocked on target mapper call sites and is a P6 gate prerequisite, not a
  claim.

## 6. Line accounting and effort

Measured today (`wc -l`, `01805b8c`):
adapters `.c` 9,432 (dl698 8,438, dl645 994), protocol `.c` 821.
Adapters + protocol `.c` = **10,253**. Headers: adapters 1,905, protocol 314.

Projected final (estimate from the per-file merges above, to be replaced by
`wc` after P6):

| Area | Today | Projected |
| --- | ---: | ---: |
| dl698 `.c` | 8,438 | 6,500–7,000 |
| dl645 `.c` | 994 | 850–1,000 |
| adapters `.c` | 9,432 | 7,400–8,000 |
| protocol `.c` | 821 | 821 (unchanged) |
| **total `.c`** | **10,253** | **8,200–8,800 (~18% lower)** |
| adapters headers | 1,905 | 1,200–1,450 |

The saving is deletion and merge: `fr_698_action.c` (180), `fr_698_client.c`
(70), `fr_698_state.c` dead function, `fr_698_comm.c` (39), helper headers and
five 645 helper `.c` (~300), plus frame-layer merges. A does not claim line
reduction by relocation.

Effort: P0 1–2, P1 4–6, P2 5–7, P3 3–4, P4 4–6, P5 3–5, P6 2–3 = **22–33
engineer-days** (estimate). Candidate B adds 5–8 days for extraction and
harness churn.

## 7. Tradeoffs vs candidate B and risks

Candidate B moves pure A-XDR/BCD/checksum into `components/protocol` and keeps
thin engines. That is better long-term: reusable codecs would not drag product
context. But it is the riskier diff: it splits one protocol across two layers,
needs a new public interface and bridged types, moves the CBMC translation
unit and header path (`tools/check_formal.sh:106-111`,
`formal/cbmc/axdr_698_len.c:14`), and puts the 2,413-artifact byte-identical
claim at risk for no material line reduction. It also collides with the
recorded ruling that product-coupled 698/645 state machines stay in
`application/adapters` (`docs/architecture.md:40`, `docs/monorepo.md:157`);
that ruling forbids relocation for line count, and A follows it. A keeps
mechanisms here, pays a thicker application layer, and enforces internal
purity: codec files have no ports or context; command/session/report files
know only injected ports and typed callbacks.

Risks, in order:

1. **Port closure on uncovered classes.** Demand (`0x1`) and aggregate
   (`0x7`) have no acceptance corpus (inventory 6.1) and no OAD-level unit
   vectors. The OIA1 coverage test and P1 shadow capture are the mitigation.
2. **Target-side `nd_get` residue.** `resource_map_698` cannot disappear while
   the target mapper keeps calling `nd_get`. Enforcing the terminal state here
   grows P1 into the target mapper; otherwise the zero-residue gate waits.
3. **RAM/ROM.** `STG_698_CHANNEL_SIZE` is `sizeof(context_698_t)`
   (`targets/metering/stategrid_single/app/ram_budget.h`); new phase fields must be
   offset by removing dead fields (`rx_count`, `pipeline`, dead globals at
   `fr_698_context.h:152-153`, `fr_645_context.h:79-93`). Every phase records
   stategrid ELF sections; IDIS must stay unchanged.
4. **Behavior preservation vs latent defects.** The rewrite preserves byte
   behavior, including odd paths such as the unused `cache->wr += n` at
   `fr_698_get.c:227`. Only `remain_size` UB is fixed because it is an
   uninitialized read in the oracle path; such preservations are recorded.
5. **Public-struct ratchet.** New port aggregates are blocked, so capability
   hooks use existing port structs or context callbacks. Wanting real port
   tables is a gate decision, not a local design choice.
6. **645 header relocation.** `645id_table.h` is included by the target mapper
   in ~15 files (e.g. `mapper_645/ctl_11_read.c:6`,
   `ctl_14_write.c:12`); moving target prototypes touches those includes.
   Mechanical, but the widest target-facing change in A.
7. **Formal drift.** `fr_axdr_codec.c` must not gain context, port, or struct
   dependencies. Any edit runs `tools/check_formal.sh --strict` before and
   after; the CBMC assertions are the contract.

If A is chosen, the ruling to record is: mechanisms stay; only dead code and
duplicate wire layers are removed; the A-XDR codec remains the sole proven
translation unit; extraction is a separate decision.
