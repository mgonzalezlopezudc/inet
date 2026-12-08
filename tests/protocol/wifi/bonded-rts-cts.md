# Static VHT RTS and CTS

This document covers B4, `ieee80211: add: protect static-width VHT exchanges with RTS and CTS`, and [WifiBondedRtsCts.test](common/WifiBondedRtsCts.test). IEEE 802.11-2024 §§10.3.2.9 and 11.38.5 require the responder to apply the static bandwidth, its pre-RTS secondary-channel history, and the relevant NAV. Before this path existed, the model did not carry that history or the duplicate width through the exchange. The change connects the radio's reception snapshot to CTS policy, normalizes the signaled address, and validates the CTS width before continuing protected DATA.

A station associates with an AP on the 80 MHz block centered on channel 42 and sends a datagram large enough to require RTS. The fixture checks the transmitted bandwidth-signaling address and FCS, the 80 MHz indication and the AP's secondary idle history. It observes a normalized CTS receiver address, 24 Mb/s per copy, 28 µs airtime, and a Duration/ID reduction of 44 µs including SIFS.

```mermaid
sequenceDiagram
    participant S as Station
    participant A as AP
    Note over A: Snapshot secondary CCA before RTS starts
    S->>A: Duplicate RTS, 80 MHz, 24 Mb/s per copy
    Note over A: Check snapshot and NAV holder
    A-->>S: Duplicate CTS after SIFS, 80 MHz
    S->>A: Protected DATA
```

The second run changes the first CTS's PHY width to 20 MHz while preserving its address, timing and MAC bytes. The next transmission must be another RTS. DATA proceeds after the next, correctly wide CTS.

In the third run, a secondary-channel pulse near the AP ends less than one PIFS before the AP starts receiving the first RTS. The AP receives a valid 80 MHz RTS and its PHY reports the busy secondary history. The station receives no CTS for that RTS and retries after the pulse clears. The AP then returns an 80 MHz CTS and the datagram is delivered.

Two further runs seed the AP's received NAV shortly before the RTS. When the saved holder is the station sending the RTS, the AP responds during the reservation. When the holder is another associated station, the AP withholds the first CTS; the sender retries and succeeds after the reservation expires. These runs exercise CTS policy with a controlled attributed NAV. The separate `Ieee80211BondedNav_1` module fixture tests how received frames establish and clear that attribution.

The final run queues a small and a large uplink datagram together. Both use VHT80; only the larger frame crosses the RTS threshold. With a 5 ms TXOP available, the first DATA reserves just its ACK. The larger frame's bandwidth-signaling RTS starts in a later grant, receives the matching CTS, and the uplink is delivered.

All six runs use the full AP/STA management path, a dimensional medium, a 5 GHz primary of channel 36 and a fixed seed. The test deliberately changes the first CTS's width in the wrong-width run; it observes the subsequent RTS before protected DATA and eventual delivery, but does not directly inspect the numeric retry counter. The NAV runs seed an attributed NAV rather than recreating the preceding exchange over the air. The separate module fixture injects received frames for placement and attribution, including a retune; the current PHY ordinarily rejects a secondary-only 20 MHz frame before MAC delivery.

For focused execution after a fresh build, run `opp_run_protocol_tests --load . -p inet -m debug --no-build -w '^tests/protocol/wifi$' -f 'WifiBondedRtsCts\.test$'`; repeat with `-m release`. The NAV control uses `opp_run_module_tests` with `Ieee80211BondedNav_1\.test` as its filter. The pre-fix secondary-placement injection sets NAV incorrectly; the guard leaves that NAV idle when trustworthy band metadata identifies a wholly secondary frame. The module fixture also verifies that missing or invalid band metadata retains the previous behavior. The protocol cases do not claim independent statistical coverage or a full 802.11 conformance assessment.
