# Acoustic IPv4 networks

These examples use existing IPv4, UDP and acoustic radio modules. Select a run
of each configuration to choose `AcousticInterface` or
`AcousticCsmaInterface`. The two profiles use different MAC framing and are
configured on separate runs. Each profile uses a 1 kbps radio, a 256-byte IPv4
MTU, a 0.1 s preamble and 1500 m/s propagation. The runs use computed IPv4 and
UDP checksums because they serialize complete frames.

```sh
inet -u Cmdenv -f omnetpp.ini -c PointToPoint -r 0
inet -u Cmdenv -f omnetpp.ini -c PointToPoint -r 1
inet -u Cmdenv -f omnetpp.ini -c SharedChannel -r 0
inet -u Cmdenv -f omnetpp.ini -c StaticRelay -r 0
python3 verify.py
```

PointToPoint sends one packet between stationary nodes 150 m apart.
SharedChannel has two senders on the same acoustic medium and illustrates
the effect of overlapping transmissions and local carrier sensing.
StaticRelay forwards one UDP datagram from `10.1.0.1` through a router to
`10.2.0.2`, using explicit routes and a separate acoustic medium on each
hop. The sender sets IPv4 TTL 8. The relay decrements it to 7 before the
second transmission. The destination records the packet sequence number.
The relay uses static routes configured for this geometry.
The verification script runs both profiles on all three networks and checks
the relay packet name, its two transmissions and its TTL on delivery.

The `SlottedAloha` and `StaticTdma` runs choose separate ideal-clock
interfaces. Both use a 77-byte IPv4 MTU, 2 s slots and a 0.5 s guard. A
49-byte UDP payload occupies the full IPv4 MTU and takes 0.996 s of radio
airtime including the MAC header, PHY header and preamble.

```sh
inet -u Cmdenv -f omnetpp.ini -c SlottedAloha
inet -u Cmdenv -f omnetpp.ini -c StaticTdma
```

In `SlottedAloha`, the datagram queues at 1 s and transmits at the first slot
boundary at 2 s. The default transmission probability is one. In
`StaticTdma`, sensor A owns the first slot in each 4 s cycle and sensor B
owns the second. Both are 150 m from the sink, so their signals arrive 0.1 s
after the respective departures. The schedule assumes a shared simulation
clock. An asymmetric geometry can produce overlapping arrivals at the sink.

With OMNeT++ 6.5.0 in a debug run, the trace showed the following events for
the packet named `relay-observation-0`.

| Profile | Sensor TX start | Relay TX start | Sink receipt | Delivered TTL |
|---|---:|---:|---:|---:|
| ALOHA | 1 s | 2.28 s | 3.56 s | 7 |
| CSMA | 1.3 s | 2.564 s | 3.828 s | 7 |

Both hops are 150 m. The traces were produced using run 0 for ALOHA and run
1 for CSMA with the default seed mapping.

The transmit power, noise and propagation model are synthetic reference
parameters. Run `showcases/acousticnetwork` for repeated comparisons with
explicit offered loads and electrical energy accounting.
