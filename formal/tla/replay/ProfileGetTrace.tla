--------------------------- MODULE ProfileGetTrace ---------------------------
(***************************************************************************)
(* A boundary trace for the profile GET two-pass conformance replay.        *)
(*                                                                          *)
(* The base ProfileGet module is model-checked separately with its full     *)
(* nondeterministic Next. This module fixes the LegacyConcurrentSpec         *)
(* counterexample: one record is appended while mode = "counted", between   *)
(* the two passes. The snapshot keeps the response at one row; the terminal  *)
(* step violates Boundary, so TLC exports the state sequence with            *)
(* -dumpTrace json. formal/tla/replay/replay.py replays it against the real  *)
(* nd_profile_store.c and nd_ic_profile_generic.c cursor seam.               *)
(***************************************************************************)
EXTENDS ProfileGet

VARIABLES step, action, arg
vars2 == <<step, action, arg, slots, seqs, head, entries, next_sequence,
          mode, cursor, span, snap_head, snap_entries, snap_next, count,
          emitted>>

Init2 == Init /\ step = 0 /\ action = "Init" /\ arg = 0

Scenario ==
    CASE step = 0 ->
             (AppendRecord(1) /\ step' = 1 /\ action' = "AppendRecord"
              /\ arg' = 1)
      [] step = 1 ->
             (Start /\ step' = 2 /\ action' = "Start" /\ arg' = 0)
      [] step = 2 ->
             (CountStep /\ step' = 3 /\ action' = "CountStep" /\ arg' = 0)
      [] step = 3 ->
             (CountDone /\ step' = 4 /\ action' = "CountDone" /\ arg' = 0)
      [] step = 4 ->
             (AppendRecord(2) /\ step' = 5 /\ action' = "AppendRecord"
              /\ arg' = 2)
      [] step = 5 ->
             (EmitStart /\ step' = 6 /\ action' = "EmitStart" /\ arg' = 0)
      [] step = 6 ->
             (EmitStep /\ step' = 7 /\ action' = "EmitStep" /\ arg' = 0)
      [] step = 7 ->
             (EmitDone /\ step' = 8 /\ action' = "EmitDone" /\ arg' = 0)
      [] OTHER -> UNCHANGED vars2

Next2 == Scenario
Spec2 == Init2 /\ [][Next2]_vars2

\* The trace ends one step after the emit pass completes.
Boundary == step < 8
=============================================================================
