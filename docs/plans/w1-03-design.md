# W1-03 design: non-blocking RTC core, async storage/ESAM, power FSM, active mask, timebase

Unit: `W1-03`. Branch: `feat/w1-03-rtc-async-power-clock-core`, base
`main@28dcb555`. This note restates the spec against the live tree. It records
the runtime model only; protocol and persistence bytes are unchanged.

## 1. Business rules

1. One zero-OS RTC event core. `domains/common/spsc_ring.{h,c}` is a fixed
   capacity, caller-storage SPSC ring. `domains/common/rtc_event.{h,c}` owns
   three rings, one per strict priority tier: P0 `BROWNOUT/PULSE/CSS/
   CLOCK_FAULT`, P1 `LPTIM_TICK/IO_DONE/NPU_DONE/IPC`, P2 `RX_FRAME/UI`.
   `nd_rtc_poll_once()` fetches and dispatches exactly one highest-priority
   event; the target wrapper is `app_poll_once()`. No OS header and no
   blocking loop is in `domains/`.
2. Async storage and ESAM. The blocking waits are replaced by caller-driven
   step machines with an explicit state enum:
   - EEPROM page write/verify: `infra/drivers/storage/eeprom/eeprom.c:27`
     (`while (done < len)` verify), `:50` (`while (len > 0)` page loop), and
     the 3 ms wait at `:114`.
   - NOR page program/verify/erase: `infra/drivers/storage/mx25l3206e/
     mx25l3206e.c:79` (status poll loop), `:141` (verify loop), `:167` (write
     loop), `:216` (erase loop).
   - Block erase chunk loop: `infra/drivers/storage/block/block_ops.c:41`.
   - ESAM reply busy-wait: `infra/drivers/security/esam/esam.c:119`.
   The machines are `IDLE -> CMD -> WAIT_BUSY -> PROGRAM -> VERIFY -> DONE`,
   driven by `LPTIM_TICK` or a completion event, with wrap-safe deadlines.
   Timeout or bus error aborts the job and reports failure (fail closed).
   The synchronous entry points survive only for callers whose asynchronous
   migration is outside this unit; they run the same state machine and never
   add a second implementation.
3. Power FSM and sleep voting. `domains/common/power_fsm.{h,c}` is the only
   power state owner: `RUN_FULL`, `RUN_LOW_POWER`, `BROWNOUT_SAVING`,
   `DEEP_SLEEP`; latched `wakeup_reason_t`; 32-bit `active_mask`; a
   `step(state, event) -> effects` transition. Sleep is granted only when
   `active_mask == 0`, every event ring is empty, and no brownout commit is
   pending. `BROWNOUT` preempts every state, gates non-essential domains and
   requests the delta commit. The IDIS baremetal flags at
   `targets/metering/idis_single/app/main.c:104` (`power_failed`) and `:109`
   (`relay_feedback_pending`) move behind the FSM / an explicit enum.
   Existing power transitions: `main.c:629-639`; relay feedback:
   `main.c:678-693`; WFI loop: `main.c:740-748`. State Grid transitions:
   `targets/metering/stategrid_single/app/stategrid_meter_entry.c:640` (`power_tick`),
   `:796` (`lowpower_tick`), `:838` (`sleep_tick`), main loop `:1183-1201`.
   The FreeRTOS worker hack is `targets/metering/idis_single/app/freertos.c:
   12-16` (worker priority = app + 1) with the rationale in
   `docs/adr/0004-rtos-thread-model.md:17-21,52-54`. ADR-0005 supersedes that
   model.
4. Monotonic timebase. `domains/common/clock_timebase.{h,c}` derives a
   monotonic 64-bit tick count from a 32-bit (24-bit usable) LSE-backed
   counter. A source change (LSE -> RC) is reported once so the caller emits
   `EVT_CLOCK_FAULT`; the tick count never decreases across a stopped counter
   (simulated Deep Sleep), a DFS profile switch, or a wall-clock adjustment.
   The v85xxp adapter reads `RTC->WKUCNTR` (32.768 kHz, `target.h:227`).
5. Brownout delta. `domains/common/brownout_delta.{h,c}` defines the exact
   128-byte two-tier record and CRC validation. Board configuration owns
   `BOARD_HOLDUP_MS` and `BOARD_EEPROM_PAGE_WRITE_MS`; a compile-time assert
   enforces `MAX_BROWNOUT_WRITE_MS <= BOARD_HOLDUP_MS / 2`. Two slots are
   validated independently; a torn slot is rejected and the other valid slot
   is selected by generation sequence.

## 2. Invariants

1. `sizeof(brownout_delta_t) == 128`, every listed field at its exact offset,
   `MAX_BROWNOUT_WRITE_MS <= BOARD_HOLDUP_MS / 2`.
2. No polling loop in the async FSM steps: one step performs at most one bus
   transaction or one timeout check. The compatibility wrappers are the only
   synchronous callers.
3. `active_mask != 0` or a non-empty ring forbids `DEEP_SLEEP` / `__WFI` /
   tickless entry; the rejection is unit-tested and modelled in
   `formal/tla/PowerSleep.tla`.
4. The monotonic tick count never decreases across sleep, DFS, or wall-clock
   jump.
5. The SPSC ring never reports an element it did not receive, never overwrites
   an unread element, and never reads outside caller storage.

## 3. Observable outputs

- `host:strict` tests for the ring, event tiers, power FSM/active mask,
  async storage/ESAM FSMs (including a mid-erase brownout abort), timebase
  continuity, and brownout tear recovery.
- CBMC `formal/cbmc/spsc_ring.c` and `formal/cbmc/brownout_delta.c`, pinned
  property counts in `tools/check_formal.sh`, plus mutation negatives.
- TLA+ `formal/tla/PowerSleep.tla` + `.cfg`, registered in
  `tools/check_formal.sh`; TLC runs when the jar and Java are present.
- `tools/checks/check-arm.sh`, `host:sim-san` firmware_sim and
  firmware_acceptance, and the fast gates listed in the unit brief.

## 4. Non-goals

- Not collapsing the two IDIS target directories (W2-01a).
- Not implementing dual-core AMP IPC or NPU drivers (W3-02, W3-03).
- No protocol or persistence byte changes.
- No HIL or real-silicon claim; no current measurement.

## 5. Integration map (live code)

| Production seam | Current behaviour | W1-03 change |
| --- | --- | --- |
| `infra/drivers/storage/eeprom/eeprom.c:27,50,114` | verify/page loops + `delay_us(3000)` | `nd_eeprom_write_async_t` step machine; sync wrapper drives it |
| `infra/drivers/storage/mx25l3206e/mx25l3206e.c:79,141,167,216` | status/verify/write/erase loops | `nd_mx25l3206e_async_t` step machine with deadline; sync wrapper drives it |
| `infra/drivers/storage/block/block_ops.c:41` | chunked erase loop of sync writes | block erase remains the compatibility path; async users call the EEPROM/NOR machines directly |
| `infra/drivers/security/esam/esam.c:119` | reply busy-wait with `delay_us` | `nd_esam_async_t` byte-step machine; sync wrapper drives it |
| `targets/metering/idis_single/app/main.c:104,109,629-693,740-748` | `power_failed` / `relay_feedback_pending`, WFI loop | `nd_power_fsm_t` + relay enum; `app_poll_once()` in the loop |
| `targets/metering/idis_single/app/baremetal.c:14-18` | SysTick increments seconds | SysTick posts `EVT_LPTIM_TICK` |
| `targets/metering/idis_single/board/board_transport.c:47-77` | `__WFI` wait loop | unchanged transport, callers now step FSMs (transports still used by sync wrappers) |
| `targets/metering/idis_single/app/freertos.c:12-16,40-52` | worker above app for atomicity | worker moved to equal `APP_TASK_PRIORITY`; with time slicing off it runs only while app blocks, so the higher-priority hack is gone (ADR-0005) |
| `targets/metering/stategrid_single/app/stategrid_meter_entry.c:640,796,838,1183` | AC flag + `cpu_sleep_manage` | power FSM events/effects; sleep gate checks mask/rings |
| `targets/metering/stategrid_single/board/board_{eeprom,flash,esam}.c` | synchronous drivers | unchanged board glue; async machines are driven from the app core |
| `domains/common/clock.c` | calendar only | no change; new `clock_timebase.c` is the elapsed-time contract |
| `docs/design/freertos-thread-model.md` | ADR-0004 constants | updated only where constants change; otherwise ADR-0005 records supersession |

## 6. Cortex-M0 atomic decision

`arm-none-eabi-gcc 14.3` with `-mcpu=cortex-m0 -mthumb -Os` lowers
`__atomic_load_n(..., __ATOMIC_ACQUIRE)` and `__atomic_store_n(...,
__ATOMIC_RELEASE)` to `ldr`/`str` plus `dmb ish`. `dmb` is an ARMv7-M
instruction and is not available on ARMv6-M (Cortex-M0). Using the C11 atomic
builtins on the target would therefore either fault or require a libatomic
libcall, which is forbidden in domain code. `spsc_ring.c` uses the same
single-core ISR-producer/main-consumer scheme already used by
`infra/soc/v85xxp/v8500/time_link.c:11-35`: save `PRIMASK`, `cpsid i`, touch
indices, restore `PRIMASK`, with compiler barriers. Host builds use the C11
atomics. The public contract (one producer, one consumer, no overwrite) is the
same and is checked by the CBMC harness.

## 7. Deviations and blockers recorded at hand-off

1. **Legacy synchronous store callers.** The EEPROM, NOR and ESAM step
   machines exist and are tested, and the IDIS brownout delta commit is
   non-blocking. `nd_store`, `nd_sector_store` and the stategrid ESAM request
   path still call the compatibility wrappers, which drive the same machine to
   completion and therefore still block. The "no busy-wait in every production
   path" invariant is not fully met; completing it needs an async snapshot
   store engine and is outside this unit. `block_ops.c:41` is unchanged for
   the same reason.
2. **ROM.** Base `28dcb555` IDIS POLL image is 85,104 B; the candidate is
   87,732 B (+2,628 B). The hard 103 KiB (105,472 B) limit is met with 17,740 B
   headroom, but `tools/check_elf_budgets.py`'s W0-02 ceiling (85,104 B) is
   exceeded. No ceiling or baseline was raised. IRQ lane: 88,072 B.
3. **FreeRTOS twin build.** The FreeRTOS 11.3.3 checkout is absent from this
   worktree, so `targets/metering/idis_single` could not be compiled. The
   priority change and the checker/doc pins were updated and
   `check:rtos-model` passes.
4. **IDIS host runner under ASan.** `idis_host_runner` crashes in
   `nd_ic_clock_get` (`state->port->read`) under the sim-san build. Base
   `28dcb555` reproduces the same crash, so it is not a W1-03 regression.
   `firmware_sim` and `firmware_acceptance` (the required clean verdicts) pass.
5. **Measurement limits.** No HIL, current, wake-latency or WCET measurement
   was made. The 2 ms `app_poll_once` bound is a design constraint, not a
   measured number. The State Grid target has no in-repo ARM image; its
   firmware_sim and legacy build path are the available evidence.
