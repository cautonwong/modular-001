--------------------------- MODULE DualCoreIpc ----------------------------
(***************************************************************************)
(* Abstract model of the W3-02 dual-core AMP mailbox and power gate.        *)
(*                                                                          *)
(* Two asymmetric cores share one SPSC ring pair in a caller-owned SRAM     *)
(* blob. Core 0 initializes the blob and releases Core 1; Core 1 marks      *)
(* ready; Core 0 requests the gate; Core 1 drains both rings, parks and     *)
(* acknowledges. Core 0 may gate the Core 1 power domain only after that    *)
(* ack, and only while Core 1 is ready, idle and both rings are empty. A    *)
(* brownout or wake changes the power state but never bypasses the gate.    *)
(*                                                                          *)
(* Invariants checked by TLC:                                              *)
(*   MessageIntegrity  received \o ring = sent (no lost, duplicated or     *)
(*                     reordered message)                                  *)
(*   GateSafe         gated => Core 1 ready, idle and both rings empty     *)
(*   GateAck          gated => acked                                       *)
(*   BrownoutPreempts power = "BROWNOUT" => ~gated                         *)
(*   NoGateBeforeReady gated => boot = "READY"                             *)
(***************************************************************************)
EXTENDS Naturals, Sequences, TLC

CONSTANTS Messages, Capacity, MaxMessages

VARIABLES boot, core1Idle, power, gateReq, acked, sent, ring, received,
          gated

vars == <<boot, core1Idle, power, gateReq, acked, sent, ring, received,
          gated>>

Init ==
    /\ boot = "INITED"
    /\ core1Idle = FALSE
    /\ power = "RUN"
    /\ gateReq = FALSE
    /\ acked = FALSE
    /\ sent = <<>>
    /\ ring = <<>>
    /\ received = <<>>
    /\ gated = FALSE

Release ==
    /\ boot = "INITED"
    /\ boot' = "RELEASED"
    /\ UNCHANGED <<core1Idle, power, gateReq, acked, sent, ring, received,
                   gated>>

Ready ==
    /\ boot = "RELEASED"
    /\ boot' = "READY"
    /\ UNCHANGED <<core1Idle, power, gateReq, acked, sent, ring, received,
                   gated>>

Send(m) ==
    /\ boot \in {"RELEASED", "READY"}
    /\ m \in Messages
    /\ Len(sent) < MaxMessages
    /\ Len(ring) < Capacity
    /\ power \in {"RUN", "RUN_LOW"}
    /\ sent' = Append(sent, m)
    /\ ring' = Append(ring, m)
    /\ UNCHANGED <<boot, core1Idle, power, gateReq, acked, received, gated>>

Recv ==
    /\ Len(ring) > 0
    /\ received' = Append(received, Head(ring))
    /\ ring' = Tail(ring)
    /\ UNCHANGED <<boot, core1Idle, power, gateReq, acked, sent, gated>>

RequestGate ==
    /\ boot = "READY"
    /\ ~gateReq
    /\ ~gated
    /\ gateReq' = TRUE
    /\ acked' = FALSE
    /\ UNCHANGED <<boot, core1Idle, power, sent, ring, received, gated>>

Idle ==
    /\ gateReq
    /\ power = "RUN"
    /\ core1Idle' = TRUE
    /\ UNCHANGED <<boot, power, gateReq, acked, sent, ring, received, gated>>

Busy ==
    /\ power = "RUN"
    /\ core1Idle' = FALSE
    /\ acked' = FALSE
    /\ UNCHANGED <<boot, power, gateReq, sent, ring, received, gated>>

AckGate ==
    /\ gateReq
    /\ core1Idle
    /\ Len(ring) = 0
    /\ acked' = TRUE
    /\ UNCHANGED <<boot, core1Idle, power, gateReq, sent, ring, received,
                   gated>>

ReleaseGate ==
    /\ gateReq
    /\ ~gated
    /\ gateReq' = FALSE
    /\ acked' = FALSE
    /\ UNCHANGED <<boot, core1Idle, power, sent, ring, received, gated>>

Gate ==
    /\ boot = "READY"
    /\ gateReq
    /\ acked
    /\ core1Idle
    /\ Len(ring) = 0
    /\ power = "RUN"
    /\ power' = "DEEP_SLEEP"
    /\ gated' = TRUE
    /\ UNCHANGED <<boot, core1Idle, gateReq, acked, sent, ring, received>>

Wake ==
    /\ power = "DEEP_SLEEP"
    /\ power' = "RUN"
    /\ gated' = FALSE
    /\ gateReq' = FALSE
    /\ acked' = FALSE
    /\ UNCHANGED <<boot, core1Idle, sent, ring, received>>

Brownout ==
    /\ power = "RUN"
    /\ power' = "BROWNOUT"
    /\ gated' = FALSE
    /\ gateReq' = FALSE
    /\ acked' = FALSE
    /\ UNCHANGED <<boot, core1Idle, sent, ring, received>>

Restore ==
    /\ power = "BROWNOUT"
    /\ power' = "RUN"
    /\ UNCHANGED <<boot, core1Idle, gateReq, acked, sent, ring, received,
                   gated>>

Next ==
    \/ Release
    \/ Ready
    \/ \E m \in Messages: Send(m)
    \/ Recv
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

MessageIntegrity == received \o ring = sent
GateSafe == gated => /\ boot = "READY" /\ core1Idle /\ Len(ring) = 0
GateAck == gated => acked
BrownoutPreempts == power = "BROWNOUT" => ~gated
NoGateBeforeReady == gated => boot = "READY"

=============================================================================
