# GeoNetworking single-hop delivery and announcements

> **Kind:** reference · **Status:** snapshot 2026-12-06 · **Seal:** none · **Owns:** — · **Stands on:** [ITS-G5 C9](../../../plan/pending/its-g5.md#c9--geonetworking-deliver-single-hop-broadcasts-over-its-g5)

[GeoNetworkingShb.test](GeoNetworkingShb.test) uses three stations spaced 60 m apart, a fixed 5.900 GHz channel and a geographic origin at 42° N, 8° W. Only the middle station can receive directly from the first station. The MAC carries EtherType `0x8947` in LLC/SNAP. The common header carries the GeoNetworking traffic class, which maps to TID 7, 5, 3 or 1 at the access boundary as specified by ETSI TS 103 836-4-2 V2.1.1 Table 4.

```mermaid
flowchart LR
    A[First station at 0 m] -->|SHB on the shared channel| B[Middle station at 60 m]
    B --- C[Last station at 120 m]
    B --> D[Deliver to the local upper layer]
```

The SHB headers follow ETSI TS 103 836-4-1 V2.2.1 Tables 2, 4, 7 and 13. The shared Vanetza subset includes the version and next-header nibbles, one-hop lifetime and hop fields, source position vector, and the 32-bit media-dependent field. The positive test carries BTP-B's next-header number and three application-independent marker bytes. Invalid protocol version and expired lifetime each cause a receive drop before upper delivery.

The test checks the lifetime byte directly. Both `0x50` (20 × 50 ms) and `0x05` (1 × 1 s) encode one second under ETSI TS 103 836-4-1 V2.2.1 §9.6.4.

With an 80 ms beacon interval and zero jitter, an SHB at 50 ms moves the periodic beacon to 130 ms. After transmission stops, the receiver's neighbor eligibility expires while the location remains. The ITS time origin is 40 ms below the 32-bit wrap. An old pre-wrap beacon replayed after the newer SHB cannot replace the post-wrap sample according to Annex C. The parent lacks a GeoNetworking router and upper-layer delivery path.

| Run | Stimulus | Expected observation |
|---|---|---|
| 3 | First sends a GeoBroadcast followed by a direct SHB within the same ITS millisecond. | The GeoBroadcast creates a location entry. The SHB establishes the sender as a neighbor. |
| 4 | Middle forwards a GeoBroadcast at about 50 ms after its initial Beacon. | Middle's next Beacon remains due at 80 ms because the relayed frame advertises the originator's position. |
| 5–6 | First submits a 50 ms SHB at 1 ms, before the first DCC sample, using access profiles 1 and 2. | HCF drops the queued SHB at 51 ms. The later unexpired SHB is the only one transmitted by the MAC and delivered to the middle station in the 250 ms observation window. |

These runs use seed set 0. Runs 3 and 4 cover ETSI TS 103 836-4-1 V2.2.1 §§10.3.10.3 and 10.3.6.1, respectively. Runs 5 and 6 observe the local access deadline through the HCF drop signal and receiver delivery.

The positive deliveries also exclude an SHB transmission by the middle station. The wrap case checks the initial stored position, preservation of the newer SHB position through delayed ingress, and replacement by a fresh beacon. Run 3 compares the two transmitted timestamps. Run 4 distinguishes the original source in the relayed frame from the owner of the subsequent beacon.
