--------------------------- MODULE PowerSleepTrace ---------------------------
(***************************************************************************)
(* A boundary trace for the power-sleep trace conformance replay.            *)
(*                                                                          *)
(* The base PowerSleep module is model-checked separately with its full      *)
(* nondeterministic Next. This module fixes one boundary scenario, tags each *)
(* transition with the action name, and makes the terminal step violate the *)
(* Boundary invariant so TLC exports the exact state sequence with           *)
(* -dumpTrace json. formal/tla/replay/replay.py replays the trace against    *)
(* domains/common/power_fsm.c.                                               *)
(*                                                                          *)
(* The brownout segment covers both latched edges: an AC restore while the   *)
(* delta is pending must not leave BROWNOUT_SAVING, and an LVD clear before *)
(* the commit must still drain once the commit lands. The tail repeats the  *)
(* brownout without any AC restore, so the LVD-cleared commit must land in  *)
(* RUN_LOW_POWER (the drain branch), not RUN_FULL.                          *)
(***************************************************************************)
EXTENDS PowerSleep

VARIABLES step, action
vars2 == <<step, action, state, active, ringEmpty, deltaPending,
          lvdActive, acRestored>>

Init2 == Init /\ step = 0 /\ action = "Init"

Scenario ==
    CASE step = 0 ->
             (PostEvent /\ step' = 1 /\ action' = "PostEvent")
      [] step = 1 ->
             (JobStart("storage") /\ step' = 2 /\ action' = "JobStart")
      [] step = 2 ->
             (SleepRequest /\ step' = 3 /\ action' = "SleepRequest")
      [] step = 3 ->
             (JobEnd("storage") /\ step' = 4 /\ action' = "JobEnd")
      [] step = 4 ->
             (SleepRequest /\ step' = 5 /\ action' = "SleepRequest")
      [] step = 5 ->
             (PollEvent /\ step' = 6 /\ action' = "PollEvent")
      [] step = 6 ->
             (SleepRequest /\ step' = 7 /\ action' = "SleepRequest")
      [] step = 7 ->
             (JobStart("esam") /\ step' = 8 /\ action' = "JobStart")
      [] step = 8 ->
             (SleepRequest /\ step' = 9 /\ action' = "SleepRequest")
      [] step = 9 ->
             (JobEnd("esam") /\ step' = 10 /\ action' = "JobEnd")
      [] step = 10 ->
             (Brownout /\ step' = 11 /\ action' = "Brownout")
      [] step = 11 ->
             (SleepRequest /\ step' = 12 /\ action' = "SleepRequest")
      [] step = 12 ->
             (AcRestore /\ step' = 13 /\ action' = "AcRestore")
      [] step = 13 ->
             (LvdCleared /\ step' = 14 /\ action' = "LvdCleared")
      [] step = 14 ->
             (DeltaCommitted /\ step' = 15 /\ action' = "DeltaCommitted")
      [] step = 15 ->
             (AcRestore /\ step' = 16 /\ action' = "AcRestore")
      [] step = 16 ->
             (SleepRequest /\ step' = 17 /\ action' = "SleepRequest")
      [] step = 17 ->
             (Brownout /\ step' = 18 /\ action' = "Brownout")
      [] step = 18 ->
             (LvdCleared /\ step' = 19 /\ action' = "LvdCleared")
      [] step = 19 ->
             (DeltaCommitted /\ step' = 20 /\ action' = "DeltaCommitted")
      [] OTHER -> UNCHANGED vars2

Next2 == Scenario
Spec2 == Init2 /\ [][Next2]_vars2

\* The trace ends one step after the last scenario transition.
Boundary == step < 20
=============================================================================
