--------------------------- MODULE ProfileGet ---------------------------
(***************************************************************************)
(* A model of the two-pass COSEM profile GET implemented in                 *)
(* nd_ic_profile_generic.c: count_rows resolves the array header, then      *)
(* write_rows re-reads nd_profile_store_entries and scans the window again  *)
(* to emit the matching rows.                                               *)
(*                                                                          *)
(* The ring is modelled as its live-window sequence in oldest-first order.  *)
(* A full ring drops the oldest record on append; reset clears the window.  *)
(* The physical slot map and the spare-sector erase disjointness are the    *)
(* arithmetical properties proved in BladeFormal/ProfileRing.lean; this     *)
(* model is the protocol: what each pass reads and when.                    *)
(*                                                                          *)
(* Sequential spec (single task): append and reset run only while no GET is *)
(* active. Invariants proved by TLC over the bounded instance:              *)
(*   - CountEqualsEmitted: the header written from the count pass is never  *)
(*     exceeded by rows emitted, and equals them when the GET completes.    *)
(*   - GridStable: a pass only reads indices inside its snapshot of the     *)
(*     live window, and that snapshot is the live window.                   *)
(*                                                                          *)
(* Concurrent append: AppendDuringGet models a second actor appending while *)
(* the GET is between count_rows' return and write_rows' entries re-read.   *)
(* ConcurrentSpec violates CountEqualsEmitted. Counterexample: append one   *)
(* matching record, start the GET (count = 1), append a second matching     *)
(* record while mode = "counted", then the emit pass takes span = 2 and     *)
(* emits 2 rows under header 1. The current code has no snapshot, so a      *)
(* concurrent append can emit more rows than the count it announced. A      *)
(* reset between the passes breaks the same way: span drops to 0 while the  *)
(* header keeps the old count. An append during a pass is harmless: the     *)
(* C loop captures entries once, and the append writes the free slot        *)
(* outside the live window.                                                 *)
(***************************************************************************)
EXTENDS Naturals, Sequences

CONSTANTS Records, Matching, Capacity, SectorSlots

ASSUME Matching \subseteq Records
ASSUME Capacity \in Nat /\ Capacity > 0
ASSUME SectorSlots \in Nat /\ SectorSlots > 0

\* nd_profile_store.c: ceil(capacity / sector_slots) slots plus one spare
\* sector keeps the erase target outside the live window.
Phys == ((Capacity + SectorSlots - 1) \div SectorSlots) * SectorSlots
          + SectorSlots

VARIABLES
    window,   \* live records, oldest first
    mode,     \* "idle", "count", "counted", or "emit"
    cursor,   \* indices read in the current pass
    span,     \* entries captured when the current pass started
    count,    \* matches counted by count_rows; written as the array header
    emitted   \* rows write_rows has emitted so far

vars == <<window, mode, cursor, span, count, emitted>>

Init ==
    /\ window = <<>>
    /\ mode = "idle"
    /\ cursor = 0
    /\ span = 0
    /\ count = 0
    /\ emitted = 0

CountStart ==
    /\ mode = "idle"
    /\ mode' = "count"
    /\ cursor' = 0
    /\ span' = Len(window)
    /\ count' = 0
    /\ emitted' = 0
    /\ UNCHANGED window

CountStep ==
    /\ mode = "count"
    /\ cursor < span
    /\ count' = count + (IF window[cursor + 1] \in Matching THEN 1 ELSE 0)
    /\ cursor' = cursor + 1
    /\ UNCHANGED <<window, mode, span, emitted>>

CountDone ==
    /\ mode = "count"
    /\ cursor = span
    /\ mode' = "counted"
    /\ UNCHANGED <<window, cursor, span, count, emitted>>

EmitStart ==
    /\ mode = "counted"
    /\ mode' = "emit"
    /\ cursor' = 0
    \* write_rows re-reads nd_profile_store_entries here.
    /\ span' = Len(window)
    /\ UNCHANGED <<window, count, emitted>>

EmitStep ==
    /\ mode = "emit"
    /\ cursor < span
    /\ emitted' = emitted + (IF window[cursor + 1] \in Matching THEN 1 ELSE 0)
    /\ cursor' = cursor + 1
    /\ UNCHANGED <<window, mode, span, count>>

EmitDone ==
    /\ mode = "emit"
    /\ cursor = span
    /\ mode' = "idle"
    /\ UNCHANGED <<window, cursor, span, count, emitted>>

AppendRecord(r) ==
    /\ mode = "idle"
    /\ r \in Records
    /\ window' = IF Len(window) < Capacity
                 THEN Append(window, r)
                 ELSE Append(Tail(window), r)
    /\ UNCHANGED <<mode, cursor, span, count, emitted>>

Reset ==
    /\ mode = "idle"
    /\ window' = <<>>
    /\ UNCHANGED <<mode, cursor, span, count, emitted>>

Next ==
    \/ CountStart
    \/ CountStep
    \/ CountDone
    \/ EmitStart
    \/ EmitStep
    \/ EmitDone
    \/ \E r \in Records: AppendRecord(r)
    \/ Reset

Spec == Init /\ [][Next]_vars

\* The concurrent append that the current two-pass does not defend against.
AppendDuringGet(r) ==
    /\ mode = "counted"
    /\ r \in Records
    /\ window' = IF Len(window) < Capacity
                 THEN Append(window, r)
                 ELSE Append(Tail(window), r)
    /\ UNCHANGED <<mode, cursor, span, count, emitted>>

ConcurrentNext == Next \/ \E r \in Records: AppendDuringGet(r)

ConcurrentSpec == Init /\ [][ConcurrentNext]_vars

TypeOK ==
    /\ mode \in {"idle", "count", "counted", "emit"}
    /\ Len(window) <= Capacity
    /\ cursor \in 0..Capacity
    /\ span \in 0..Capacity
    /\ count \in 0..Capacity
    /\ emitted \in 0..Capacity
    /\ Capacity + SectorSlots <= Phys

\* The array header is an upper bound on emitted rows and is exact at the end
\* of the GET.
CountEqualsEmitted ==
    /\ emitted <= count
    /\ (mode = "idle") => emitted = count

\* A pass reads indices 0..cursor-1, and its snapshot is the live window, so
\* every read stays inside the live window.
GridStable ==
    /\ (mode \in {"count", "emit"}) => cursor <= span
    /\ (mode \in {"count", "emit"}) => span = Len(window)

Inv == TypeOK /\ CountEqualsEmitted /\ GridStable

=============================================================================
