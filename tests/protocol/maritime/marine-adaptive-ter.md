# Deadline-aware choice between UDP and terrestrial VDE

> **Kind:** report · **Status:** draft · **Seal:** none · **Owns:** — · **Stands on:** [the maritime plan](../../../plan/pending/maritime-next-five.md) and [exact record selection](marine-selected-record.md)

H3t ranks the currently ready UDP and TER paths for the queue record chosen by H0. For the delay metric the score is configured final-delivery probability divided by estimated delay, with a one-tick lower bound on delay. The rule admits a path only if its predicted arrival precedes the exclusive record deadline. The H0 parent can choose by static preference in this fixture and has no adaptive configuration.

The fixture uses the same production application, real MAC and shore sink as the exact selection test. One 34 B record has ID 42, sequence zero and creation time 10 s. Its UDP ingress follows the source send at 11 s. Both service windows open at 13 s and record age expires at 20 s. The gateway's shared oldest-first interval is two and its static preference favors UDP. In adaptive runs, the switch margin is zero and the delays are 1 s for UDP and 5 s for TER except in the deadline case.

| Run | Inputs | Required result |
|---|---|---|
| 0 | UDP probability 0.10, TER probability 0.95 | TER score 0.19 exceeds UDP score 0.10. One TER request at 13 s. |
| 1 | Both probabilities 1 | UDP score 1 exceeds TER score 0.20. One UDP submission at 13 s and one matching shore receipt. |
| 2 | Both probabilities 1, both delays 7 s | Both predictions equal the 20 s deadline. No submission and one queue expiry at 20 s. |
| 3 | Legacy mode with exact selection enabled | UDP at 13 s and one matching shore receipt. |
| 4 | Adaptive mode on the SAT subclass before H3 | Initialization reports the SAT-specific adaptive mode error. |

```mermaid
sequenceDiagram
    participant S as Sensor
    participant G as Gateway
    participant T as Vessel TER service
    participant R as Shore sink
    S->>G: UDP observation created at 10 s
    Note over G: Recompute at 13 s with both paths ready
    alt PreferTer
        G->>T: Acknowledged request with the received bytes
        T-->>G: Completion for the matching request ID
    else PreferUdp
        G->>R: The same observation on the UDP path
    else BothLate
        Note over G: Wait until expiry at 20 s
    end
```

The fixture checks admission, actual wire identity at service, the real TER request and terminal result, and shore delivery independently. In PreferTer one matching TER record reaches shore and the local request completes successfully by 20 s. The due-time refusal case also checks the gateway's submission counter. These deterministic inputs exercise the utility and expiry policy. They provide no estimate of real bearer probability or latency. The three-record H0 cases separately discriminate the shared queue opportunity counter.

Run 9 of [MarineDtnGateway.test](MarineDtnGateway.test) supplies valid adaptive estimates and enables H0 exact selection. The DTN gateway must report the adaptive mode diagnostic before any transfer. The independent H0 DTN guard case establishes the distinction. The SAT guard in this fixture describes H3t and will be replaced by a supported configuration when H3 enables SAT.

```sh
opp_run_protocol_tests --load ./inet.opp -p inet --no-build --keep-output all -m debug \
    -w '^tests/protocol/maritime$' -f 'Marine(AdaptiveTer|SelectedRecord|MultiBearerGateway)\.test$'
opp_run_protocol_tests --load ./inet.opp -p inet --no-build --keep-output all -m debug \
    -w '^tests/protocol/maritime$' -f 'MarineDtnGateway\.test$'
```

Use the VDES gateway profile for the first selector and add the DTN gateway for the second. Repeat in release with the corresponding library. The adaptive TER fixture expects four successful simulations and its one unsupported-mode diagnostic.

The full-feature debug build with OMNeT++ 6.5.0 completed all four positive runs and emitted the expected SAT initialization diagnostic. `opp_test check` passed against the captured output in `/tmp/maritime11/hfinal-check.sW6fZm/MarineAdaptiveTer`. The mixed DTN fixture passed in the full-feature debug run, including both initialization guards.
