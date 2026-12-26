--------------------------- MODULE DualCoreIpc ----------------------------
(***************************************************************************)
(* Abstract model of the W3-02 dual-core AMP mailbox and power gate.        *)
(* Two asymmetric cores share two SPSC rings in a caller-owned SRAM blob.   *)
(* Core 0 initializes the blob and releases Core 1; Core 1 marks ready.     *)
(* Core 0 sends on ring01, Core 1 sends on ring10. Core 0 requests the     *)
(* gate, Core 1 drains both rings, parks and acknowledges. Core 0 may gate  *)
(* the Core 1 power domain only after that ack, while Core 1 is ready,      *)
(* idle and both rings are empty. A brownout requests the same gate and     *)
(* may hold Core 1 gated while power is "BROWNOUT"; restore releases the    *)
(* gate before returning to "RUN".                                         *)
(*                                                                          *)
(* Invariants checked by TLC:                                              *)
(*   MessageIntegrity  both received \o ring = sent (no lost/duplicated)   *)
(*   GateSafe         gated => Core 1 ready, idle and both rings empty     *)
(*   GateAck          gated => acked                                       *)
(*   BrownoutPreempts power = "BROWNOUT" => gateReq                        *)
(*   NoGateBeforeReady gated => boot = "READY"                             *)
(***************************************************************************)
EXTENDS Naturals, Sequences, TLC

CONSTANTS Messages, Capacity, MaxMessages

VARIABLES boot, core1Idle, power, gateReq, acked,
          sent01, ring01, received01, sent10, ring10, received10, gated

vars == <<boot, core1Idle, power, gateReq, acked,
          sent01, ring01, received01, sent10, ring10, received10, gated>>

Ring01Empty == Len(ring01) = 0
Ring10Empty == Len(ring10) = 0
BothRingsEmpty == Ring01Empty /\ Ring10Empty

Init ==
    /\ boot = "INITED"
    /\ core1Idle = FALSE
    /\ power = "RUN"
    /\ gateReq = FALSE
    /\ acked = FALSE
    /\ sent01 = <<>>
    /\ ring01 = <<>>
    /\ received01 = <<>>
    /\ sent10 = <<>>
    /\ ring10 = <<>>
    /\ received10 = <<>>
    /\ gated = FALSE

Release ==
    /\ boot = "INITED"
    /\ boot' = "RELEASED"
    /\ UNCHANGED <<core1Idle, power, gateReq, acked,
                   sent01, ring01, received01, sent10, ring10, received10,
                   gated>>

Ready ==
    /\ boot = "RELEASED"
    /\ boot' = "READY"
    /\ UNCHANGED <<core1Idle, power, gateReq, acked,
                   sent01, ring01, received01, sent10, ring10, received10,
                   gated>>

Send01(m) ==
    /\ boot \in {"RELEASED", "READY"}
    /\ ~gated
    /\ m \in Messages
    /\ Len(sent01) < MaxMessages
    /\ Len(ring01) < Capacity
    /\ power \in {"RUN", "RUN_LOW", "BROWNOUT"}
    /\ sent01' = Append(sent01, m)
    /\ ring01' = Append(ring01, m)
    /\ UNCHANGED <<boot, core1Idle, power, gateReq, acked,
                   received01, sent10, ring10, received10, gated>>

Recv01 ==
    /\ ~gated
    /\ Len(ring01) > 0
    /\ received01' = Append(received01, Head(ring01))
    /\ ring01' = Tail(ring01)
    /\ UNCHANGED <<boot, core1Idle, power, gateReq, acked,
                   sent01, sent10, ring10, received10, gated>>

Send10(m) ==
    /\ boot \in {"RELEASED", "READY"}
    /\ ~gated
    /\ m \in Messages
    /\ Len(sent10) < MaxMessages
    /\ Len(ring10) < Capacity
    /\ power \in {"RUN", "RUN_LOW", "BROWNOUT"}
    /\ sent10' = Append(sent10, m)
    /\ ring10' = Append(ring10, m)
    /\ UNCHANGED <<boot, core1Idle, power, gateReq, acked,
                   sent01, ring01, received01, received10, gated>>

Recv10 ==
    /\ ~gated
    /\ Len(ring10) > 0
    /\ received10' = Append(received10, Head(ring10))
    /\ ring10' = Tail(ring10)
    /\ UNCHANGED <<boot, core1Idle, power, gateReq, acked,
                   sent01, ring01, received01, sent10, gated>>

RequestGate ==
    /\ boot = "READY"
    /\ ~gateReq
    /\ ~gated
    /\ gateReq' = TRUE
    /\ acked' = FALSE
    /\ UNCHANGED <<boot, core1Idle, power,
                   sent01, ring01, received01, sent10, ring10, received10,
                   gated>>

Idle ==
    /\ ~gated
    /\ gateReq
    /\ power \in {"RUN", "BROWNOUT"}
    /\ core1Idle' = TRUE
    /\ UNCHANGED <<boot, power, gateReq, acked,
                   sent01, ring01, received01, sent10, ring10, received10,
                   gated>>

Busy ==
    /\ ~gated
    /\ power \in {"RUN", "BROWNOUT"}
    /\ core1Idle' = FALSE
    /\ acked' = FALSE
    /\ UNCHANGED <<boot, power, gateReq,
                   sent01, ring01, received01, sent10, ring10, received10,
                   gated>>

AckGate ==
    /\ gateReq
    /\ core1Idle
    /\ BothRingsEmpty
    /\ acked' = TRUE
    /\ UNCHANGED <<boot, core1Idle, power, gateReq,
                   sent01, ring01, received01, sent10, ring10, received10,
                   gated>>

ReleaseGate ==
    /\ power = "RUN"
    /\ gateReq
    /\ ~gated
    /\ gateReq' = FALSE
    /\ acked' = FALSE
    /\ UNCHANGED <<boot, core1Idle, power,
                   sent01, ring01, received01, sent10, ring10, received10,
                   gated>>

Gate ==
    /\ boot = "READY"
    /\ ~gated
    /\ gateReq
    /\ acked
    /\ core1Idle
    /\ BothRingsEmpty
    /\ power \in {"RUN", "BROWNOUT"}
    /\ power' = IF power = "RUN" THEN "DEEP_SLEEP" ELSE "BROWNOUT"
    /\ gated' = TRUE
    /\ UNCHANGED <<boot, core1Idle, gateReq, acked,
                   sent01, ring01, received01, sent10, ring10, received10>>

Wake ==
    /\ power = "DEEP_SLEEP"
    /\ power' = "RUN"
    /\ gated' = FALSE
    /\ gateReq' = FALSE
    /\ acked' = FALSE
    /\ UNCHANGED <<boot, core1Idle,
                   sent01, ring01, received01, sent10, ring10, received10>>

Brownout ==
    /\ power = "RUN"
    /\ power' = "BROWNOUT"
    /\ gateReq' = TRUE
    /\ acked' = FALSE
    /\ gated' = FALSE
    /\ UNCHANGED <<boot, core1Idle,
                   sent01, ring01, received01, sent10, ring10, received10>>

Restore ==
    /\ power = "BROWNOUT"
    /\ power' = "RUN"
    /\ gated' = FALSE
    /\ gateReq' = FALSE
    /\ acked' = FALSE
    /\ UNCHANGED <<boot, core1Idle,
                   sent01, ring01, received01, sent10, ring10, received10>>

Next ==
    \/ Release
    \/ Ready
    \/ \E m \in Messages: Send01(m)
    \/ Recv01
    \/ \E m \in Messages: Send10(m)
    \/ Recv10
    \/ RequestGate
    \/ Idle
    \/ Busy
    \/ AckGate
    \/ ReleaseGate
    \/ Gate
    \/ Wake
    \/ Brownout
    \/ Restore

Spec == Init /\ [][Next]_vars

MessageIntegrity ==
    /\ received01 \o ring01 = sent01
    /\ received10 \o ring10 = sent10
GateSafe ==
    gated => /\ boot = "READY" /\ core1Idle /\ BothRingsEmpty
GateAck == gated => acked
BrownoutPreempts == power = "BROWNOUT" => gateReq
NoGateBeforeReady == gated => boot = "READY"

=============================================================================
