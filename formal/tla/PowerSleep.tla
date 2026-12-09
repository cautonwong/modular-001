--------------------------- MODULE PowerSleep ----------------------------
(***************************************************************************)
(* An abstract model of the W1-03 power rules: only an empty event ring and *)
(* a zero active mask may enter DEEP_SLEEP; any job start, event post or    *)
(* brownout wakes or blocks sleep; a brownout always preempts into          *)
(* BROWNOUT_SAVING with a pending delta, and the FSM leaves it only once    *)
(* the delta is committed (BrownoutPreempts). An AC restore or an LVD clear *)
(* that arrives while the delta is still pending is latched and applied     *)
(* when the commit completes, so neither ordering can wedge the state.     *)
(*                                                                         *)
(* Invariants checked by TLC:                                              *)
(*   SleepGate      active /= {} => state /= "DEEP_SLEEP"                  *)
(*   DeepSleepGate  state = "DEEP_SLEEP" => active = {} /\ ringEmpty       *)
(*                                       /\ ~deltaPending                  *)
(*   BrownoutPreempts deltaPending => state = "BROWNOUT_SAVING"            *)
(*   BrownoutDrain  state = "BROWNOUT_SAVING" /\ ~deltaPending             *)
(*                    => lvdActive \/ acRestored                           *)
(*   NoPrematureExitWithoutAc  state = "RUN_FULL" /\ lvdActive             *)
(*                               => acRestored                             *)
(*                                                                         *)
(* Brownout clears acRestored so an AC restore that happened before the    *)
(* brownout cannot leave the saving state; only a restore after it counts. *)
(***************************************************************************)
EXTENDS Naturals, TLC

CONSTANTS Jobs

VARIABLES state, active, ringEmpty, deltaPending, lvdActive, acRestored

vars == <<state, active, ringEmpty, deltaPending, lvdActive, acRestored>>

Running == {"RUN_FULL", "RUN_LOW_POWER"}

Init ==
    /\ state = "RUN_FULL"
    /\ active = {}
    /\ ringEmpty = TRUE
    /\ deltaPending = FALSE
    /\ lvdActive = FALSE
    /\ acRestored = FALSE

PostEvent ==
    /\ IF state = "DEEP_SLEEP"
       THEN state' = "RUN_LOW_POWER"
       ELSE state' = state
    /\ ringEmpty' = FALSE
    /\ UNCHANGED <<active, deltaPending, lvdActive, acRestored>>

PollEvent ==
    /\ ringEmpty = FALSE
    /\ IF state = "DEEP_SLEEP"
       THEN state' = "RUN_LOW_POWER"
       ELSE state' = state
    /\ ringEmpty' = TRUE
    /\ UNCHANGED <<active, deltaPending, lvdActive, acRestored>>

JobStart(j) ==
    /\ j \in Jobs
    /\ active' = active \cup {j}
    /\ IF state = "DEEP_SLEEP"
       THEN state' = "RUN_LOW_POWER"
       ELSE state' = state
    /\ UNCHANGED <<ringEmpty, deltaPending, lvdActive, acRestored>>

JobEnd(j) ==
    /\ j \in Jobs
    /\ active' = active \ {j}
    /\ UNCHANGED <<state, ringEmpty, deltaPending, lvdActive, acRestored>>

SleepRequest ==
    /\ IF active = {} /\ ringEmpty /\ ~deltaPending /\ state \in Running
       THEN state' = "DEEP_SLEEP"
       ELSE state' = state
    /\ UNCHANGED <<active, ringEmpty, deltaPending, lvdActive, acRestored>>

Brownout ==
    /\ state' = "BROWNOUT_SAVING"
    /\ deltaPending' = TRUE
    /\ lvdActive' = TRUE
    /\ acRestored' = FALSE
    /\ UNCHANGED <<active, ringEmpty>>

LvdCleared ==
    /\ lvdActive = TRUE
    /\ lvdActive' = FALSE
    /\ IF state = "BROWNOUT_SAVING" /\ ~deltaPending
       THEN state' = "RUN_LOW_POWER"
       ELSE state' = state
    /\ UNCHANGED <<active, ringEmpty, deltaPending, acRestored>>

DeltaCommitted ==
    /\ deltaPending = TRUE
    /\ deltaPending' = FALSE
    /\ IF state = "BROWNOUT_SAVING" /\ acRestored
       THEN state' = "RUN_FULL"
       ELSE IF state = "BROWNOUT_SAVING" /\ ~lvdActive
            THEN state' = "RUN_LOW_POWER"
            ELSE state' = state
    /\ UNCHANGED <<active, ringEmpty, lvdActive, acRestored>>

AcRestore ==
    /\ acRestored' = TRUE
    /\ IF ~deltaPending
       THEN state' = "RUN_FULL"
       ELSE state' = state
    /\ UNCHANGED <<active, ringEmpty, deltaPending, lvdActive>>

Next ==
    \/ PostEvent
    \/ PollEvent
    \/ SleepRequest
    \/ Brownout
    \/ LvdCleared
    \/ DeltaCommitted
    \/ AcRestore
    \/ \E j \in Jobs : JobStart(j) \/ JobEnd(j)

SleepGate == active /= {} => state /= "DEEP_SLEEP"
DeepSleepGate ==
    state = "DEEP_SLEEP" => active = {} /\ ringEmpty /\ ~deltaPending
BrownoutPreempts == deltaPending => state = "BROWNOUT_SAVING"
BrownoutDrain ==
    state = "BROWNOUT_SAVING" /\ ~deltaPending => lvdActive \/ acRestored
NoPrematureExitWithoutAc ==
    (state = "RUN_FULL" /\ lvdActive) => acRestored

Inv == SleepGate /\ DeepSleepGate /\ BrownoutPreempts /\ BrownoutDrain
       /\ NoPrematureExitWithoutAc
=============================================================================
