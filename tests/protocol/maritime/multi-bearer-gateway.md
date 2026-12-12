# UDP and terrestrial VDE observation selection

The opt-in `MarineMultiBearerGateway` uses the existing observation FIFO and
one service timer. Its inherited socket gates connect to the host's UDP
dispatcher. Additional TER command and indication gates connect to the
local VDE equipment's existing service gates. The fixture extends
`StandardHost` and `VdesVessel` to expose those gates.

The FIFO head uses the first eligible configured bearer. UDP eligibility
checks the configured IPv4 path MTU and the actual socket and output gate.
TER eligibility checks the 217-byte limit for acknowledged Link ID 17,
binding state and the single outstanding slot. Open service windows are
half-open, and both bearers share one pacing deadline. A record is refused
at admission if neither bearer supports its serialized size. Queued
expiry is exclusive and is evaluated before service.

The fixture places 194 B and 195 B application records into a gateway with
a 246 B UDP path MTU. With TER available at 2 s and UDP available at 4 s,
the smaller record can use TER immediately. If the larger record arrives
first, both records wait and use UDP at 4 s and 5 s. Another configuration
opens both windows at 2 s and gives UDP priority. Separate controls cover
expiry with both windows closed, refusal of a 196 B payload and a
successful TER completion with no TER arrival at the shore sink.
The monitor verifies that the UDP submission precedes the TER
completion and can proceed while that request is outstanding. In the
one-record queue test the second ingress arrives at 5 s, the first
record's deadline. A 246 B IPv4 datagram needs 21.76 μs including Ethernet
and PHY overhead at 100 Mbit/s, plus 50 ns channel delay. The second
source generates at 4.99997819 s to exercise exact equality.

Graceful gateway stop keeps the original TER socket through its terminal
callbacks and close confirmation while the TER MAC stays operational.
Restart binds a fresh socket. The test replays a genuine interrupted
indication from the first socket after the second request reuses the same
request ID. The selector checks socket identity before callback dispatch.
The stop-at-initialization control also checks that the gate handles a
bind already in flight and reconnects before receiving data.

The lifecycle cases submit the first TER request at 2 s and stop the
gateway at 3 s. They check one interrupted request, one close
confirmation, two successful binds, and rejection of the old socket's
late indication. The second request's terminal result and final shore
receipt are checked independently.

| Case | Lifecycle schedule | Second submission and expected outcome |
|---|---|---|
| App restart | Stop and start the gateway application. The MAC stays up. | Submit at 6 s, complete successfully and deliver once. |
| Coordinated restart | Stop and start the gateway and vessel with one staged operation. | Submit at 6 s and expire at 35 s with zero shore deliveries. |
| Staggered restart | Stop the gateway, then the vessel 1 ms later. Start the vessel at 4 s and the gateway at 4.5 s. | Submit at 10 s and expire at 39 s with zero shore deliveries. |
| Staggered restart with bulletin reacquisition | Repeat the staggered schedule with the base station bulletin interval set to two frames. | Submit at 10 s after receiving the new bulletin. Complete successfully and deliver once. |

After an app-only crash from the bound state, the selector aborts the
outstanding request and asks the running TER MAC to close the old socket.
A successful close confirmation for that socket releases the restart
guard. The recovery case crashes at 3 s and restarts at 4.5 s. It checks
one aborted request, two discarded indications from the old socket,
one successful completion on the replacement socket and one shore
receipt.

Four refusal runs attempt startup before close confirmation, after the
test drops a real confirmation, after a crash with a bind still in
flight, and after the lifecycle operation crashes both the app and the
MAC. The fixture checks the restart error separately in each run. [Implementation evidence](../../../doc/project/evidence/model/acoustic/heterogeneous-gateway-design.md#bound-application-crash-recovery).
## Separate shutdown commands at the same tick

The two cases stop the vessel and gateway separately at 3 s, with the
commands in opposite orders. In both cases the gateway's close crosses
the application gate after the MAC has stopped. On the parent, the MAC
dropped it and the gateway's 4.5 s startup failed because its shutdown was
still pending.

Graceful TER shutdown now reports one interrupted result for each
outstanding application request. It releases the binding and retains
the released socket ID through the shutdown tick so that a close already
in flight can receive confirmation. The matching close consumes this
allowance. Start clears it, and crash does not create it.

Each case checks a single interrupted request at 3 s, a close
confirmation, a new binding, a new request at 10 s, one successful TER
completion and one final shore receipt. A deliberately replayed old
indication is counted once as stale. The fixture uses a short bulletin
interval so the vessel can reacquire before the second service window.
The existing staggered, coordinated and crash controls exercise other
operation orders.

Verification used `MarineMultiBearerGateway.test` and
`MarineVdeTerGateway.test` through native `opp_test`, seed zero, with
fresh debug and release libraries. The parent release run loaded
`21e26bdb81` and reproduced both startup failures. The same fixture on
the updated builds passed both orders. Build and run logs are in
`/tmp/inet-u16-same-tick.zNYdL2`. Related native debug controls
`M20922VdeTerSessionLifecycle.test` and `M20922VdesAisAsmRestart.test`
also passed.
