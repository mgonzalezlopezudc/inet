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

A separate service contract still needs a wire representation, peer admission and duplicate ledger, restart semantics and a loss/reorder test through the actual CLA. U9-C6 is independent. A TCP byte-stream adapter needs stream framing and session-level tests, including segmented acknowledgments, partial byte reads and writes, refusals and teardown. Track BP fragmentation, age and reporting separately from the CLA. The existing restricted BPA does not supply the current IPN forms or BPSec blocks. [RFC 9174](https://www.rfc-editor.org/rfc/rfc9174.html) · [RFC 9758](https://www.rfc-editor.org/rfc/rfc9758.html) · [RFC 9172](https://www.rfc-editor.org/rfc/rfc9172.html)
