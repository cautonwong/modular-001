--------------------------- MODULE DualCoreIpcTrace ---------------------------
(***************************************************************************)
(* A boundary trace for the dual-core IPC conformance replay.                *)
(*                                                                          *)
(* The base DualCoreIpc module is model-checked with its full                *)
(* nondeterministic Next. This module fixes one boot/mailbox/brownout/gate   *)
(* scenario covering both rings, tags each transition with the action name,  *)
(* and makes the terminal step violate the Boundary invariant so TLC exports *)
(* the state sequence with -dumpTrace json. formal/tla/replay/replay.py      *)
(* replays it against components/ipc/amp/dualcore.c.                         *)
(***************************************************************************)
EXTENDS DualCoreIpc

VARIABLES step, action
vars2 == <<step, action, boot, core1Idle, power, gateReq, acked,
          sent01, ring01, received01, sent10, ring10, received10, gated>>

Init2 == Init /\ step = 0 /\ action = "Init"

Scenario ==
    CASE step = 0 ->
             (Release /\ step' = 1 /\ action' = "Release")
      [] step = 1 ->
             (Ready /\ step' = 2 /\ action' = "Ready")
      [] step = 2 ->
             (Send01(1) /\ step' = 3 /\ action' = "Send01")
      [] step = 3 ->
             (Send01(2) /\ step' = 4 /\ action' = "Send01")
      [] step = 4 ->
             (Send10(3) /\ step' = 5 /\ action' = "Send10")
      [] step = 5 ->
             (Recv01 /\ step' = 6 /\ action' = "Recv01")
      [] step = 6 ->
             (Recv10 /\ step' = 7 /\ action' = "Recv10")
      [] step = 7 ->
             (Recv01 /\ step' = 8 /\ action' = "Recv01")
      [] step = 8 ->
             (RequestGate /\ step' = 9 /\ action' = "RequestGate")
      [] step = 9 ->
             (Idle /\ step' = 10 /\ action' = "Idle")
      [] step = 10 ->
             (AckGate /\ step' = 11 /\ action' = "AckGate")
      [] step = 11 ->
             (Gate /\ step' = 12 /\ action' = "Gate")
      [] step = 12 ->
             (Wake /\ step' = 13 /\ action' = "Wake")
      [] step = 13 ->
             (Brownout /\ step' = 14 /\ action' = "Brownout")
      [] step = 14 ->
             (Idle /\ step' = 15 /\ action' = "Idle")
      [] step = 15 ->
             (AckGate /\ step' = 16 /\ action' = "AckGate")
      [] step = 16 ->
             (Gate /\ step' = 17 /\ action' = "Gate")
      [] step = 17 ->
             (Restore /\ step' = 18 /\ action' = "Restore")
      [] OTHER -> UNCHANGED vars2

Next2 == Scenario
Spec2 == Init2 /\ [][Next2]_vars2

\* The trace ends one step after the brownout restore transition.
Boundary == step < 18
=============================================================================
