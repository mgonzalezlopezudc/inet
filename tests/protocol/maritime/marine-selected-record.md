# Exact record selection for UDP and terrestrial VDE

> **Kind:** report · **Status:** draft · **Seal:** none · **Owns:** — · **Stands on:** [the H0 plan](../../../plan/pending/maritime-next-five.md#h2-commit-series) and [the legacy gateway fixture](multi-bearer-gateway.md)

The local gateway selects one unexpired queue record per service opportunity. It evaluates both bearers against that record's own serialized size and commits the same record. With interval \(K \ge 2\), accepted handoffs reserve every \(K\)th opportunity for FIFO. Each intervening selection takes the earliest deadline and breaks equal deadlines in admission order. A wait or queue expiry consumes no opportunity. This contract adds a selection policy to the private observation model. The real TER service still handles its own binding, allocation, data transfer and acknowledgment.

The parent UDP/TER gateway supports FIFO and assigns the deadline-order interval to zero in NED. [MarineMultiBearerGateway.test](MarineMultiBearerGateway.test) exercises that default path. No parent fixture can enable the proposed queue policy. H0 exposes the opt-in interval and uses the selected index throughout preview and service. Only an accepted transfer charges the service interval and advances the shared opportunity counter.

## Fixture

Three potential observation sources use actual IPv4 UDP sockets. The fixture derives each source from the production source to provide a creation time independently of its UDP send time. An Ethernet link carries each datagram to the normal gateway UDP dispatcher. A second Ethernet link connects the gateway to the shore sink. The TER request tap sits on the path from the same gateway to a real vessel MAC. The base station returns its received observation bytes to the same sink through the standard shore UDP egress.

A has source ID 42, 193 payload bytes and creation time 10 s. B has ID 43, 194 payload bytes and creation time 5 s. C, when included, has ID 44, 193 payload bytes and creation time 8 s. The sources submit at 11 s, 12 s and 12.5 s respectively. The 23 B application header gives sizes 216, 217 and 216 B. The 244 B UDP path MTU permits a 216 B record after adding 28 B for IPv4 and UDP. The TER service permits 217 B. Both service windows begin at 13 s unless a case changes TER availability. The fixture uses 1 s service pacing, 10 s maximum age, picosecond simulation ticks and seed set 0.

```mermaid
sequenceDiagram
    participant Source
    participant Gateway
    participant TER as Vessel TER service
    participant Shore
    Source->>Gateway: UDP A, then UDP B
    Note over Gateway: At 13 s choose B with the earlier deadline
    Gateway->>TER: One request carrying 217 B record B
    Gateway->>Shore: At 14 s send 216 B record A by UDP
    TER-->>Gateway: Terminal result for B
```

The probe copies the complete wire bytes at each offer. It verifies gateway admission order, identity and time of every service submission, the bytes and request ID on the actual TER request gate, terminal VDE result and final shore receipt. An expired TER request must complete at the record deadline. In the equal-deadline run B reaches shore at 19.705855730461 s and the TER request expires at 20 s before acknowledgment. In the reversed-deadline run the later deadline permits both receipt and successful completion. The other TER requests expire without a receipt. UDP receipts independently identify the selected records and detect missed or extra transfers. Scalars check accepted submissions and queue expiry.

| Run | Control | Required submissions in order |
|---|---|---|
| 0 | Selected size, \(K=2\) | B by TER at 13 s, A by UDP at 14 s |
| 1 | Selected B cannot use UDP and TER opens after all deadlines | B expires at 15 s, then A by UDP at 15 s |
| 2 | C queued, \(K=2\) | B by TER at 13 s, A by UDP at 14 s, C by UDP at 15 s |
| 3 | C queued, \(K=4\) | B by TER at 13 s, C by UDP at 14 s, A by UDP at 15 s |
| 4 | B shares A's deadline | A by UDP at 13 s, B by TER at 14 s |
| 5 | FIFO with \(K=0\) | A by UDP at 13 s, B by TER at 14 s |
| 6 | B's deadline equals the first service tick | B expires at 13 s, A by UDP at 13 s |
| 7 | B has a later deadline than A | A by UDP at 13 s, B by TER at 14 s |
| 8 | A has the earlier deadline and B's larger size | A by TER at 13 s, B by UDP at 14 s |
| 9 | Enable exact selection on the SAT subclass before H3 | Initialization refuses the unsupported mode |

Run 8 of [MarineDtnGateway.test](MarineDtnGateway.test) also enables exact selection on its DTN subclass and requires that subclass's specific initialization error before any bind or submission. Runs 0–7 in the DTN fixture retain their original legacy behavior. The SAT case checks the H0 through H3t guard and must be revised when H3 activates SAT selection.

## Running the checks

```sh
opp_run_protocol_tests --load ./inet.opp -p inet --no-build --keep-output all -m debug \
    -w '^tests/protocol/maritime$' -f 'Marine(SelectedRecord|MultiBearerGateway)\.test$'
opp_run_protocol_tests --load ./inet.opp -p inet --no-build --keep-output all -m debug \
    -w '^tests/protocol/maritime$' -f 'MarineDtnGateway\.test$'
```

Repeat with `-m release` using the matching libraries. The first selector runs in the VDES gateway profile. The DTN fixture requires the mixed profile. The suite expects exactly one intentional initialization error in the standalone selection fixture. The shared counter is observable through the three-record permutation and handoff counts. The fixture does not establish access to a future RF slot from an open application window.

The full-feature debug build with OMNeT++ 6.5.0 completed all nine selection runs and emitted the expected SAT initialization diagnostic. `opp_test check` passed against the captured results in `/tmp/maritime11/hfinal-check.sW6fZm/MarineSelectedRecord`. The legacy UDP/TER and mixed DTN fixtures also passed in the full-feature debug run.
