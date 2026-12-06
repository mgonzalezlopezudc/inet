# ITS-G5 in INET

> **Kind:** reference · **Status:** snapshot 2026-12-05 · **Seal:** none · **Owns:** — · **Stands on:** [its-g5.md](its-g5.md)

A car can tell nearby vehicles where it is. A roadside station can warn vehicles farther down the road about a stopped car. The ITS-G5 plan adds both exchanges to INET and lets a simulation show what happens when the channel gets busy. It models both ETSI Release 2 access profiles at packet level on 10 MHz channels in the 5.9 GHz band, including IEEE 802.11bd. The examples below illustrate planned behavior. [Implementation plan, revision 9](its-g5.md#target-and-acceptance)

| Message | What it tells receivers | How it travels |
| --- | --- | --- |
| Cooperative Awareness Message (CAM) | A vehicle's position and motion, or a roadside station's presence | One radio hop to nearby stations, using BTP-B port `2001` |
| Decentralized Environmental Notification Message (DENM) | A road event, such as a stopped car, with an identity that persists through updates and cancellation | GeoBroadcast toward and within a target area, using BTP-B port `2002` |

## How a message reaches the radio

`ItsStation` brings the services and the radio together. Its mobility adapter gives CAM, DENM, and GeoNetworking the same position and ITS time reference. BTP, the Basic Transport Protocol, directs incoming payloads to the service registered on the destination port. GeoNetworking decides who should receive or forward a packet. `ItsG5Interface` selects the link header and radio format. [Current path and design](its-g5.md#current-path-and-design)

```mermaid
flowchart TD
    Facilities["CAM and DENM services"] --> BTP["BTP · carry the service port"]
    BTP --> GN["GeoNetworking · choose the delivery path"]
    GN --> LLC["ITS-G5 interface · format and link header"]
    LLC --> MAC["802.11 MAC · contend for the channel"]
    MAC --> Radio["10 MHz radio · transmit the packet"]
    Radio --> Measure["Measure local channel use"]
    Measure -.-> DCC["DCC · check airtime and spacing"]
    Measure -.-> GN
    GN -.->|"Global busy ratio"| DCC
    DCC -.->|"Admission decision"| MAC
```

INET already has a 10 MHz OFDM mode. The plan adds operation outside the context of a BSS (OCB), which lets two stations exchange data as soon as they are in range, without joining a Wi-Fi network. OCB uses its own MAC header and contention settings. The existing EDCA mechanism still arbitrates channel access by traffic category. Broadcasts go out without acknowledgments. Unicast can still use the ordinary ACK exchange. [OCB data and contention](its-g5.md#c1--ieee80211-add-ocb-data-exchanges)

| Sender configuration | On-air format and link header | Example reception |
| --- | --- | --- |
| Profile 1 | Legacy 10 MHz OFDM with LLC/SNAP | Another profile 1 station decodes the packet. |
| Profile 2, default | 10 MHz Next Generation V2X (NGV) with EtherType Protocol Discrimination (EPD) | A profile 2 station decodes the packet. A profile 1 station can sense the channel as busy. |
| Profile 2, legacy format selected for the packet | `NON_NGV_10` with LLC/SNAP | A profile 1 station can decode it. In the mixed showcase, profile 2 sources and relays use this format on every outgoing hop. |

A profile 2 group transmission can include the original and up to three copies, separated by the usual short interframe space (SIFS). If the original is lost and the first copy succeeds, a profile 2 receiver delivers that successful copy and suppresses later copies of the same exchange. A profile 1 receiver follows its ordinary legacy receive path and can pass multiple decoded legacy-format copies from the MAC to LLC. The mixed-profile showcase uses zero repetitions. [Format selection and repetitions](its-g5.md#c7--itsg5-select-profile-2-format-and-send-ppdu-repetitions) · [Mixed-profile configuration](its-g5.md#c15--its-integrate-vehicle-and-roadside-stations-and-verify-the-full-stack)

## How a busy channel delays traffic

Each interface measures how much of a 100 ms window is busy. Profile 1 uses qualifying received-signal power, so it can count a frame addressed to someone else even though that frame never reaches its MAC as received data. Profile 2 takes the union of its own transmit time and time its channel assessment says the channel is busy. For example, two qualifying intervals covering 10–30 ms and 20–40 ms contribute 30 ms of busy time, giving a channel busy ratio of 0.30. GeoNetworking also exchanges congestion reports in single-hop packets. Fresh reports can carry the effect of traffic two hops away into the station's global estimate. [Profile 1 measurement](its-g5.md#c4--itsg5-measure-local-channel-busy-ratio) · [Profile 2 measurement](its-g5.md#c8--itsg5-measure-ngv-channel-use-and-account-for-repetitions) · [Network congestion reports](its-g5.md#c11--geonetworking-exchange-congestion-information-across-stations)

Decentralized congestion control (DCC) uses the local busy ratio until a valid global estimate is available. If a prepared data exchange must wait, the packet stays queued and contends again when eligible. Each ACK-driven retry needs its own admission. The proposed policy checks a repetition burst as a whole before sending its first copy. For example, after a 1 ms data transmission at a busy ratio of 0.70, the plan's off-time calculation gives about 456 ms before the next initiated exchange can start, subject to normal contention and the rolling airtime budget. [Admission and airtime accounting](its-g5.md#c5--itsg5-enforce-local-dcc-limits-on-data-transmissions)

```mermaid
flowchart TD
    Queue["Queued data or retry"] --> Grant["Win contention"]
    Grant --> Prepare["Prepare data and any protection"]
    Prepare --> Check{"Can it start now?"}
    Check -->|"Yes"| Send["Transmit and record airtime"]
    Check -->|"Temporary deferral"| Wait["Release grant and wait"]
    Wait --> Grant
```

The implemented local accounting lets a required immediate response, such as an ACK, go out on time even when its airtime takes the station above the rolling limit. The resulting overrun delays the station's next initiated exchange. EN 303 797 does not define how to arbitrate between these limits and IEEE 802.11's immediate-response requirement. The model's repetition-burst policy remains a profile 2 implementation task. [Local accounting and standards interpretation](../../tests/protocol/wifi/itsg5/local-dcc-airtime.md)

## Example road exchanges

### A moving car sends a CAM

Suppose a car broadcasts a CAM with its position at 0 m. A nearby station receives it directly. The station does not relay it, so a car that can hear only that neighbor is out of reach of this CAM. When the source car reaches 5 m it generates another CAM, but congestion holds it in the queue. At the next motion check at 6 m, the sender still compares its position with the 0 m sample that went on air. It can generate a new motion-triggered CAM while the 5 m sample is still waiting. This makes generation time and transmission time observable separately. [Single-hop delivery](its-g5.md#c9--geonetworking-deliver-single-hop-broadcasts-over-its-g5) · [CAM generation and motion baseline](its-g5.md#c13--its-generate-and-receive-cooperative-awareness-messages)

```mermaid
sequenceDiagram
    participant Car as Car's CAM service
    participant Access as Car's MAC queue and radio
    participant Peer as Nearby station
    Car->>Access: Submit CAM with the 0 m sample
    Access-->>Car: Transmission starts, use 0 m as baseline
    Access->>Peer: Broadcast CAM with the 0 m sample
    Car->>Access: Submit CAM with the 5 m sample
    Note over Car,Access: The 5 m CAM waits for access
    Note over Car: At 6 m, compare with 0 m and generate a new CAM
    Access-->>Car: Later, transmission starts, use 5 m as baseline
    Access->>Peer: Broadcast the queued 5 m CAM
```

### A roadside station warns vehicles about a stopped car

Suppose a roadside station detects a stopped car and sends a DENM for a circle around the incident. Outside the circle, GeoNetworking chooses eligible neighbors that move the packet closer to the area. Inside it, the planned forwarding mode uses broadcast so the warning can reach a vehicle beyond the roadside station's radio range. A relay with no progressing neighbor can hold the packet if store-carry-forward is enabled, subject to its remaining lifetime. Duplicate and hop-limit checks bound forwarding. [GeoBroadcast forwarding](its-g5.md#c10--geonetworking-forward-geobroadcast-packets-into-a-target-area)

```mermaid
flowchart LR
    Source["Roadside station"] -->|"Toward area"| Relay["Outside relay"]
    Relay -->|"Into area"| CarA
    subgraph Area["Circular target area"]
        CarA["Vehicle A · forwards"] -->|"Local broadcast"| CarB["Vehicle B · receives"]
    end
```

The roadside application can update or cancel the warning under the same action ID. If Vehicle B receives a cancellation and then an older copy of the active warning during the retained cancellation period, the old copy cannot reactivate it. This matters when an earlier copy was already queued on a relay. [DENM updates, cancellation and expiry](its-g5.md#c14--its-disseminate-and-terminate-denm-events)

## What each implementation step delivers

| Step | Result a reviewer can look for |
| --- | --- |
| C1 | Two stations exchange OCB data before association, with the expected addresses and ACK behavior. |
| C2 | Each OCB traffic category uses its specified contention settings. Independent data exchanges contend separately. |
| C3 | The new interface sends profile 1 packets at the required rates with the expected 10 MHz PHY and LLC/SNAP header. |
| C4 | A profile 1 station reports a receiver-side busy ratio even when it decodes no addressed traffic. |
| C5 | Local congestion checks gate prepared data exchanges. Tests exercise deferral, retries, airtime limits and immediate responses. |
| C6 | The radio emits and decodes 10 MHz NGV frames with the expected signaling and airtime. |
| C7 | Profile 2 selects the format per packet and handles repeated broadcasts and mixed-profile reception. |
| C8 | Profile 2 measures busy time and admits the full burst against a shared airtime history for both formats. |
| C9 | GeoNetworking handles one-hop delivery and learns where neighbors are from beacons and single-hop packets. |
| C10 | GeoBroadcast reaches vehicles in a target circle via relays and respects forwarding limits. |
| C11 | Stations exchange congestion fields and use fresh reports to compute a global estimate for admission. |
| C12 | BTP-A and BTP-B carry messages to the right destination port. |
| C13 | Vehicle and roadside stations generate, encode and receive CAMs with the expected timing and contents. |
| C14 | A DENM warning can be repeated, updated, cancelled and expired. |
| C15 | An integrated vehicle and roadside showcase exercises profile 1, profile 2 NGV and mixed-profile legacy-format operation. |
| C16 | A pinned Vanetza test peer exchanges serialized GeoNetworking packets with INET in both directions. |

The implementation order lets the legacy access path and the facilities stack be exercised before the full showcase is assembled. The plan specifies dependencies and matching protocol checks for each step. [Implementation sequence](its-g5.md#implementation-sequence)

## Verification

- **An on-air packet trace.** In the profile 1 showcase, one captured MAC frame should decode through LLC/SNAP, GeoNetworking EtherType `0x8947`, single-hop broadcast and BTP destination port `2001`. End-to-end tests should also decode DENM at the in-area receiver and confirm the legacy format on the mixed-profile relay's outgoing hop. [End-to-end checks](its-g5.md#c15--its-integrate-vehicle-and-roadside-stations-and-verify-the-full-stack)
- **A matched load comparison.** Replay identical packet submissions with local DCC enabled and disabled, then compare airtime, busy ratio, deferrals, delivery and delay. In the live CAM/DENM run, also record how much traffic the services generate, since a delayed CAM transmission can change later generation decisions. [Showcase comparison](its-g5.md#c15--its-integrate-vehicle-and-roadside-stations-and-verify-the-full-stack)
- **An independent peer exchange.** Compare serialization and decoded values against a pinned Vanetza peer at the GeoNetworking packet boundary. Evaluate its ASN.1 tooling against the pinned ETSI schemas before choosing a codec. INET supplies the simulated radio, channel access and congestion behavior. [Vanetza evaluation](its-g5.md#vanetza-integration) · [Peer exchange](its-g5.md#c16--its-verify-wire-interoperability-with-vanetza)

C1–C16 implement legacy ITS-G5 access, 10 MHz NGV, GeoNetworking, congestion reporting, BTP, CAM and DENM. The verification record includes the three profile combinations, a matched DCC load comparison, an on-air CAM trace and a bidirectional serialized exchange with Vanetza. The first-delivery scope uses fixed channels, a 10 MHz single-stream PHY, unsigned messages and one GeoBroadcast configuration. Signed messages, dynamic channel switching, 20 MHz bonding and a SUMO-backed showcase are follow-on work. [Access verification](its-g5.md#access-milestone-verification) · [Integrated verification](its-g5.md#c6c16-verification)
