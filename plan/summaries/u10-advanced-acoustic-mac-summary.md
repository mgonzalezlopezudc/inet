# U10 — Advanced acoustic MAC protocols: human-readable summary

**Revision 21 — proposed.**

**Purpose.** Add research-grade reservation and contention MACs for civilian sensor networks, using actual packet arrivals and half-duplex behavior; compare against U4 baselines.

**Starting point.** The historical review at `6c188f9476` identified the following infrastructure. Confirm each dependency against the accepted implementation parent. [src/inet/linklayer/acoustic/AcousticTdmaMac.h](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/src/inet/linklayer/acoustic/AcousticTdmaMac.h), [src/inet/linklayer/acoustic/AcousticInterface.ned](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/src/inet/linklayer/acoustic/AcousticInterface.ned), [doc/project/evidence/model/acoustic/slotted-access-design.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/slotted-access-design.md).

## What will change

Core: one paper-scoped Slotted FAMA profile using real control packets; ideal clocks initially as specified research assumption. Optional: one explicitly selected T-Lohi variant, nonideal clock extension and comparative showcase. Defer DACAP, UWAN-MAC, DOTS and adaptive TDMA to separate research justification. Do not alter AckingMac's out-of-band ACK semantics or claim standards compliance.

## Example

With one-second slots, RTS starts at 1 s, CTS at 2 s, DATA at 3 s. ACK starts at 4 s if DATA completes by 4, or at 5 s if completion slips by one tick. The common conservative timeout is 6 s; the ACK completing at about 5.45 s is valid. The initial profile is unicast with ACK and timeout. The 220 B IPv4 fixture permits 192 B of UDP payload and disables fragmentation. A separate test checks the MAC’s own size limit. It validates receive-slot timing and remembers each accepted sender and sequence identity while retries are possible. The proposed retry limit permits four attempts in total. With one slot of backoff and no CTS, requests start at 1, 4, 7 and 10 s and the final timeout is at 12 s. Every attempt must fit within the same packet-age limit. The medium keeps foreign controls observable by disabling destination-MAC filtering in this profile. An undecodable in-band episode also triggers conservative deferral. In the 1 s slot fixture, an episode ending at 2.45 s prevents a new RTS before 7 s. NACK needs independently protected sender and exchange identity. The separate binary tone MAC uses a dedicated acoustic radio and bounded backoff.

```mermaid
sequenceDiagram
  participant A as Sensor
  participant B as Buoy
  A->>B: RTS at slot 1
  B->>A: CTS at slot 2
  A->>B: DATA at slot 3
  B->>A: ACK at slot 4 or 5
  Note over A,B: Shared timeout at slot 6
```

Illustrative expected behavior, not an executed simulation result.

## How development will proceed

| Step | Purpose | Prerequisite |
|---|---|---|
| U10-C0 | plan: qualify Slotted FAMA framing and timing | none |
| U10-C1a | acoustic: define private reservation frame representation | C0 approval |
| U10-C1 | acoustic: add Slotted FAMA reservation exchange | C1a |
| U10-C2 | acoustic: implement Slotted FAMA retry and contention policy | C1; C0 retry mapping |
| U10-C3 | plan: qualify T-Lohi tone observation model | Existing U4 acoustic baseline, independent of FAMA |
| U10-C4 | acoustic: add scoped tone observation support | C3 approved |
| U10-C5 | acoustic: add selected T-Lohi access protocol | C4 |
| U10-C6 | acoustic: compare advanced and baseline MACs | C2; C5 optional |

A 220 B IPv4 packet carries 192 B UDP payload without options. DATA cannot finish after 4.3 s under the supported maximum path delay; after-5 s defensive tests are injected, not valid radio exchanges.

## What a successful result looks like

A modeled reservation uses actual on-air control and data; timeout/retry and receiver-local observations match the bounded research profile. T-Lohi is added only after tone semantics qualified. U4 MAC configurations remain identical.

**Dependencies:** U4 core, U2 threshold; U7 optional. No dependency on routing or DTN.

The FAMA profile uses ideal-clock unicast with optional protected-DATA
NACK. Binary tone access assumes a common epoch, bounded delay and
mutual detectability. Its native ambiguity controls verify that
indistinguishable bursts produce the same busy result. [Tone controls](../../tests/protocol/acoustic/tone-round-ambiguity.md)

**Technical references:** Molins and Stojanovic, Slotted FAMA: a MAC protocol for underwater acoustic networks (OCEANS 2006); [Syed, Ye, Heidemann, T-Lohi (2008)](https://ant.isi.edu/~johnh/PAPERS/Syed08a.html) and [journal follow-up](https://ant.isi.edu/~johnh/PAPERS/Syed08b.html). Obtain complete selected papers and cite exact algorithms at C0. Neither is an IEEE/IETF interoperability standard. Do not mix unslotted FAMA, slotted FAMA and modified research variants.

[Detailed implementation plan for agents](../pending/u10-advanced-acoustic-mac.md). This is a proposed plan, not a report of new implementation or completed experiments.
