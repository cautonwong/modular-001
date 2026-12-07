--------------------------- MODULE SnapshotTrace ----------------------------
(***************************************************************************)
(* A boundary trace for the dual-slot energy snapshot replay.                *)
(*                                                                          *)
(* One complete generation, then a second generation whose blob write tears, *)
(* a reboot, and a clean retry of generation 2. The terminal step violates   *)
(* Boundary so TLC exports the trace with -dumpTrace json; replay.py maps    *)
(* every write stage to a program-limited nd_pulse_snapshot commit and       *)
(* compares the consumer-visible scan after each step.                       *)
(***************************************************************************)
EXTENDS Snapshot

VARIABLES step, action
vars2 == <<step, action, slot, pending, lastCommitted, writeStage, crashed,
          recovered, recoveredValue>>

Init2 == Init /\ step = 0 /\ action = "Init"

Scenario ==
    CASE step = 0 ->
             (Start(1) /\ step' = 1 /\ action' = "Start")
      [] step = 1 ->
             (WriteHeader(1, TRUE) /\ step' = 2 /\ action' = "WriteHeader")
      [] step = 2 ->
             (WriteBlob(1, TRUE) /\ step' = 3 /\ action' = "WriteBlob")
      [] step = 3 ->
             (WriteCrc(1, TRUE) /\ step' = 4 /\ action' = "WriteCrc")
      [] step = 4 ->
             (Finish(1) /\ step' = 5 /\ action' = "Finish")
      [] step = 5 ->
             (Start(2) /\ step' = 6 /\ action' = "Start")
      [] step = 6 ->
             (WriteHeader(2, TRUE) /\ step' = 7 /\ action' = "WriteHeader")
      [] step = 7 ->
             (WriteBlob(2, FALSE) /\ step' = 8 /\ action' = "WriteBlob")
      [] step = 8 ->
             (Crash /\ step' = 9 /\ action' = "Crash")
      [] step = 9 ->
             (Resume /\ step' = 10 /\ action' = "Resume")
      [] step = 10 ->
             (Start(2) /\ step' = 11 /\ action' = "Start")
      [] step = 11 ->
             (WriteHeader(2, TRUE) /\ step' = 12 /\ action' = "WriteHeader")
      [] step = 12 ->
             (WriteBlob(2, TRUE) /\ step' = 13 /\ action' = "WriteBlob")
      [] step = 13 ->
             (WriteCrc(2, TRUE) /\ step' = 14 /\ action' = "WriteCrc")
      [] step = 14 ->
             (Finish(2) /\ step' = 15 /\ action' = "Finish")
      [] OTHER -> UNCHANGED vars2

Next2 == Scenario
Spec2 == Init2 /\ [][Next2]_vars2

Boundary == step < 15
=============================================================================
