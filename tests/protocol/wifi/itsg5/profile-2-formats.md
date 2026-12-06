# ITS-G5 profile 2 format selection and repetitions

> **Kind:** reference · **Status:** snapshot 2026-12-06 · **Seal:** none · **Owns:** — · **Stands on:** [ITS-G5 C7](../../../../plan/pending/its-g5.md#c7--itsg5-select-profile-2-format-and-send-ppdu-repetitions)

ETSI EN 303 797 V2.1.1 §4.5 and Table 6 select EPD for NGV and LLC/SNAP for NON_NGV_10. The transmitter resolves the format before adding the LLC header. At the receiver, the decoded PHY mode selects the protocol used to interpret the link payload.

```mermaid
sequenceDiagram
    participant S as Profile 2 sender
    participant A as Profile 2 listener
    participant B as Profile 1 listener
    S->>A: NGV DATA with EPD
    Note over B: Channel busy without payload delivery
    S->>A: NON_NGV_10 group DATA with LLC/SNAP
    S->>B: Same original PPDU
    S->>A: Identical MPDU one SIFS after first PPDU ends
    S->>B: Same repeated PPDU
    Note over A: Deliver first decoded copy only
    Note over B: Both decoded copies enter the ordinary legacy receive path
```

[ItsG5Profile2Formats.test](ItsG5Profile2Formats.test) exercises each repetition count, a lost first or middle copy, and a distinct sequence number arriving at the time of a copy. IEEE Std 802.11-2024 §§31.2.4 and 32.2.5.2 govern repetition. The receive filter uses wire identity plus the cadence from the first decoded copy. The C6 parent can produce and decode NGV signals with an explicit mode, while this test uses the composed interface and an upper-layer format request.

For individually addressed legacy-format QoS traffic, §31.2.1 adds 4 µs to the SIFS and ACK airtime reserved in the final data frame. The response retains the ordinary remaining duration of 4 µs. A profile 2 ACK that would otherwise carry duration zero uses 2 µs. Each unicast case requests repetitions and requires only one data PPDU.

Runs 11 and 12 enable RTS protection from the profile 2 sender to the profile 1 peer at a separation of 20 m. The sender requests NON_NGV_10. Both runs require a legacy RTS, a legacy CTS, DATA and ACK with 32 µs SIFS spacing and one delivery to the peer. Run 12 enables DCC and submits the packet at 101 ms, after the first measurement. This exercises the admission forecast as well as the actual exchange.

```mermaid
sequenceDiagram
    participant S as Profile 2 sender
    participant R as Profile 1 peer
    S->>R: Legacy RTS, 72 µs
    R-->>S: Legacy CTS, 64 µs
    S->>R: NON_NGV_10 QoS DATA with LLC/SNAP
    R-->>S: ACK, 64 µs
    Note over S,R: Each interframe gap is 32 µs
    Note over R: Test checks one payload delivery
```
