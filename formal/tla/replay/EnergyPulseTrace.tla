------------------------- MODULE EnergyPulseTrace ---------------------------
(***************************************************************************)
(* A boundary trace for the energy pulse journal replay.                     *)
(*                                                                          *)
(* The base EnergyPulse module models every media write as its own action.   *)
(* nd_pulse_store_commit performs the base write, the journal erase and both *)
(* journal headers inside one call, so this wrapper uses one ApiCommit       *)
(* transition that composes those steps and exposes the public-API boundary  *)
(* the C implementation actually has. Appends and crashes below that         *)
(* granularity keep the base actions.                                        *)
(*                                                                          *)
(* Capacity=8 matches the C lane geometry (lane_bytes * 8); the base cfg     *)
(* uses Capacity=2 only to keep the full crash graph small.                  *)
(***************************************************************************)
EXTENDS EnergyPulse

VARIABLES step, action
vars2 == <<step, action, phase, gen, cursor, pending, tariff, marker_count,
          marker_pending, erased, hdr, bits, markers, base, attempted,
          accepted, run_accepted, highest>>

Init2 == Init /\ step = 0 /\ action = "Init"

\* One public commit call: write the next base generation with the cumulative
\* accepted counts, then rebuild the journal at that generation.
ApiCommit(g) ==
    /\ phase # "DETACHED"
    /\ g = gen + 1
    /\ gen < MaxGen
    /\ BaseUsable
    /\ base' = [base EXCEPT
                   ![SlotOf(g)] = [kind |-> "valid", generation |-> g,
                                   counts |-> accepted]]
    /\ gen' = g
    /\ highest' = g
    /\ hdr' = [i \in Lanes |-> g]
    /\ bits' = [d \in Dirs |-> {}]
    /\ markers' = [i \in 1..Markers |-> BlankMarker]
    /\ cursor' = ZeroCursors
    /\ pending' = ZeroCursors
    /\ tariff' = 0
    /\ marker_count' = 0
    /\ marker_pending' = FALSE
    /\ erased' = FALSE
    /\ run_accepted' = ZeroCounts
    /\ phase' = "ACTIVE"
    /\ UNCHANGED <<attempted, accepted>>

\* A tariff change whose new bit stays buffered: the marker is written, the
\* pulse is not durable yet, and the run stays ACTIVE.
ApiAppendAcross(d, t) ==
    /\ AppendAcross(d, t)
    /\ phase' = "ACTIVE"
    /\ pending'[d] = pending[d] + 1

\* A same-tariff append that reaches the granularity and programs the run.
ApiAppendSameProgrammed(d) ==
    /\ AppendSame(d, tariff)
    /\ phase' = "ACTIVE"
    /\ pending'[d] = 0

Scenario ==
    CASE step = 0 ->
             (Attach /\ step' = 1 /\ action' = "Attach")
      [] step = 1 ->
             (ApiCommit(1) /\ step' = 2 /\ action' = "Commit")
      [] step = 2 ->
             (ApiAppendAcross(0, 1) /\ step' = 3 /\ action' = "AppendAcross")
      [] step = 3 ->
             (ApiAppendSameProgrammed(0) /\ step' = 4
              /\ action' = "AppendSame")
      [] step = 4 ->
             (Crash /\ step' = 5 /\ action' = "Crash")
      [] step = 5 ->
             (Attach /\ step' = 6 /\ action' = "Attach")
      [] step = 6 ->
             (ApiCommit(2) /\ step' = 7 /\ action' = "Commit")
      [] step = 7 ->
             (ApiAppendAcross(1, 1) /\ step' = 8 /\ action' = "AppendAcross")
      [] step = 8 ->
             (Crash /\ step' = 9 /\ action' = "Crash")
      [] step = 9 ->
             (Attach /\ step' = 10 /\ action' = "Attach")
      [] OTHER -> UNCHANGED vars2

Next2 == Scenario
Spec2 == Init2 /\ [][Next2]_vars2

Boundary == step < 10
=============================================================================
