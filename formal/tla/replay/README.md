# TLA+ trace conformance replay

`replay.py` turns each `*Trace.tla` boundary scenario into executable evidence
that the production C still matches the model:

1. TLC model-checks the base module and explores the deterministic boundary
   scenario in the trace module. The terminal state violates `Boundary`, so
   TLC exports every state and action with `-dumpTrace json`.
2. The script compiles a small C adapter against the production sources.
3. The adapter executes the same action sequence and prints the
   consumer-visible observation after each step. The script compares every
   step with the projection of the TLA+ state.
4. The script rebuilds one adapter with a concrete production C bug and
   requires the same trace to fail.

Run it through `tools/check_formal.sh` (the gate calls it when Java and
`tla2tools.jar` are available) or directly:

```sh
tools/checks/check_tla_replay.sh --tla-jar=/path/to/tla2tools.jar
```

No trace, binary or build directory is committed; all artifacts live under
`/tmp/hfp-tla-replay` unless `--build-dir` is given.

## Coverage

| Trace module | Production C | Projection |
| --- | --- | --- |
| `PowerSleepTrace.tla` | `domains/common/power_fsm.c` | state, active mask, ring flag, effects, wakeup reasons |
| `SnapshotTrace.tla` | `components/storage/engine/pulse_snapshot.c` | reboot scan status/generation/value after every write stage |
| `EnergyPulseTrace.tla` | `components/storage/engine/pulse_store.c` | base blob generation/counts, journal replay counts, attach status |

`EnergyPulseTrace` commits at the public API boundary: `nd_pulse_store_commit`
performs the base write, journal erase and both headers inside one call, so the
wrapper's `ApiCommit` composes those model steps. Appends, crashes and attaches
stay at the base module's granularity.

## Injected mutants

Each model rebuilds with one production bug and the replay must fail:

- `power_fsm.c`: DEEP_SLEEP becomes RUN_LOW_POWER.
- `pulse_snapshot.c`: the record CRC is not verified.
- `pulse_store.c`: lane flush programs `0xFF` instead of the shadow byte.

## Not replayed

- `BlockTransfer.tla` has no production C implementation;
  `docs/idis-block-transfer.md` records it as unimplemented. Adding protocol
  code is not part of this verification unit.
- `ProfileGet.tla` models the two passes of one `nd_ic_profile_generic_get`
  call. The production class has no per-pass seam; the race is covered by
  `targets/metering/idis_single/tests/unit/test_idis_profile_path.c`, not by
  trace replay. See ADR-0007.
