--------------------------- MODULE BlockTransferTrace ---------------------------
(***************************************************************************)
(* A boundary trace for the GET block-transfer conformance replay.          *)
(*                                                                          *)
(* The base BlockTransfer module is model-checked separately with its full  *)
(* nondeterministic Next. This module fixes one boundary scenario: a        *)
(* complete transfer, duplicate and out-of-order requests, a request after  *)
(* completion, and a new NORMAL GET that restarts at block 1. The terminal  *)
(* step violates Boundary, so TLC exports the state sequence with            *)
(* -dumpTrace json. formal/tla/replay/replay.py replays it against           *)
(* components/services/block_transfer/block_transfer.c.                      *)
(***************************************************************************)
EXTENDS BlockTransfer

VARIABLES step, action, arg, total
vars2 == <<step, action, arg, total, active, next, sent>>

Init2 == Init /\ step = 0 /\ action = "Init" /\ arg = 0
             /\ total = TotalBlocks

Scenario ==
    CASE step = 0 ->
             (Start /\ step' = 1 /\ action' = "Start" /\ arg' = 0
              /\ total' = total)
      [] step = 1 ->
             (NextBlock(1) /\ step' = 2 /\ action' = "NextBlock" /\ arg' = 1
              /\ total' = total)
      [] step = 2 ->
             (Invalid(1) /\ step' = 3 /\ action' = "Invalid" /\ arg' = 1
              /\ total' = total)
      [] step = 3 ->
             (Invalid(3) /\ step' = 4 /\ action' = "Invalid" /\ arg' = 3
              /\ total' = total)
      [] step = 4 ->
             (NextBlock(2) /\ step' = 5 /\ action' = "NextBlock" /\ arg' = 2
              /\ total' = total)
      [] step = 5 ->
             (NextBlock(3) /\ step' = 6 /\ action' = "NextBlock" /\ arg' = 3
              /\ total' = total)
      [] step = 6 ->
             (NextBlock(4) /\ step' = 7 /\ action' = "NextBlock" /\ arg' = 4
              /\ total' = total)
      [] step = 7 ->
             (Invalid(1) /\ step' = 8 /\ action' = "Invalid" /\ arg' = 1
              /\ total' = total)
      [] step = 8 ->
             (Invalid(3) /\ step' = 9 /\ action' = "Invalid" /\ arg' = 3
              /\ total' = total)
      [] step = 9 ->
             (Start /\ step' = 10 /\ action' = "Start" /\ arg' = 0
              /\ total' = total)
      [] step = 10 ->
             (NextBlock(1) /\ step' = 11 /\ action' = "NextBlock" /\ arg' = 1
              /\ total' = total)
      [] step = 11 ->
             (NextBlock(2) /\ step' = 12 /\ action' = "NextBlock" /\ arg' = 2
              /\ total' = total)
      [] step = 12 ->
             (NextBlock(3) /\ step' = 13 /\ action' = "NextBlock" /\ arg' = 3
              /\ total' = total)
      [] step = 13 ->
             (NextBlock(4) /\ step' = 14 /\ action' = "NextBlock" /\ arg' = 4
              /\ total' = total)
      [] OTHER -> UNCHANGED vars2

Next2 == Scenario
Spec2 == Init2 /\ [][Next2]_vars2

\* The trace ends one step after the second transfer completes.
Boundary == step < 14
=============================================================================
