# Binary Spray and Wait transfer qualification

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U9-C5](../../../../../plan/pending/u9-delay-tolerant-networking.md#u9-c5--plan-qualify-bounded-copy-spray-and-wait-transfer-semantics)

[Spyropoulos, Psounis and Raghavendra, Definition 3.2](https://courses.cs.duke.edu/fall05/cps296.1/papers/paper-SpyPso.pdf) splits a holder's credits into floor and ceiling halves when the peer has no copy. A holder with one credit can only forward directly to the destination. The paper's encounter abstraction does not resolve a delivered transfer whose confirmation was lost.

The current [UDP convergence layer](../../../../../src/inet/applications/dtn/BundleUdpCla.cc) accounts for local socket submission separately from peer admission. The receiver can also refuse a bundle at its store. With four credits at A, a 2-credit transfer to B can be accepted with the reply lost. Refunding those two credits at A leaves six usable credits. Treating every local submission as peer admission also fails when the data packet is lost.

A candidate bounded-loss service debits A before releasing the transfer and gives the offer an immutable identity bound to the bundle, sender and recipient. B admits those credits at most once. The transfer can be retried only to B under the same identity, including after a lost reply. Timeout ends attempts and leaves the transferred credits debited. This can strand credits when the offer never reaches B, so the service cannot guarantee delivery. Duplicate suppression must survive the supported lifetime of that identity. Volatile restart requires a separate rule before a node may accept retries or reissue credit for the same bundle.

The sum of spendable and debited-but-unadmitted credits is bounded by the
initial budget. A first admission moves credits from the latter category
to the former. Replays, replies and timeouts create none. The receiver
would need an atomic store admission and transfer-ledger update to hold
that invariant after failure. The first prototype can restrict transfers
to a run with no volatile restart. A restart-capable profile needs retained
admissions and debits or an explicit rule excluding their old offers.

| Synthetic control | Spendable A | Spendable B | Outcome |
|---|---:|---:|---|
| Before transfer | 4 | 0 | All credits at A |
| After first send, packet lost | 2 | 0 | Two unresolved credits |
| Retry admitted, response lost | 2 | 2 | Four usable credits |
| Same transfer arrives again | 2 | 2 | Duplicate gives zero credit |
| No attempt ever reaches B | 2 | 0 | Stop retrying with two stranded credits |

The [bounded state probe](verify_spray_wait_credit.py) checks one two-credit
offer with at most two copies in flight, store refusal, loss, replays and
delivery after timeout. All 15 reachable states preserve the budget of
four. A refund upon timeout gives six in the reachable case where the
peer admitted the offer and its reply was lost.

The contract needs fault injection through the actual CLA before a
production change. U9-C6 is independent. Track BP fragmentation, age
and reporting separately from either convergence-layer extension.
[RFC 9174](https://www.rfc-editor.org/rfc/rfc9174.html) · [RFC 9758](https://www.rfc-editor.org/rfc/rfc9758.html) · [RFC 9172](https://www.rfc-editor.org/rfc/rfc9172.html)

## Peer admission and retained restart

The candidate uses one configured peer binding per transport endpoint.
An offer identifies the sender, recipient and monotonically allocated
transfer sequence. Its immutable contents bind the BP identity, credit
amount, bundle bytes and original expiry. The proposed receiver retains an
admission record per accepted offer and an index by bundle identity.
An exact replay gets the recorded acceptance even after its credits have
been used. A changed offer under the same identity is a conflict. An
independent offer for an already admitted bundle is refused, including
after removal from the forwarding store. Capacity refusal leaves both
stores unchanged. Admission, the duplicate record and the credit grant
must commit atomically before an acceptance can be emitted.

The reference restarts the receiver session while retaining those stores.
It exercises admission at the configured peer, conflicts, capacity after
onward transfer, replay one tick before expiry and rejection at expiry.
A new identity fits after expiry reclaims the previous entry. The
volatile-store control accepts the old offer again after onward transfer,
which can mint the same credits a second time. A native design must also
retain the sender's debit and monotonic identity across any supported
restart. Without retained state, restart cannot reopen the credit service
for old offers.

The proposed private service uses a dedicated port and static peer
bindings. Its 24-byte network-order header carries version (u8),
operation (u8), credit count (u16), peer sequence (u64), exclusive
expiry in a shared simulation time domain (u64), and bundle byte
count (u32). Operation 1 carries one bundle and operation 2 echoes
its sequence, credits, and expiry with zero bundle bytes. Compare the
envelope expiry against the bundle's own authenticated or locally
validated lifetime, using the earlier deadline. An ACK is usable only
for a pending offer on the configured peer binding with all echoed
fields matching. The 59-byte offer and empty ACK got independent
header vectors in the reference probe. A separate native fault
fixture must confirm encoding, size caps, expiry conversions, loss,
reorder and retained-store behavior.

## Native qualification contract

Use an opt-in UDP convergence-layer profile on dedicated ports.
Bind each peer tuple to a configured BP node. Use sorted per-peer
contacts and the existing shared pacing order. Assign the initial
credit budget only when a local producer creates a bundle. Wire
admission in the credit profile grants only the credits in the
accepted offer. Reject ordinary bare bundles on its ports.

A non-destination peer can receive the floor half of a holder's
credits when the holder has at least two. A destination can receive
one credit even from a holder with only one. Choose a destination
over an otherwise equally eligible transit peer. Before the first
local submission debit the selected credits and reserve one bounded
offer entry, keyed to the intended peer and bundle identity. Reuse
the exact wire bytes and expiry for a retry. Completion or timeout
ends that offer without restoring credits or allowing a second
offer to the same peer for that bundle.

At ingress, validate the address and port, record identity, lengths,
expiry and credit count before reserving ledger space. The agent
must commit the ordinary bundle admission and its credit grant
before the CLA confirms the offer. An exact accepted replay can be
acknowledged without new admission after the payload is released.
Its ledger entry remains until the same expiry. Refusal, conflict
and expiry grant zero credits and send no acceptance. In the first
native fixture use one simulation clock and encode the absolute
exclusive deadline as unsigned nanosecond ticks. Limit the first
implementation to a single startup per instance. A retained-restart
variant needs separate lifecycle tests for both endpoints.

Use the existing wired UDP and PPP composition. Add a test-local
drop-and-delay stage on the actual datagram path, with forward and
reverse dispatch independently observable. With A holding four
credits, compare a first-offer loss, an acceptance loss followed by
an exact retry, a delayed first offer arriving after the retry, a
conflicting replay with altered credits, receiver capacity refusal
and a retry at the exclusive expiry tick. Before each terminal
outcome reconcile A's spendable credits, B's grants, and already
debited credits held in offers without admission. The receiver can
use two granted credits after
one admission, even if the successful ACK never reaches A. Neither
peer can use the two credits in the never-admitted control. Keep the
existing bare-bundle contacts and blind replication runs as controls.

## Native UDP profile

Set `sprayCopies` and `sprayPeerNodes` on each participating
`BundleUdpCla` and use dedicated UDP ports. Peer node EIDs use the same
order as `peers`. `sprayAttempts` bounds submissions of an offer,
including the initial submission. `sprayLedgerCapacity` bounds retained
offer state. The profile uses a shared nanosecond clock and admits
bundles with no Bundle Age block. The agent and convergence layer have
volatile state and reject a second startup in this profile.

The [PPP fault fixture](../../../../../tests/protocol/dtn/BundleSprayWait.test)
drives the production modules with four initial credits. The first
transit offer debits two. The relay can then spend one credit on the
destination. Cases drop the first offer or acceptance, delay the
first offer past a retry, alter a credit count, refuse an offer when
the relay store lacks capacity, and deliver an offer exactly at expiry.
A destination-acceptance loss exercises the retained replay record
after the agent has released the delivered bundle.
