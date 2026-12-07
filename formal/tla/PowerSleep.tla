--------------------------- MODULE PowerSleep ----------------------------
(***************************************************************************)
(* An abstract model of the W1-03 power rules: only an empty event ring and *)
(* a zero active mask may enter DEEP_SLEEP; any job start, event post or    *)
(* brownout wakes or blocks sleep; a brownout always preempts into         *)
(* BROWNOUT_SAVING with a pending delta.                                   *)
(*                                                                         *)
(* Invariants checked by TLC:                                              *)
(*   SleepGate      active /= {} => state /= "DEEP_SLEEP"                  *)
(*   DeepSleepGate  state = "DEEP_SLEEP" => active = {} /\ ringEmpty        *)
(*                                       /\ ~deltaPending                  *)
(*   BrownoutPreempts deltaPending => state = "BROWNOUT_SAVING"            *)
(***************************************************************************)
EXTENDS Naturals, TLC

CONSTANTS Jobs

VARIABLES state, active, ringEmpty, deltaPending

vars == <<state, active, ringEmpty, deltaPending>>

Running == {"RUN_FULL", "RUN_LOW_POWER"}

Init ==
    /\ state = "RUN_FULL"
    /\ active = {}
    /\ ringEmpty = TRUE
    /\ deltaPending = FALSE

PostEvent ==
    /\ IF state = "DEEP_SLEEP"
       THEN state' = "RUN_LOW_POWER"
       ELSE state' = state
    /\ ringEmpty' = FALSE
    /\ UNCHANGED <<active, deltaPending>>

PollEvent ==
    /\ ringEmpty = FALSE
    /\ IF state = "DEEP_SLEEP"
       THEN state' = "RUN_LOW_POWER"
       ELSE state' = state
    /\ ringEmpty' = TRUE
    /\ UNCHANGED <<active, deltaPending>>

JobStart(j) ==
    /\ j \in Jobs
    /\ active' = active \cup {j}
    /\ IF state = "DEEP_SLEEP"
       THEN state' = "RUN_LOW_POWER"
       ELSE state' = state
    /\ UNCHANGED <<ringEmpty, deltaPending>>

JobEnd(j) ==
    /\ j \in Jobs
    /\ active' = active \ {j}
    /\ UNCHANGED <<state, ringEmpty, deltaPending>>

SleepRequest ==
    /\ IF active = {} /\ ringEmpty /\ ~deltaPending /\ state \in Running
       THEN state' = "DEEP_SLEEP"
       ELSE state' = state
    /\ UNCHANGED <<active, ringEmpty, deltaPending>>

Brownout ==
    /\ state' = "BROWNOUT_SAVING"
    /\ deltaPending' = TRUE
    /\ UNCHANGED <<active, ringEmpty>>

DeltaCommitted ==
    /\ deltaPending = TRUE
    /\ deltaPending' = FALSE
    /\ UNCHANGED <<state, active, ringEmpty>>

AcRestore ==
    /\ ~deltaPending
    /\ state' = "RUN_FULL"
    /\ UNCHANGED <<active, ringEmpty, deltaPending>>

Next ==
    \/ PostEvent
    \/ PollEvent
    \/ SleepRequest
    \/ Brownout
    \/ DeltaCommitted
    \/ AcRestore
    \/ \E j \in Jobs : JobStart(j) \/ JobEnd(j)

SleepGate == active /= {} => state /= "DEEP_SLEEP"
DeepSleepGate ==
    state = "DEEP_SLEEP" => active = {} /\ ringEmpty /\ ~deltaPending
BrownoutPreempts == deltaPending => state = "BROWNOUT_SAVING"

Inv == SleepGate /\ DeepSleepGate /\ BrownoutPreempts
=============================================================================
