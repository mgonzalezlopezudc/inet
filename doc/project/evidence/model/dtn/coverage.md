# DTN research model coverage

> **Kind:** measurement · **Status:** snapshot 2026-12-11 · **Seal:** none · **Owns:** — · **Stands on:** [BPv7 wire profile](../../protocol/bpv7/standards.md)

At implementation parent `1c42ceef0f`, the U9-C1 codec passed the native `BundleEncoding_1.test` using OMNeT++ `opp_test` in an isolated work directory and a shared test library compiled with the new codec and the existing INET release library. The test covers serialization, parse dispositions, raw flags and ADU offsets. The BPA, store, convergence layer and peer delivery have separate verification requirements.

The codec takes typed primary fields and produces a contiguous wire value. On decode the returned payload offset and length refer to the caller’s original bytes. This keeps CRC and block ownership local to the codec. The forwarding path can retain the original bundle to preserve unrecognized bits. INET packet chunk representation will be evaluated with its first transport caller.

The byte count is available before serialization. The encoder and decoder bound the wire size to 65,507 bytes and the decoder also accepts a tighter caller-supplied limit. The current reader has fixed nesting depth and uses the finite wire input to limit the number of canonical block numbers it tracks. The bundle-size bound describes serialized bytes.

The wire probe used this sequence with OMNeT++ and the repository libraries on the executable and library paths.

```sh
repo="$PWD"
probe="$(mktemp -d)"
mkdir "$probe/work"
opp_test gen -w "$probe/work" "$repo/tests/unit/BundleEncoding_1.test"
clang++ -std=c++17 -Wall -Wextra -Werror -fPIC -shared \
    -I "$repo/src" -I /home/miguel/omnetpp/include \
    "$probe/work/BundleEncoding_1/test.cc" \
    "$repo/src/inet/applications/dtn/BundleEncoding.cc" \
    -L "$repo/src" -lINET -L /home/miguel/omnetpp/lib -loppsim -loppcommon \
    -o "$probe/libinet_u9_test.so"
opp_test run -w "$probe/work" -p /home/miguel/omnetpp/bin/opp_run \
    -a -u Cmdenv -l "$probe/libinet_u9_test.so" -- "$repo/tests/unit/BundleEncoding_1.test"
```

The codec test passed.

## UDP path qualification

A temporary two-host StandardHost fixture sent codec bytes through a real `UdpSocket` and PPP interface. The socket bound to port 9010 and sent to port 9020 using IPv4. Both packets set `FragmentationReq.dontFragment`. The two PPP interfaces had IP MTU 87 B, bitrate 1 Mbit/s and propagation delay 1 ms. The 59 B bundle formed an 87 B datagram. The PPP model added 5 B of header and 2 B of trailer, making the predicted delay 1 ms + 94 × 8 µs = 1.752 ms. The sole UDP delivery arrived at 1.001752 s for a 1 s departure. The receiver checked `L3AddressInd`, `L4PortInd` and exact bundle bytes. IPv4 rejected the other datagram at 88 B and generated the logged ICMP Packet Too Big indication with MTU 87 B. C3 still needs the CLA handoff, peer configuration and contact scheduling tests.

The fixture, source, INI and full event log are retained in `/tmp/inet-u9-wire.z97WTS/udp/`.

## Bounded volatile store

The store keeps one entry per bundle identity. Releasing wire bytes leaves the identity reserved until expiry. Admission expires old entries before checking either capacity. Each entry expires at creation plus lifetime plus one DTN millisecond. Only retained wire bytes contribute to the byte count.

The native `BundleStore_1.test` passed against both existing debug and release libraries in isolated harnesses. It covers exact and independently exhausted capacities, conflict versus duplicate, tombstone-only duplicate, and admission at 3000 ms and 3001 ms before a separate expiry callback. Debug artifacts are in `/tmp/inet-bundle-store.fPgf5x/BundleStore_1`. The agent adds pre-serialization capacity checks using the same store limits.

## Local bundle agent

The local agent uses typed requests and replies over zero-delay fixture gates. Producer IDs and configured service endpoints map to gate indices. Active consumers register on the service gate. A local acceptance returns the assigned identity and then emits the owned ADU message to an active consumer, or retains the bundle for later registration. The agent tracks only destinations and identities for pending local deliveries. The store owns the wire records. After delivery the store releases the wire and retains its tombstone.

The native release `BundleAgent_1.test` passed with a separate shared test library containing the agent, generated control messages, store and codec. The test exercises two producers at the same tick, duplicate registration, unknown service, producer gate mismatch, capacity refusal, retained conflict, tombstone-only duplicate, expiry before admission at the same tick, stop/start and crash/start at a shared creation time. The expiry timer uses a later scheduling priority than ordinary input, with an explicit sweep before admission. The resulting conservation is six accepted = four delivered + one expired + one discarded at stop. The test also observed six refusals, two duplicates, one conflict, one remaining tombstone and zero retained records.

Release artifacts are in `/tmp/inet-u9-wire.z97WTS/work/BundleAgent_1`. The integrated debug rerun passed, with artifacts in `/tmp/inet-u9-debug.8TCkTb/BundleAgent_1`. Running the release fixture with `--simtime-resolution=10ms` failed at agent initialization with the expected one-millisecond representability diagnostic. `BundleEncoding_1.test` and `BundleStore_1.test` passed in the corresponding isolated harnesses. This fixture exercises local handoff and lifecycle. The transport probe above qualifies the UDP path separately for C3.

## Configured contacts and replication

The local UDP convergence layer combines configured peer tuples, explicit path MTUs, half-open contact windows and a shared pacing timer. Static next hops are the default. The opt-in blind replication policy replaces that filter with all eligible peers. The BPA owns the retained wire and provides bounded forwarding metadata. The CLA sends a copy through its bound socket and records the local disposition. No peer acknowledgement enters these decisions.

The native release harness passed `BundleContacts.test` (eight cases), `BundleFormat.test` (four cases), `BundleBlindReplication.test` (three cases) and the repeated `BundleAgent_1.test`. The real wire paths use IPv4 over PPP. The tests verify 5 s and 25 s submission, the independent 1.752 ms hop delay, local size refusal and downstream DF rejection, received-after-close acceptance, adjacent windows, shared pacing, peer guards, CRC and malformed wire refusal, and unrecognized bit preservation. The diamond fixture records exact wire bytes and timestamps for five normal submissions, six with the reverse window and four with the full relay. It verifies one destination handoff in each run. A separate configuration with overlapping windows for one peer failed at CLA initialization with the expected diagnostic.

Native logs and scalars are in `/tmp/inet-u9-wire.z97WTS/work/`. The standalone overlap diagnostic is `/tmp/inet-u9-wire.z97WTS/overlap.log`. [Contacts](../../../../../tests/protocol/dtn/bundle-contacts.md) · [Wire format](../../../../../tests/protocol/dtn/bundle-format.md) · [Replication](../../../../../tests/protocol/dtn/bundle-blind-replication.md).

## Standalone collection showcase

The `Delivered` and `Expired` showcase configurations both ran with the isolated release library and the wired showcase NED path. The analyzer reconciled one generated and accepted identity with one delivery at 25.001752 s in the positive run. The defined age interval spans 4.998248 s of the 30 s run, with mean age 26.500876 s and area 132.457950465248 s². The expiry run recorded 59 bundle bytes expired at the sender and relay, no second submission, no destination delivery and zero age coverage. The logs and scalars are in `/tmp/inet-u9-wire.z97WTS/showcase/`. [Showcase and analyzer](../../../../../showcases/dtncollection/README.md).

## Investigations

The copy-credit analysis identifies the two indistinguishable loss histories and tests conservation for a four-credit fixture. The standards investigation identifies proposed TCPCLv4 and BPA work, including exact contact and session-init bytes and split/coalesced stimuli. The investigations define gates for future implementations. [Copy-credit ambiguity](spray-and-wait-investigation.md) · [Future standards acceptance](../../protocol/bpv7/future-acceptance.md).

## Static contact plans

[Scheduled forwarding](../../../../../tests/protocol/dtn/bundle-scheduled-routing.md)
checks the UDP path, wire and contact accounting, including local capacity
and incompatible TCPCL configuration. Predicted service does not alter PPP
serialization. A plan without a timely path leaves the record for expiry.

[Retention controls](../../../../../tests/protocol/dtn/bundle-scheduled-retention.md)
cover return-path suppression after a missed forecast, CLA rebind, local
report generation and the separate return contact needed for receipt.

The [collection comparison](../../../../../showcases/dtncollection/README.md)
uses matched contact times for static, blind, credit-based and scheduled
routing. Its late-contact controls distinguish first-hop cost from delivery.
