# Acoustic ALOHA interface

The fixture runs the production `AcousticInterface` with `AckingMac`, `GenericRadio` and the threshold acoustic receiver in ordinary IPv4 hosts. Each radio uses 1000 bit/s, a 0.1 s preamble, a 96-bit generic PHY header and a 23-byte MAC header. The sensor and jammer are at 0 m, the buoy is at 150 m, and propagation takes 0.1 s. The receiver sensitivity is −120 dBm, its SNIR threshold is 3 dB, and the medium noise is −100 dBm. The fixture serializes complete PHY packets with computed UDP and IPv4 checksums.

The packet path restores the network protocol and addresses from the MAC header before IPv4 and UDP deliver the original bytes. The unicast listener receives the radio signal and rejects the frame at the MAC. The broadcast test explicitly selects the acoustic interface and both listening UDP applications receive the datagram.

```mermaid
flowchart LR
    S[Sender UDP, IPv4 and ARP] --> T["Interface queue, AckingMac<br/>and generic PHY serialization"]
    T --> C[Acoustic propagation]
    C --> R["PHY reception, MAC filtering<br/>and IPv4/UDP delivery"]
```

The ten runs cover these cases.

| Run | Stimulus and production observation |
|---|---|
| 0 | Dynamic ARP with a 2 s retry produces one request, a reply with the buoy and sensor MAC addresses, and one delivered UDP record. |
| 1 | Global ARP supplies the unicast control. A 16-byte payload makes a 44-byte IPv4 packet and a 79-byte serialized PHY packet. TX begins at 1 s, lasts 0.732 s, and reception begins at 1.1 s. The unintended listener observes the signal and drops the unicast MAC frame. The received power exceeds sensitivity and SNIR exceeds 3 dB. |
| 2 | Sensor and jammer each transmit once with overlapping equal-power arrivals. The buoy reports a received power above sensitivity, minimum SNIR at most 1, one incorrectly received MAC frame and no UDP delivery. |
| 3 | A 1 s dynamic-ARP retry starts the second request at 2 s while the reply is being received over 1.804–2.408 s. The reply never completes at the sensor. A later source record succeeds after address resolution. |
| 4 | A 400-byte UDP payload crosses the 256-byte IPv4 MTU as 252- and 196-byte IPv4 fragments. The fragment offsets are 0 and 232 bytes, and only the first has MF set. The buoy reassembles exactly one 400-byte payload. |
| 5 | The same payload with DF set reaches IPv4. IPv4 reports `PACKET_TOO_BIG`, and the sensor emits no acoustic frame. |
| 6 | Eight datagrams arrive at a one-packet queue while the first is in transmission. Two are sent and delivered, and six are dropped at the queue. |
| 7 | Limited broadcast on the explicit `wlan0` interface reaches both listening hosts and carries the broadcast MAC destination. |
| 8 | Jammer-only control delivers one datagram with received power above sensitivity and SNIR above 3 dB. This and run 1 establish that either isolated collision participant can be decoded. |
| 9 | The sensor receives a frame from 1.1 s and starts transmitting at 1.2 s, aborting reception. A second datagram arriving during that transmission waits in the queue, departs once at 1.932 s, and the sensor returns to receive mode at 2.664 s. The interrupted datagram never reaches the sensor application. |

```mermaid
sequenceDiagram
    participant J as Jammer
    participant S as Sensor
    participant Q as Sensor queue
    participant B as Buoy
    J->>S: Reception begins at 1.1 s
    S->>B: Sensor TX starts at 1.2 s and interrupts RX
    Note over Q: Next datagram arrives at 1.21 s
    Q->>S: Release queued frame at 1.932 s
    S->>B: Queued frame transmitted once
    Note over S: Return to RX at 2.664 s
```

The fragmentation assertions check IPv4 fragment offsets and the Don't Fragment flag. [RFC 791 section 3.2](https://datatracker.ietf.org/doc/html/rfc791#section-3.2)

The fixture exercises packet error handling through an actual collision in the unslotted simulation baseline. It depends on the named `AcousticInterface` introduced in U4-C1.

Run from the repository root with the INET and OMNeT++ environments loaded.

```sh
opp_run_protocol_tests --load . -p inet -m debug --no-build \
  -w '^tests/protocol/acoustic$' -f 'AcousticAloha\.test$' --keep-output all
```
