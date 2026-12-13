--------------------------- MODULE DualCoreIpcTrace ---------------------------
(***************************************************************************)
(* A boundary trace for the dual-core IPC conformance replay.                *)
(*                                                                          *)
(* The base DualCoreIpc module is model-checked with its full                *)
(* nondeterministic Next. This module fixes one boot/mailbox/gate scenario,  *)
(* tags each transition with the action name, and makes the terminal step    *)
(* violate the Boundary invariant so TLC exports the state sequence with     *)
(* -dumpTrace json. formal/tla/replay/replay.py replays it against           *)
(* components/ipc/amp/dualcore.c.                                            *)
(***************************************************************************)
EXTENDS DualCoreIpc

VARIABLES step, action
vars2 == <<step, action, boot, core1Idle, power, gateReq, acked, sent, ring,
          received, gated>>

Init2 == Init /\ step = 0 /\ action = "Init"

Scenario ==
    CASE step = 0 ->
             (Release /\ step' = 1 /\ action' = "Release")
      [] step = 1 ->
             (Ready /\ step' = 2 /\ action' = "Ready")
      [] step = 2 ->
             (Send(1) /\ step' = 3 /\ action' = "Send")
      [] step = 3 ->
             (Send(2) /\ step' = 4 /\ action' = "Send")
      [] step = 4 ->
             (Recv /\ step' = 5 /\ action' = "Recv")
      [] step = 5 ->
             (Recv /\ step' = 6 /\ action' = "Recv")
      [] step = 6 ->
             (RequestGate /\ step' = 7 /\ action' = "RequestGate")
      [] step = 7 ->
             (Idle /\ step' = 8 /\ action' = "Idle")
      [] step = 8 ->
             (AckGate /\ step' = 9 /\ action' = "AckGate")
      [] step = 9 ->
             (Gate /\ step' = 10 /\ action' = "Gate")
      [] OTHER -> UNCHANGED vars2

Next2 == Scenario
Spec2 == Init2 /\ [][Next2]_vars2

\* The trace ends one step after the gate transition.
Boundary == step < 10
=============================================================================
