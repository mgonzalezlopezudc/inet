# Acoustic CSMA interface

The fixture sends UDP datagrams through IPv4 hosts using AcousticCsmaInterface,
CsmaCaMac, GenericRadio and the acoustic threshold receiver. The 1000 bit/s
channel uses a 17-byte MAC header, a 4-byte computed FCS, a 96-bit generic PHY
header and a 0.1 s preamble. A 100-byte IPv4 packet occupies the radio for
1.164 s. IP and UDP checksums are computed before complete-frame serialization.
Each decodable channel uses one MAC framing profile.

With acknowledgements disabled, the MAC starts backoff immediately when a frame
is available and the local medium is free. It draws uniformly from zero through
the contention window, waits whole slots, freezes the remaining slots on locally
sensed energy or a reception, and resumes once the medium is free. The first
draw uses the simulator RNG, and no backoff draw occurs while the queue is
empty. The fixture uses 0.1 s slots and a fixed contention window of three.

```mermaid
sequenceDiagram
    participant J as Jammer
    participant S as Sensor CSMA
    participant B as Buoy
    J->>S: First transmission, 0.1 to 0.816 s
    Note over S: At 1 s, draw three slots
    J->>S: Energy arrives at 1.17 s
    Note over S: One complete slot, two remain
    J->>S: Energy ends at 1.886 s
    S->>B: Transmit at 2.086 s
```

The runs assert the following observations.

| Runs | Stimulus and observation |
|---|---|
| 0 | Seed 0 draws three slots. One 72-byte UDP payload arrives after the 1.3 s departure and 1.164 s transmission. The fixture checks the 133-byte serialized PHY packet and confirms that idle time causes no RNG draw. |
| 1–2 | Seed 3 gives jammer departures at 0.1 and 1.17 s. The sensor draws three slots at 1 s, retains two after sensing the second transmission, and departs at 2.086 s. In run 2, the sensor sensitivity is above the arriving power. It reports busy without starting reception, yet still freezes and resumes. All three datagrams reach the buoy. |
| 3 | The same signal is below the configured energy detection threshold. The sensor remains idle and departs at 1.3 s. |
| 4 | Seed 3 draws zero slots for an isolated sender, which departs at 1 s. |
| 5 | The jammer signal is already present when the sensor packet arrives at 0.2 s. The sensor waits until the signal ends at 0.816 s, then draws three slots and departs at 1.116 s. |
| 6–8 | Declared FCS, a declared nested IPv4 checksum, and a seven-byte ApplicationPacket fail at their actual serialization paths. Run 9 confirms successful serialization of the minimum eight-byte application packet. |
| 10 | Senders 300 m apart transmit simultaneously with zero backoff. Each departs before energy from the other can arrive. Their signals overlap at the midpoint buoy, producing an incorrectly received frame and no UDP delivery. |
| 11 | The run 1 traffic uses the ALOHA interface instead. The sensor departs immediately at 1 s, and the later overlap causes loss at the buoy. |

```mermaid
sequenceDiagram
    participant A as Sender A
    participant B as Midpoint buoy
    participant C as Sender C
    Note over A,C: Both start at 1 s
    A->>B: Signal arrives at 1.1 s
    C->>B: Signal arrives at 1.1 s
    Note over B: Overlap, erroneous frame, no UDP delivery
    Note over A,C: Peer energy cannot arrive before departure
```

AcousticInterfaceSerialization_1.test separately verifies complete generic PHY
and CSMA frame bytes, address and protocol restoration, the four-byte trailer,
and rejection of a declared FCS. AcousticAloha.test remains the parent profile
control. This CSMA model is an abstract research baseline and its no-ACK
setting performs no MAC retry.

Run the protocol selector and module serialization fixture from the INET
checkout with the matching debug library.

```sh
opp_run_protocol_tests --load . -p inet -m debug --no-build -w '^tests/protocol/acoustic$' -f 'Acoustic(Aloha|Csma)\.test$' --keep-output all
opp_run_module_tests --load . -p inet -m debug --no-build -f 'AcousticInterfaceSerialization_1\.test$' --keep-output all
```
