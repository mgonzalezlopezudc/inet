# Slotted acoustic access design

> **Kind:** decision · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U4 acoustic networking plan](../../../../../plan/pending/u4-acoustic-networking.md)

The slotted access investigation used checkout `f3c7037508d3de6118de629f0e7204e58796ce07` and the existing generic acoustic radio, queue and AckingMac framing. The approved slotted and TDMA MACs both reuse that framing. Each has one pending packet and one access timer.

## Frame and ownership

`AckingMac::encapsulate()` inserts `AckingMacHeader`, which has a registered serializer and an existing generic PHY protocol-group number. Its 23-byte serialized header preserves source and destination MAC addresses, the EtherType and the sender module ID. GenericRadio adds and removes its 12-byte PHY header. The existing `AcousticInterfaceSerialization_1.test` supplies the independent byte vector and the 16-byte undersized-header failure.

An `AckingMac` subclass is the smallest viable reuse boundary for the proposed MAC. It is also a `MacProtocolBase` and already provides interface registration, packet ownership and the actual receive path. Its receive handler casts the sender module to `AckingMac` for unicast frames, so every sender sharing this framing domain must be an AckingMac or subclass. The slotted profiles must fix `useAck=false`; an AckingMac peer with acknowledgements enabled can invoke the inherited direct acknowledgement path and is outside this profile. Use homogeneous no-ACK peers and keep foreign decodable formats on another medium or band.

The subclass must override the immediate-transmission paths. `handleCanPullPacketChanged()` currently calls `processUpperPacket()` synchronously, `handleUpperPacket()` immediately calls `startTransmitting()`, and the inherited transmission-state listener pulls the next packet synchronously when the radio becomes idle. Overriding only `startTransmitting()` leaves the inherited completion listener and acquisition path without the required slot discipline. Override queue notification, upper packet handling, transmission-state handling, self-message dispatch and lifecycle entry as needed. Reuse inherited `encapsulate()`, `decapsulate()`, `dropFrameNotForUs()`, `configureNetworkInterface()` and `startTransmitting()` after the access decision. Do not call the inherited completion implementation when it would immediately pull the next packet.

The queue remains the sole backlog owner. Acquisition takes one packet into `currentTxFrame`, retaining ownership until its one transmission completes or the model is destroyed. Establish an acquiring state before `dequeuePacket()`, because queue callbacks can be synchronous. At transmission, inherited `startTransmitting()` duplicates the owned packet, encapsulates the duplicate and transfers that duplicate down to the radio. On completion, delete the retained original exactly once, restore receiver mode, clear transmitting state, and schedule an eligible later slot for any remaining packet. The access timer is canceled and owned packets released on destruction. Start, stop, crash and restart remain unclaimed until explicitly tested, including timer cancellation and queue ownership.

## Slot decisions

Use parameters for nonnegative epoch, positive slot duration, nonnegative guard, transmission probability, maximum IPv4 MTU and bitrate. TDMA adds positive slot count and an assigned index within that count. Reject nonfinite or unrepresentable values and nonzero radio switching times. The radio's default switching matrix contains zeros, but an example must verify the effective configuration rather than rely on a remote peer's setting.

Let E and S be epoch and slot duration in integer simulation ticks. For an event at tick t, let d = max(t,E) - E. The first candidate index is integer division d/S plus one if d%S is nonzero. Reject addition or multiplication beyond the maximum simulation tick. If that index is no greater than the last evaluated index, advance to the next index using checked arithmetic. Form E + index*S only after checking index <= (maxTick-E)/S. TDMA advances from that candidate to the first congruent assigned index modulo N, with checked index addition. There is no accrued opportunity or recurring event while empty.

Give the access timer a scheduling priority after ordinary queue delivery and radio-completion events. Mark the slot evaluated before callbacks, RNG or dequeue. If a completion or queue notification occurs after that decision at the same tick, it cannot evaluate that index again. A new packet arriving at an unevaluated boundary can schedule a same-tick timer. If a frame is still transmitting when the timer is evaluated, consume the decision and advance to a later slot. Transmission overrides local reception and interrupts it through the radio's existing mode switch.

At probability one, send without an RNG draw. At zero, retain the pending packet without scheduling a recurring timer. For a strict probability between zero and one, draw once per evaluated eligible slot. A rejected decision retains the packet and schedules a strictly later boundary. The last evaluated index is per MAC instance. A timer callback must establish its state before any queue or radio callback can re-enter.

At 1000 bit/s with the 0.1 s preamble, 96-bit PHY header and 23-byte MAC header, the 256-byte IPv4 MTU needs 2.428 s. The declared maximum must satisfy maximum airtime <= slot duration - guard using the actual transmitter's preamble and header/data bitrate semantics. Check guard <= slot before subtraction and avoid overflowing an addition. A 2 s slot with a 0.5 s guard therefore cannot use that 256-byte maximum. For the planned 2 s TDMA fixture, a 77-byte IPv4 MTU gives a 0.996 s maximum and accommodates the 44-byte UDP/IP test datagram. These bounds cover the declared IPv4 MTU. Direct oversized MAC injection needs its own actual-frame check.

## Queue and completion probe

Two debug runs adapt run 9 of `AcousticAloha.test` without modifying the repository fixture. The first transmission starts at 1.2 s and ends at 1.932 s. In the first run the second application send is at 1.932 s. Its UDP and IPv4 events reach the queue after the radio completion event at that same timestamp. The queue push calls the active sink synchronously and the packet is pulled before the push-ended observer runs. A first scratch assertion expecting queue occupancy one at that signal failed; a corrected assertion observed zero. The second frame starts once at 1.932 s.

In the second run, the second send occurs one nanosecond before completion. The queue holds one packet before 1.932 s. During the radio transmission-completion event the inherited listener restores RX, pulls that packet synchronously and starts the next transmission at 1.932 s. Both runs reach the existing fixture assertions for two sensor departures and return to RX at 2.664 s. They demonstrate two actual callback orders for the immediate ALOHA parent. They do not execute the proposed slotted state machine.

The adapted sources and traces are in `/tmp/inet-slotted-handoff.KmiZro/AcousticAloha/`. `tie.log` records same-timestamp queue arrival after completion and `tie-queued.log` records the packet queued one tick before completion. Each was compiled with OMNeT++ 6.5.0 in debug against `src/libINET_dbg.so` and run with configuration General, run 9, nanosecond resolution and signal checks.

## Required implementation checks

- Half-slot enqueue with probability one transmits at the next boundary with zero RNG draws. Probability zero holds pending and residual queue without recurring events. A fixed intermediate seed supplies expected draw and decision times.
- Exercise an arrival before the access event, an arrival after an already evaluated same-time event, an empty unevaluated boundary, a busy-transmitter skip and a transmit-completion tie. Assert one decision and at most one transmission per slot, state before synchronous pull, and release after drain.
- Reject invalid epoch, duration, guard, probability, index and overflow. Cover exact and adjacent ticks, the maximum representable boundary, and the next unrepresentable multiplication or index.
- For TDMA, use two 2 s slots and a 0.5 s guard with a maximum frame duration below 1.5 s. Check A at epoch and epoch+4 s and B at epoch+2 s. A separate asymmetric-propagation geometry must produce overlapping arrivals and an incorrectly received frame.
- In both profiles, interrupt an actual locally ongoing reception at the access boundary, and include a no-transmission reception control. Verify TX and RX completion events, actual frame bytes and destination delivery independently.

## Implementation verification

The approved implementations are in [AcousticSlottedAlohaMac.cc](../../../../../src/inet/linklayer/acoustic/AcousticSlottedAlohaMac.cc)
and [AcousticTdmaMac.cc](../../../../../src/inet/linklayer/acoustic/AcousticTdmaMac.cc).
Both bind the existing GenericRadio and GenericTransmitter, check for zero
radio switching delay, and enforce the single configured packet bitrate.
The declared MTU determines the maximum frame duration. A different
per-packet bitrate request raises a configuration error because it could
invalidate the slot bound. The maximum-duration calculation converts PHY
header and data times to simulation ticks separately, matching
`GenericTransmitter`. For example, at 56 Gbit/s, a 96-bit PHY header and
536 data bits consume 2 ns and 10 ns respectively at nanosecond
resolution. Rounding their sum once would allow a frame in an 11 ns slot.
Both MACs reject that configuration. Oversized MAC inputs are dropped at the
MAC queue handoff before any transmission. The profiles are selectable
within the existing `AcousticNetworking` feature and examples.

OMNeT++ 6.5.0 debug verification compiled the two production MAC sources
into `libAcousticSlots_dbg.so` against the working-tree
`src/libINET_dbg.so`. The tests loaded that binary and the production NED
types. The native run directory is
`/opt/workspace-opt/inet-slotted-verification.Ixnu2i`. The exact per-test
selectors were the paths below, with the run arguments in each artifact.

| Category | Test | Result |
|---|---|---|
| Protocol | [AcousticSlottedAccess.test](../../../../../tests/protocol/acoustic/AcousticSlottedAccess.test) | Runs 0–10 passed. See the [slotted ALOHA reviewer notes](../../../../../tests/protocol/acoustic/slotted-access.md). |
| Protocol | [AcousticTdma.test](../../../../../tests/protocol/acoustic/AcousticTdma.test) | Runs 0–5 passed. See the [TDMA reviewer notes](../../../../../tests/protocol/acoustic/tdma.md). |
| Module | [AcousticSlotConfiguration_1.test](../../../../../tests/module/AcousticSlotConfiguration_1.test) | Nine invalid configurations and an injected 500 bit/s frame produced the expected diagnostics on the final feature-scoped debug library. The integrated debug run passed the preceding eight cases. |
| Unit | [AcousticSlotTiming_1.test](../../../../../tests/unit/AcousticSlotTiming_1.test) | The integer-tick cases passed. |
| Protocol control | [AcousticAloha.test](../../../../../tests/protocol/acoustic/AcousticAloha.test) | Runs 0–9 passed. |
| Module control | [AcousticInterfaceSerialization_1.test](../../../../../tests/module/AcousticInterfaceSerialization_1.test) | Existing complete-frame serialization vectors passed. |

The protocol cases ran at nanosecond resolution with
`--check-signals=true`. Slotted ALOHA used seed 4 on the isolated MAC RNG
stream for normal probabilities and seed 1 for the busy-radio check.
TDMA used the default seed mapping. The production plugin build was
`opp_makemake -f --make-so -o AcousticSlots -I"$repo/src" -L"$repo/src" -lINET_dbg`
followed by `make -j2 MODE=debug`. The native harness used the same
source include and library paths to generate and compile each test.
From the run directory, the test command was
`opp_test run -w "$run_dir/tests" -p "$name/${name}_dbg" -a -n "$repo/src:." -l "$run_dir/lib/libAcousticSlots_dbg.so" --check-signals=true -- "$repo/$test_path"`.
Each test path returned exit status zero after applying the assertions
and, for the configuration test, checking the expected errors. The
slotted, TDMA and initial configuration cases also passed on the
integrated library with the same test generation and run command after
removing the plugin and using an `integrated` subdirectory of the run
directory. A subsequent run of both 11 ns cases against that earlier
integrated library reproduced the rounding error. Its output is under
`rounding-before`.
Logs are `$run_dir/$name.run.log` and detailed output sits in
`$run_dir/tests/$name/test.out` and `test.err`.

The example command ran from [examples/acousticnetwork](../../../../../examples/acousticnetwork/README.md)
with `opp_run_dbg -u Cmdenv -n "$repo/src:$repo/examples" -l "$repo/src/libINET_dbg.so" -l "$run_dir/lib/libAcousticSlots_dbg.so" -f omnetpp.ini -c "$config" --result-dir="$run_dir/final-example-$config" --check-signals=true`.
`SlottedAloha` delivered one datagram and `StaticTdma` delivered three. The
three original configurations each ran both original profiles with their
previous receive counts. These eight example runs also passed with the
integrated library. Per-configuration logs and scalars are in the same
run directory.

The following comparisons ran the same example configuration at run 0
with seed 0 for 30 s. The control changed only the WLAN type on the command
line. The datagram size, arrival geometry and offer times were identical
within each comparison.

| Workload and profile | Departures | Sink receipts | Delivered |
|---|---|---|---:|
| SlottedAloha example, unslotted control | 1 s | 2.096 s | 1/1 |
| SlottedAloha example, slotted ALOHA | 2 s | 3.096 s | 1/1 |
| StaticTdma example, slotted ALOHA control | 2, 2 and 6 s | 7.096 s | 1/3 |
| StaticTdma example, static TDMA | 2, 4 and 6 s | 3.096, 5.096 and 7.096 s | 3/3 |

Use the integrated example command above with `-r 0`,
`--cmdenv-express-mode=false` and the respective control override
`--**.wlan[*].typename="AcousticInterface"` or
`--**.wlan[*].typename="AcousticSlottedAlohaInterface"`. Pass the override
as one shell argument and preserve the quotes around the NED type.
`integrated/matched-*` retains each trace and scalar output. These are
fixed-stimulus checks. They establish the departure and delivery changes
for those runs. Synchronization and lifecycle restart remain outside the
verified scope.

## Independent feature build

The private copy at `/opt/workspace-opt/inet-slotted-verification.Ixnu2i/isolated`
used the working source and feature declarations with freshly compiled
debug objects. The build selection came from
`opp_featuretool disable -f all` followed by
`opp_featuretool enable -r AcousticNetworkingExamples`. The selected
features were Acoustic, AcousticThreshold, AcousticNetworking,
AcousticNetworkingExamples, AckingMac, CsmaCaMac, GenericRadio, Ipv4,
Loopback, Mobility, PhysicalLayerCommon, PhysicalLayerWirelessCommon,
Queueing and Udp. JANUS, VDES, Power, the acoustic energy example and the
networking showcase were disabled. Shared wireless code still provided
its energy-consumer class. The scoped library contained the two slotted
MAC implementations and had no JANUS, VDES or Power-storage
initialization symbols.

`nice -n 8 make -j3 MODE=debug` built the closure. After the same
two source corrections described above were copied in, the run used
`nice -n 8 make -C "$isolation/src" -j2 MODE=debug` to recompile those
objects and relink. Both builds returned zero. The final library
SHA-256 was
`da71f9c4bc1e0750f01426db02135bfe74ed0f977b5103acd01a4c968ac4afb7`.
The sibling `isolated-features.log`, `isolated-build.log`,
`isolated-relink.log` and `isolated-library.sha256` files retain the
configuration and build results.

Eight native fixtures passed using the private `src` library and NED
root. The exact protocol paths were `tests/protocol/acoustic/AcousticAloha.test`
(10 runs), `AcousticCsma.test` (9 successful runs and 3 expected errors),
`AcousticSlottedAccess.test` (11 runs) and `AcousticTdma.test` (6 runs).
The module paths under `tests/module/` were `AcousticInterface_1.test`,
`AcousticInterfaceSerialization_1.test` and
`AcousticSlotConfiguration_1.test` (10 expected errors). The unit path
was `tests/unit/AcousticSlotTiming_1.test`. The native harness command
above used `$isolation/native-tests` as its work directory,
`$isolation/src` as the include, library and NED roots, and replaced the
plugin with the scoped INET library. It set
`OMNETPP_NED_PACKAGE_EXCLUSIONS` to the semicolon-separated contents of
`$isolation/.nedexclusions`. The selected paths and per-file test output
are recorded in `isolated-tested-paths.log` and
`isolated-<testname>.run.log`. All eight example runs also passed with
the scoped library. The source and sink counts matched the integrated
debug controls and are available in the private `example-*` directories.

The official smoke discovery command
`opp_run_smoke_tests --load . -p inet -m debug --no-build --dry-run -w '^examples/acoustic(network|energy)$'`
selected all five acoustic networking example configurations and excluded
the energy example. After disabling `AcousticNetworkingExamples` in the
private copy, the same selector found zero configurations. Both discovery
commands returned zero. The private example feature was then reenabled.
The selection output is in `isolated-smoke-examples-on.log` and
`isolated-smoke-examples-off.log`.
