# Wired observation gateway design probe

> **Kind:** decision · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U6 maritime integration plan](../../../../../plan/pending/u6-maritime-integration.md)

U6-C0 selects the wired UDP composition for the first observation gateway. The probe used repository HEAD `6e6b1a48fca53759d58172ec5a28666baebd36f4`, OMNeT++ 6.5.0 and Ubuntu clang 21.1.8. The implementation and acceptance checks in U6-C1 remain future work.

## Composition

A `StandardHost` buoy has two Ethernet interfaces and one gateway app in `app[0]`. The app implements `IApp`. Its two `UdpSocket` objects share the app's `socketOut` gate and receive indications at `socketIn` through the host's `at` message dispatcher. Each socket has a distinct socket ID. Route incoming indications with `belongsToSocket()`, then pass the indication to the matching socket's `processMessage()`.

The probe uses two directly connected /24 networks. The sensor is `10.1.0.1:1000`, the buoy ingress is `10.1.0.2:2000`, the buoy egress is `10.2.0.1:2001` and the shore sink is `10.2.0.2:3000`. The two links use `EthernetLink` at 100 Mbps. `Ipv4NetworkConfigurator` assigns the specified addresses with default and static route generation disabled. The connected interface routes suffice for these two hops. The buoy has IPv4 forwarding disabled and the app terminates and recreates the UDP datagram.

The ingress callback owns the received packet. A forwarding implementation creates a new packet containing the validated observation record and passes that new packet to the egress socket. Do not copy the received packet's network, transport, interface or socket indication tags to the new packet. `UdpSocket::sendTo()` adds destination and socket request tags and sends the packet through the app gate. A successful return records a local submission. It does not report delivery. The receiver callback owns and deletes its incoming packet.

Both buoy Ethernet interfaces reported a 1500-byte IP MTU. For a no-options IPv4 datagram the wired fixture may configure a maximum observation payload of 1449 bytes: 1500 minus 20 bytes IPv4, 8 bytes UDP and the 23-byte observation header. The probe sent a 3-byte payload; the 1449/1450-byte boundary and fragmentation behavior require the U6-C1 tests.

The app and its codec should be in a separate `MaritimeObservationGateway` feature requiring `Ipv4 Udp`. The wired test configuration also needs `Ethernet` and the host's ordinary transitive features. Exact feature-on and feature-off builds and discovery remain to be verified in C1. Neither JANUS nor VDES is required for the wired fixture.

## Record

The selected version 1 header is 23 bytes, encoded in network byte order. It contains version as one byte, source ID as four bytes, sequence as eight bytes, creation time as eight nanoseconds-since-simulation-epoch bytes, and payload length as two bytes. Source ID must be nonzero. Time conversion must be exact and reject negative, future or unrepresentable creation times at the receiving application. The authoritative queue, expiry, duplicate and accounting rules are in U6 §2.

For version 1, source 42, sequence 1, creation time 1,000,000,000 ns and payload `aa bb cc`, the independent byte vector is:

```text
01 00 00 00 2a 00 00 00 00 00 00 00 01 00 00 00 00 3b 9a ca 00 00 03 aa bb cc
```

The 23-byte header plus 3-byte payload totals 26 bytes. This is a project-defined record. The probe compared these literal bytes at both callbacks; it did not exercise a `MarineObservationHeader` serializer or deserializer.

## Timer, ownership and stop handoff

Use the plan's one service/expiry timer. Its scheduling priority follows ordinary completed receive events. At an eligible event expire all due records and submit at most the FIFO head. On otherwise valid ingress, expire every due record before checking the record and byte capacities. A failed submission before ownership transfer becomes `localDrop`; an accepted submission is counted once even though it may later be lost. At a service-time arithmetic overflow, complete the current eligible attempt and make subsequent service unavailable, while continuing representable expirations. These are C1 implementation requirements and were not exercised by the UDP smoke probe.

An `ApplicationBase` gateway closes admission at entry to `handleStopOperation()`, cancels its timer, accounts for due and remaining records, and initiates closure for both sockets. Track outstanding close indications by socket ID and finish the delayed stop operation only after both expected callbacks, using the existing lifecycle completion mechanism. `UdpSocket::close()` sends a close request and marks the local socket closed before the indication arrives. The UDP module later sends one `UDP_I_SOCKET_CLOSED` indication per request. While the app is in `STOPPING_OPERATION`, the operational mixin still dispatches incoming messages. A previously queued data indication can therefore reach `socketDataArrived()` after the admission cutoff. Delete that packet and count `discardedAfterStop`, while continuing to process socket close and error indications. C1 must test the actual late-data and node lifecycle sequence. The probe below closes both sockets after delivery, and confirms two callbacks. It does not initiate a node lifecycle operation or inject late data.

## Probe result

The temporary fixture is retained in `/tmp/inet-u6c0-NA5bnUd1/`. It contains `probe.ned`, `probe.cc`, `omnetpp.ini`, `run-debug.log` and `run-release.log`. Both runs used `General`, run 0, the default seed set, nanosecond resolution and a 3-second limit. Each mode sent one 26-byte record at 1 second. Both the buoy and shore compared its bytes, source and destination addresses, and ports to the expected values. The buoy observed two independent close indications at 2 seconds. Debug and release each finished normally with one received record at the buoy and one at shore.

| Mode | Effective runner and INET library | Result |
|---|---|---|
| Debug | `opp_run_dbg`, `src/libINET_dbg.so` | Pass, exit 0 |
| Release | `opp_run_release`, `src/libINET.so` | Pass, exit 0 |

The fixture was built and run in its temporary directory with `source /home/miguel/omnetpp/setenv -q`. For debug, `opp_makemake -f --make-so -o GatewayProbe -I/opt/workspace-opt/inet-maritime/src -L/opt/workspace-opt/inet-maritime/src -lINET_dbg` was followed by `make MODE=debug -j2` and `opp_run_dbg -u Cmdenv -l ./out/clang-debug/GatewayProbe -n .:/opt/workspace-opt/inet-maritime/src -f omnetpp.ini -c General -r 0`. Release used `-lINET`, `make MODE=release -j2`, `opp_run_release` and `-l ./out/clang-release/GatewayProbe`. The `.oppfeaturestate` SHA-256 was `e6159067133aa4af33bb2278a01ab8fb94d4adb0bd055604ec869d1c7463dd05`; this was the active feature configuration, with JANUS and VDES enabled. The probe did not perform feature-off builds.

The first debug launch failed during initialization because the probe library linked the release INET library together with debug OMNeT++. Linking the probe against `libINET_dbg.so` fixed the mismatch. A forced rebuild regenerated unchanged message outputs in the checkout. The final successful debug and release logs are the evidence for the two modes above.
