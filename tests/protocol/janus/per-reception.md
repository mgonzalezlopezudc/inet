# JANUS synthetic packet error probability reception

> **Kind:** procedure · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [JANUS protocol checks](../../../doc/project/evidence/protocol/janus/checks.md) and [acoustic PER decision design](../../../doc/project/evidence/model/acoustic/per-decision-design.md)

U2-C4 implements the plan entry `JANUS: configure and verify opt-in table-driven reception`.

[`JanusPerReception.test`](JanusPerReception.test) sends a CRC-valid reservation packet through the production JANUS queue and MAC. The source and receiver are 150 m apart. Channel observation lets the source transmit at 2.2 s, and the signal arrives at 2.3–3.4 s. The test checks the 64 logical bits, protocol tag, CRC, immutable profile ID and the 0.2 s preamble and 0.9 s data durations. The receiver reports the arrival times and the selected PER on its packet.

```mermaid
sequenceDiagram
    participant MAC as Source JANUS MAC
    participant Medium as Acoustic PER medium
    participant RX as Destination JANUS PER radio
    participant Peer as Destination JANUS MAC
    MAC->>Medium: CRC-valid baseline at 2.2 s
    Medium->>RX: Arrival starts at 2.3 s, check eligibility
    Note over Medium,RX: Outcome query at 2.5 s rejects
    Note over Medium,RX: Earlier event at 3.4 s still rejects
    RX->>Medium: Commit one eligible whole-signal outcome
    Medium-->>RX: Cached outcome and table PER
    RX->>Peer: Baseline with timestamp and error metadata
    alt Successful reception
        Peer->>Peer: Validate CRC and record reservation
    else Bit-error frame
        Peer->>Peer: Drop with INCORRECTLY_RECEIVED
    end
```

| Case | Expected observation |
| --- | --- |
| 0, PER 0 | Delivered CRC-valid baseline, zero draws. The reservation prevents the destination's queued packet from departing during the observation. |
| 1, PER 1 | Bit-error frame at the radio and a MAC drop, zero draws. The queued reply departs at 5.7 s, showing the reservation had no effect. |
| 2, PER 0.5 | One draw from the destination receiver's dedicated, seeded RNG stream. A repeat outcome query returns the cached decision. |
| 3, different profile ID | Same packet length, band and phase durations. The receiver does not attempt it and consumes zero draws. |
| 4, transmitting destination | The destination sends an emergency frame at 2.6 s via its production MAC. The interrupted reception has no outcome or delivery and consumes zero draws. |
| 5, clear channel | Minimum SNIR exceeds 10 dB. The contrast table gives PER 0 and the frame is delivered. |
| 6, late interference | A nearby transmitter starts at 2.6 s. Final minimum SNIR falls below 5 dB, giving PER 1 from the same table as case 5. |

Use the protocol runner with `-w '^tests/protocol/janus$' -f 'JanusPerReception\.test$'`. The test uses seed set 42 and routes the receiving PER module's local RNG 0 to global stream 1. The table entries are synthetic. Testing the abstract baseline path makes no claim about a measured modem, waveform performance, or reception with cargo.
