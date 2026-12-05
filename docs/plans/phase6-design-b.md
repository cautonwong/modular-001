# Phase 6 design candidate B: layered rewrite

Status: design only, no code. Baseline 01805b8c, clean. The tree has 77 tracked
files under `application/adapters` (38 `.c`, 37 `.h`, 2 `component.yaml`),
9,432 `.c` lines and 1,905 header lines; the brief's "60 files" does not match
this commit. `components/protocol` holds DLMS only (5 `.c`, 821 lines).

## 0. Verdict up front

- The report, connect and session engines stay in `application/adapters`. The
  earlier ruling holds: `check_components.py:36` forbids application→protocol
  and `:37` forbids protocol→application, so a component cannot call the
  consumer ports that
  live in `application/ports/` and `application/adapters/*/nd_dl*_object_port.h`
  (`docs/design/consumer-port.md` §2), and it cannot call the target symbols
  those engines use today (ESAM, `GET_record_sel_*`, `nd_mb_*`).
- Only byte-level mechanisms move, about 1,500 lines (estimate). The
  justification is layering, not the line metric: these functions take bytes
  and lengths, never a context, port or target symbol; one of them already has
  a CBMC proof; moving them removes target declarations from adapter public
  headers. Anything that needs a port or a target callback stays in the adapter.
- Even this subset needs one architecture-policy change: application must be
  allowed to include protocol. Today `check_components.py:36` forbids it, while
  `docs/guides/component-standard.md:13` already labels
  `application/adapters/<x>` as layer `protocol` (both manifests declare
  `layer: application` instead, to keep their application-port includes legal),
  and `docs/architecture.md:23-30`
  does not model `components/` at all. `docs/design/placement-seam.md:65`
  records the opposite rule and says a `FORBIDDEN` change needs separate review,
  not a migration loophole. So phase 0 is a standalone, reviewable policy
  commit. If it is refused, B collapses to candidate A; the only fallback that
  passes gates is putting the cores under `components/services` (application may
  include services), which mislabels wire codecs as shared services.
- The only firmware consumer is stategrid (`targets/metering/stategrid_single/product.toml:3`);
  `comm_plc` is a non-firmware source assembly. Reuse is prospective. What
  survives scrutiny is proof/test ownership and header hygiene, not sharing.

## 1. Module map

New components (each `component.yaml`, one public header, `src/` internals):

| Component | Duty (one line) | Public | Internal |
|---|---|---|---|
| `protocol.dl698_core` (`components/protocol/dl698_core`, layer `protocol`, deps `core.types`, `core.fifo`) | 698 wire mechanics: A-XDR value codec, frame matcher/address/CRC-16, segment and scrambler helpers, report wire builders, security MAC tail | `nd_dl698_wire.h` | `axdr.c`, `frame.c`, `segment.c`, `report_wire.c` |
| `protocol.dl645_core` (`components/protocol/dl645_core`, layer `protocol`, deps `core.types`, `core.fifo`) | 645 wire mechanics: frame matcher/checksum, pack, address match, 0x91 ID parse, password compare | `nd_dl645_wire.h` | `frame.c`, `pack.c`, `addr.c`, `data.c`, `password.c` |

Adapters after rewrite (layer `application`, deps include the core they use):

- 698: `fr_698.c` RX entry; `fr_698_gatekeeper.c` service/choice state machine;
  `fr_698_connect.c` connect/release/security-session engine;
  `fr_698_get.c`/`fr_698_set.c` object adapters to the 8-method port;
  `fr_698_security.c` plus `fr_698_esam_*` ESAM engine; `fr_report.c`,
  `fr_report_frames.c`, `report_retry.c` report engine; `fr_698_tx.c` TX entry;
  `fr_698_frame.c`/`fr_698_segment.c` segment/session policy over core helpers;
  `fr_axdr.c` record-selection engine; context and target-facing headers.
- 645: `fr_645.c` dispatch, segmentation and password policy; target-facing
  headers (`645id_table.h`, `ctl_other.h`, `fr_645_report.h`).

Adapter public surface after the rewrite: the two object-port headers,
`fr_698_message.h`, `fr_698_esam.h`, the entry declarations, and (until P4)
the context headers whose fields the target binds.

Data shapes, named before interfaces:

- Codec: `axdr_get_len(const uint8_t *data, uint16_t remaining)` keeps its
  current contract (total value bytes including tag, 0 when truncated);
  `axdr_decode`/`axdr_len_encode` unchanged. Buffers and lengths, never a
  context pointer.
- Framing: `nd_dl698_frame_state_t { phase; ctrl; addr_len; addr[16]; min_len;
  hcs; fcs; index; }`. Event is one byte; effect is `NEED_MORE | HEADER_OK |
  FRAME_OK | REJECT`. `nd_dl645_frame_state_t` is the analogous shape. State
  is embedded in the adapter context; no allocation, no globals.
- Session: adapter-owned `context_698_t`/`context_645_t` become ports plus
  embedded frame/report/segment substate; targets keep the fields they bind at
  `stategrid_meter_entry.c:231-245` until phase 4, then use a constructor.
- Port requests/responses: the two stable value structs, unchanged
  (`nd_dl698_object_port.h:49-58`, `nd_dl645_object_port.h:57-66`).
- Report: `nd_report_retry_t` (`report_retry.h:23-28`) plus an explicit
  `nd_report_phase_t`; no bool/counter/timestamp encoding of phase.

Explicit state machines (`step(state, event) -> effects`, effects executed by
the caller, per AGENTS.md:137-139):

1. 698 frame RX, extracted from `fr_698_matcher.c:23-174`; TX builder is pure.
2. 698 session (connect/release/security): `DISCONNECTED | AUTH_PENDING |
   CONNECTED | REJECTED`, events `CONNECT | RELEASE | SECURITY | TIMEOUT`,
   effects are port/ESAM calls and response bytes.
3. 698 report: `IDLE | 3011_START | 3011_END | NORMAL | WAIT`; close to the
   existing `nd_report_retry_next` action enum (`report_retry.h:39-49`).
4. 698 segment TX/RX: `IDLE | FIRST | FOLLOW | REASSEMBLY | DONE`; today
   encoded in counters at `fr_698_context.h:78-85`.
5. 645 frame RX, segment TX and password lockout (the `pass02_err_cnt` /
   `pass04_err_cnt` pointers become an enum).

## 2. Disposition table

Prefixes: `dl645/` = `application/adapters/dl645/`, `dl698/` =
`application/adapters/dl698/`. L = lines.

| File | L | Action | Destination |
|---|---:|---|---|
| dl645/645id_table.h | 174 | keep | target declaration header; dead externs removed in P5 |
| dl645/component.yaml | 6 | rewrite | deps add `protocol.dl645_core` |
| dl645/ctl_other.h | 35 | keep | target handler declarations |
| dl645/fr_645.c | 691 | rewrite | adapter: dispatch + segmentation + password SM |
| dl645/fr_645.h | 22 | rewrite | adapter |
| dl645/fr_645_addr.c | 35 | move | `dl645_core` address match |
| dl645/fr_645_addr.h | 10 | move | `dl645_core` |
| dl645/fr_645_context.h | 102 | rewrite | adapter; dead externs gone, frame state embedded |
| dl645/fr_645_data.c | 17 | move | `dl645_core` 0x91 parse |
| dl645/fr_645_data.h | 11 | move | `dl645_core` |
| dl645/fr_645_matcher.c | 110 | move+rewrite | `dl645_core` frame step |
| dl645/fr_645_matcher.h | 5 | delete | replaced by component header |
| dl645/fr_645_message.h | 32 | keep | target surface |
| dl645/fr_645_pack.c | 127 | move+rewrite | `dl645_core` pack |
| dl645/fr_645_pack.h | 14 | delete | replaced by component header |
| dl645/fr_645_password.c | 14 | move | `dl645_core` |
| dl645/fr_645_password.h | 9 | move | `dl645_core` |
| dl645/fr_645_report.h | 20 | keep | target report seam until report port lands |
| dl645/nd_dl645_object_port.h | 68 | keep | stable contract, byte-for-byte |
| dl698/component.yaml | 6 | rewrite | deps add `protocol.dl698_core` |
| dl698/dl698_time.c | 73 | keep | wire time stays with adapter in B |
| dl698/dl698_time.h | 12 | keep | adapter |
| dl698/event_oad_view.c | 154 | keep | OAD/domain view policy |
| dl698/event_oad_view.h | 28 | keep | adapter |
| dl698/fr_698.c | 36 | keep | RX entry |
| dl698/fr_698.h | 479 | rewrite | shrink; wire types/decls leave |
| dl698/fr_698_action.c | 180 | delete | dead handler (`fr_698_action.c:103` has no caller) |
| dl698/fr_698_client.c | 70 | delete | dead (`fr_gatekeeper_698_client` has no caller) |
| dl698/fr_698_comm.c | 39 | delete | macros/`nd_get`; `check_oad` moves to adapter |
| dl698/fr_698_comm.h | 22 | delete | `fr_698_comm.h:5-10` |
| dl698/fr_698_connect.c | 844 | rewrite | adapter connect/session SM |
| dl698/fr_698_context.h | 155 | rewrite | adapter; embed frame/segment/report state |
| dl698/fr_698_esam.h | 86 | keep | ESAM target surface |
| dl698/fr_698_esam_encode.c | 91 | keep | ESAM wire, target-facing |
| dl698/fr_698_esam_flow.c | 232 | keep | security flow |
| dl698/fr_698_esam_flow.h | 8 | keep | adapter |
| dl698/fr_698_esam_input.c | 61 | keep | ESAM input |
| dl698/fr_698_esam_input.h | 20 | keep | adapter |
| dl698/fr_698_frame.c | 273 | split | CRC/address/timetag helpers to `dl698_core`; rest rewrite |
| dl698/fr_698_gatekeeper.c | 310 | rewrite | service/choice SM |
| dl698/fr_698_get.c | 442 | rewrite | object adapter; record port; fallback gone |
| dl698/fr_698_internal.h | 84 | rewrite | adapter |
| dl698/fr_698_matcher.c | 174 | move+rewrite | `dl698_core` frame step |
| dl698/fr_698_matcher.h | 5 | delete | replaced by component header |
| dl698/fr_698_message.h | 26 | keep | target surface |
| dl698/fr_698_pack.c | 159 | move+rewrite | `dl698_core` builder |
| dl698/fr_698_pack.h | 12 | delete | replaced by component header |
| dl698/fr_698_security.c | 454 | keep | security SM/policy |
| dl698/fr_698_segment.c | 202 | split | reassembly/scramble to core; orchestration stays |
| dl698/fr_698_set.c | 358 | rewrite | object adapter; fallback gone |
| dl698/fr_698_state.c | 26 | rewrite | keep `fr_ctx_clear`; delete `fr698_inital` |
| dl698/fr_698_tx.c | 126 | keep | TX entry/state |
| dl698/fr_axdr.c | 1507 | keep+rewrite | record engine stays; uses core codec, no target decls in header |
| dl698/fr_axdr.h | 100 | split | tag enum/types to core; selection decls stay |
| dl698/fr_axdr_codec.c | 438 | move | `dl698_core` A-XDR, exact code |
| dl698/fr_axdr_codec.h | 8 | delete | absorbed by component header |
| dl698/fr_report.c | 941 | keep+rewrite | report SM/policy |
| dl698/fr_report_frames.c | 296 | keep+rewrite | report frame policy |
| dl698/fr_report_frames.h | 31 | keep | adapter |
| dl698/legacy_message.h | 29 | delete | no references |
| dl698/nd_dl698_object_port.h | 60 | keep | stable contract, byte-for-byte |
| dl698/parameter_port.c | 21 | keep | adapter port helper |
| dl698/parameter_port.h | 37 | keep | adapter |
| dl698/record_capture_view.c | 112 | keep | domain capture view |
| dl698/record_capture_view.h | 14 | keep | adapter |
| dl698/report_encoder.c | 215 | move | `dl698_core` report wire builder |
| dl698/report_encoder.h | 35 | move | `dl698_core` |
| dl698/report_list.c | 117 | move | `dl698_core` wire list |
| dl698/report_list.h | 23 | move | `dl698_core` |
| dl698/report_policy.c | 89 | keep | report policy, not wire |
| dl698/report_policy.h | 35 | keep | adapter |
| dl698/report_retry.c | 140 | keep | already a step function |
| dl698/report_retry.h | 59 | keep | adapter |
| dl698/security_encoder.c | 35 | move | `dl698_core` MAC tail |
| dl698/security_encoder.h | 11 | move | `dl698_core` |
| dl698/security_mode_map.c | 223 | keep | const wire policy data, no dispatch |
| dl698/security_mode_map.h | 24 | keep | adapter |

## 3. A-XDR strategy

Moves: `fr_axdr_codec.c/.h` (438+8 lines) and the tag enum at
`fr_axdr.h:5-63`, unchanged function names and semantics. This is the only
adapter code already proved in isolation by CBMC. It has no context, port or
target dependency (`fr_axdr_codec.c:1-3` includes only its own header).

Stays: `fr_axdr.c` RSD/RCSD decode and record selection/packaging. It reads
`ctx->resource`/`ctx->record_storage` (`fr_axdr.c:818,845,876,1216,1271`) and
calls target selectors through `fr_698_get.c:324-330`. `fr_698_rx_remaining`
stays with the session context. Moving this file would force the protocol
component to depend on application ports and target symbols, which is exactly
what the ruling forbids.

Gate updates required by the move:

- `formal/cbmc/axdr_698_len.c:14`: include becomes
  `components/protocol/dl698_core/include/nd_dl698_wire.h`.
- `tools/check_formal.sh:106-111`: source path becomes
  `components/protocol/dl698_core/src/nd_dl698_axdr.c`; `-I "$ROOT"` stays.
  Expected property count 324 stays only if names and semantics are untouched.
  Do not rename in the move commit; rename, if wanted, is a separate commit
  that re-pins the count. There is no generated formal Makefile: this script
  is the invocation, the harness entry function stays `main` at
  `formal/cbmc/axdr_698_len.c:18`, and no `.cfg` file applies to CBMC.
- `docs/guides/verification.md:180-183`: path and wording.
  `check_formal_docs.py:55-58` inventories `formal/cbmc/*.c`, not source paths,
  so this is review-enforced accuracy, not a checker failure.
- `tools/conversion_baseline.txt:7`: path for the 8 `-Wconversion` warnings.
- `tests/unit/test_fr_axdr_codec.c:3` include; `tests/CMakeLists.txt:160`.
- EWP `targets/metering/stategrid_single/iar for arm/VG_DTZY.ewp:2318` source entry and
  the include-path group at `:360-361`; `firmware_sim_manifest.py` derives from
  the EWP, so the simulator follows automatically.
- `tools/public_struct_baseline.txt` has no entry for the codec's function-only
  header, so no public-struct baseline change for phase 1.

Frama-C needs no update. `formal/frama-c/byte_store_eva.c` proves
`components/storage/memory/byte_store.c` and `sector_store_eva.c` proves
`components/storage/memory/sector_store.c` (`tools/check_formal.sh:254-268`); neither
includes adapter headers and neither has a cfg file. Any diff touching
`formal/frama-c` in this phase is out of scope. TLA+ and Lean are also
untouched: `BlockTransfer.tla` models IDIS DLMS block transfer, not the 698
segment helpers, and the `.cfg` constants come from `EnergyPulse.cfg` and
`Snapshot.cfg`, not adapters. If phase 3 adds a frame-matcher CBMC harness, that
new `formal/cbmc/*.c` file must be listed in `verification.md` or
`check_formal_docs.py:55-58` fails, and its property count is measured then and
pinned in `check_formal.sh`.

Keep A-XDR in place? Accepted only as the fallback if the policy change is
refused. In place it keeps the gate, the proof path, the EWP and the manifests
untouched, but it also keeps the only proved wire module reachable only through
a 9,432-line adapter and leaves the three CRC copies in place. That is
candidate A, and it is the honest choice when the policy change has no owner.

## 4. Port adaptation

- Both port headers stay byte-for-byte; no ninth object method. New
  capabilities get small consumer-defined ports owned by the adapter, bound once
  in the composition root:
  - `nd_dl698_record_port_t` replaces the `GET_record_sel_*` bypass
    (`fr_698_get.c:324-330`, declarations `fr_698.h:471-473`). Request is the
    existing `rsd_info_t` plus OAD and buffer/capacity; the target root
    implements it by forwarding to the existing selectors.
  - `nd_dl645_auth_port_t` replaces the raw `password_index` callback
    (`fr_645_context.h:74`, used at `fr_645.c:117`, bound at
    `stategrid_meter_entry.c:205,722`). One method, `void *ctx`.
  - `nd_dl645_report_port_t` replaces `report_push_data_judge`
    (`fr_645.c:630`), which currently receives `instance`, not the port
    context, and writes into the adapter's APDU buffer from the target
    (`targets/metering/stategrid_single/app/adapters/fr_645_report.c:769`). New shape:
    `int append(void *ctx, uint8_t *buf, uint16_t capacity, uint8_t channel)`.
- OAD/OI stay in adapters. The 698 port request carries `oad`/`oid`
  (`nd_dl698_object_port.h:17-32`); the target root switches on `oid`. OAD
  never crosses into `components/protocol`.
- Remove `nd_get`/`nd_set`/`nd_action` and `fr_698_comm.*` only after every
  OIA1 class has a port method. Today GET 0x2/0x4 still fall back
  (`fr_698_get.c:92-107`), and SET falls back at `fr_698_set.c:95-115`. Add
  those classes, then delete the macros (`fr_698_comm.h:5-10`), the fallback
  branches and the `resource_map_698` registration (`stategrid_meter_entry.c:887`).
  `fr_698_action.c` is already dead; the `fr_698_action` macro is `nd_action`.
- No key lookup tables. Adapters keep explicit switches on OIA1/action
  (`fr_698_get.c:65-89`, `fr_645.c:379-586`); targets keep explicit switches
  on OID/action. The `security_mode_map` tables are const wire-policy data, not
  handler dispatch, and stay.
- Components must not depend on targets. The cores include only
  `components/core/*`; `check_components.py:37` enforces that protocol may not
  include application, infra, platform or product. Target symbols used only by adapters
  (ESAM, `nd_mb_*`, report hooks) remain a recorded residual until their own
  ports land; they never move into a component.

## 5. Phased migration

Every phase is independently landable and behavior-identical; evidence is
`./ci.sh`, `host:strict`, `host:sim-san`, the stategrid acceptance suite, and a
corpus diff (226 runs / 2,413 artifacts, byte-identical except `trace.txt`).

- P0, risk and policy, no wire change (estimate 2-3 dev-days). (a) The
  standalone `FORBIDDEN` review: `tools/checks/check_components.py:36`, a positive
  self-check case for application→protocol, and docs `architecture.md:40,45`
  and `placement-seam.md:65`. (b) Fix the `remain_size` UB in
  `targets/metering/stategrid_single/app/events/legacy/gs_record.c:705`: the local is
  passed uninitialized and dereferenced at `:689`; initialize it to
  `sizeof(data_buff)` or change `read_record_capture` to take a capacity.
  Evidence: focused unit test plus `host:strict` and corpus. (c) Record the
  display OAD decision: `display_id_to_oad`/`display_oad_to_id`
  (`display.c:426,489`) stay in the target; `mapper_698`
  (`get_f_Other.c:254,300`, `action_f_Other.c:1070`) keeps calling them; they
  do not move to `dl698_core`, because they carry display-key semantics, not
  wire semantics. No code change.
- P1, `dl698_core` + A-XDR (estimate 3-4 dev-days). Create the manifest and
  header, move the codec and tag enum, wire tests/EWP/product/CBMC/baseline as
  in §3. Risk: proof path and product-caller surface. Evidence: CBMC 324 and
  corpus.
- P2, `dl645_core` pure helpers (estimate 5-7 dev-days). Move
  address/data/password as-is; rewrite matcher/pack over
  `nd_dl645_frame_state_t`; update `tests/CMakeLists.txt:151-155` and EWP
  `:2212-2227`. Risk: 13 of the 17 control codes have no acceptance case (the
  inventory lists them), so unit tests carry most of the evidence.
- P3, 698 frame/segment core (estimate 8-10 dev-days). Collapse the three CRC
  copies (`fr_698_matcher.c:6`, `fr_698_pack.c:8`, `fr_698_frame.c:22`), move
  address/timetag/pack/segment helpers and scramble, keep TX/RX orchestration
  in the adapter. This is the highest wire-drift risk; corpus is the gate.
- P4, adapter engines and residual ports (estimate 10-12 dev-days). Explicit
  session/connect/report/segment/password state machines; the three new ports;
  remove the `nd_get` chain, `resource_map_698`, duplicate `break`
  (`fr_645.c:569-570`), the 0x12 bypass (`fr_645.c:337,420`) and the 16-bit
  aliasing; keep the object port headers unchanged. Risk: composition-root
  behavior and the report append channel.
- P5, delete dead code and seams (estimate 3-4 dev-days).
  `fr_698_action.c`, `fr_698_client.c` (and `tests/CMakeLists.txt:344`),
  `legacy_message.h`, `fr698_inital`, dead extern contexts and declarations.
  Target `CommTab`/`resource_map_698` retirement is a dependency outside this
  rewrite; list it, do not claim it.

## 6. Line accounting and effort

All numbers below are estimates; only the "today" column is measured.

| Phase | adapters `.c` | protocol `.c` |
|---|---:|---:|
| today | 9,432 | 821 |
| P1 | 8,994 | 1,259 |
| P2 | 8,691 | 1,562 |
| P3 | ~7,990 | ~2,260 |
| P4 | ~7,750 | ~2,260 |
| P5 | ~7,400 | ~2,260 |

Projected final: adapters 7,200-7,600 `.c`; protocol 2,200-2,400 `.c`
(including DLMS 821). Total repository `.c` falls by roughly 1,000-1,500
because dead files and duplicated CRC/helpers disappear. Effort 31-40
dev-days total. ROM delta estimated -0.3 to +0.5 KiB: code motion is
near-neutral, CRC dedup and dead-code deletion help, value-state functions may
add a little. IDIS's 103 KiB budget is untouched because no IDIS product
selects the adapters; stategrid ROM is measured every phase through
`check-firmware-link.py` and the `[target:rom]` line.

## 7. Tradeoffs vs candidate A and risks

Candidate A (everything stays in adapters) costs no policy review, no proof
path move, no manifest/EWP/product wiring and a smaller diff; its behavior
risk is lower. It keeps protocol codecs entangled with session and port policy,
keeps three CRC copies, and keeps target declarations and wire structs in
adapter public headers. Candidate B buys separable unit/proof boundaries,
one CRC implementation, and cleaner adapter headers; it buys little reuse
today because only one firmware product selects these adapters, and it does
not move the report/connect engines either. B is worth doing only if the
application→protocol policy change is accepted on architecture grounds; the
line metric alone does not justify it.

Risks: formal-proof churn (path-only if names are preserved; a new harness
needs a measured pin), component-manifest cost (2 manifests, 2 product
entries, EWP include and source entries, CMake test lists, conversion and
public-struct baselines), the product-caller gate (every public core function
needs a firmware caller in the same closure, so test-only helpers must stay
static), ROM/link measurement, the layer-gate denial (fallback: services
placement or A), and the 645 corpus gap, which makes the 645 helper move rely
on unit tests rather than end-to-end acceptance.
