# Bounded-copy transfer investigation

> **Kind:** decision · **Status:** draft · **Seal:** none · **Owns:** — · **Stands on:** [U9-C5](../../../../../plan/pending/u9-delay-tolerant-networking.md#u9-c5--plan-qualify-bounded-copy-spray-and-wait-transfer-semantics)

The proposed comparison uses Binary Spray and Wait. A relay holding more than one copy allocates the floor of half its budget to a peer known to hold no copy and keeps the remaining copies. A relay with one copy can send only to the destination. The source paper models successful copy handoffs. The implemented UDP contact model reports local submission, so it leaves peer admission ambiguous. [Spyropoulos, Psounis and Raghavendra, Definition 3.2](https://conferences.sigcomm.org/sigcomm/2005/paper-SpyPso.pdf#page=3).

## Credit conservation oracle

Initially A alone can spend four credits. Its proposed transfer of two credits to B freezes those credits at A before the first send. A transfer has an immutable identity, bundle identity, peer and amount. Every retry of an unresolved transfer uses the same identity and peer. Only the receiver can make the grant spendable after recording admission and the identity together. An acknowledgement of that admission lets A clear the freeze without restoring its balance. Restoring credits requires proof that B did not install the grant and cannot install it later.

| Stimulus | A spendable | B spendable | Expected observation |
|---|---:|---:|---|
| Before transfer | 4 | 0 | A owns all credits. |
| Local send and frame loss | 2 | 0 | A holds an unresolved grant of two. |
| Durable peer admission, confirmation lost | 2 | 2 | A sees the same transport outcome as frame loss. |
| Duplicate transfer or confirmation after peer admission | 2 | 2 | Replaying either outcome creates no credits. |
| Proven refusal that prevents late installation | 4 | 0 | Restore the frozen two credits exactly once. |
| A restores on timeout despite lost confirmation | 4 | 2 | Counterexample produces six spendable credits. |

The invariant is that spendable credits across nodes never exceed the initial grant. Frozen balances are sender bookkeeping. After B installs the grant, the sender's unresolved record and the peer's installed grant refer to the same two units. They do not form separate available balances. A lost contact can strand credits without violating safety. Eventual recovery requires communication that resolves the previously frozen grant or proof of permanent nonadmission. Bundle expiry retires remaining credits.

The next design must qualify receiver eligibility without a global inventory, reserve storage atomically with a credit install, and preserve the transferred identity across delayed retry, message duplication and modeled restart. The proposed future `BundleSprayWait.test` would exercise the two indistinguishable histories above, retry with a duplicate identifier, refusal followed by delayed traffic, and a crash between admission and confirmation. A timeout alone supplies neither safe refund nor liveness. This record supplies a numerical oracle and closes the investigation. Credited transfer still requires a separate implementation proposal and evidence.
