# Adaptive acoustic and optical observation egress

> **Kind:** report · **Status:** draft · **Seal:** none · **Owns:** — · **Stands on:** [the maritime plan](../../../plan/pending/maritime-next-five.md) and [the legacy optical fixture](multi-bearer-optical.md)

H2 extends the private observation source with one adaptive decision at generation. The source checks the actual interfaces and MTUs, the optical submission window, and the estimated arrival against the exclusive observation deadline. It chooses one eligible interface by configured utility. For a batch, the earliest member's generation time owns the age budget. The envelope keeps the flush time. The existing source supports a fixed optical preference and separate batch framing tests. The parent lacks utility selection and the oldest-member deadline.

The production source sends over IPv4 sockets to the paired acoustic and optical interfaces used by [MarineMultiBearerOptical.test](MarineMultiBearerOptical.test). The probe validates the observation bytes at the source, IPv4 header and bytes at the physical departure, and identical bytes at the final sink. It checks generated identity on refusal, with no radio departure and no sink receipt. It checks the sequence and timestamp of each item emitted by the batch sink. The fixture uses seed set 0, nanosecond ticks and a 5 s horizon.

| Run | Stimulus | Required observation |
|---|---|---|
| 0 | Legacy preference, both links ready | Optical departure and receipt |
| 1 | Delay metric, score 0.2375 acoustic and 0.10 optical | Acoustic departure and receipt |
| 2 | Energy metric, score 0.475 acoustic and 2 optical | Optical departure and receipt |
| 3 | Offer at the 4 s optical window close | Acoustic departure and receipt |
| 4 | Optical chosen, receiver points away | One optical departure, no receipt or acoustic retry |
| 5–7 | 29, 30 and 31 B application bodies give 80, 81 and 82 B IPv4 datagrams | Optical at 80 B, acoustic at 81 B, refusal at 82 B |
| 8 | Batch flush at 3 s, oldest member from 1 s and age budget 2 s | One refused envelope, zero items delivered |
| 9 | Flush one tick earlier than run 8 | Envelope created at 2.999999999 s. The 75 B batch produces a 98 B record and a 126 B IPv4 datagram. The sink delivers items 0 and 1 from 1 s and 2 s. |
| 10 | Both probabilities zero | One refused envelope |
| 11 | Both delays individually fit simulation time, both predicted arrivals overflow | One refused envelope |
| 12 | Zero application payload | A valid 23 B envelope departs on optical and arrives once |
| 13 | Acoustic selected before the optical window, then application stop and restart | First record uses acoustic. Second uses optical with cleared hysteresis. |
| 14 | Same arrivals and utility inputs as run 13 with continuous operation | First and second records use acoustic due to hysteresis. |
| 15 | Bulk source inherits adaptive configuration | Specific unsupported-mode error during initialization |

```mermaid
sequenceDiagram
    participant O as Source
    participant I as Selected interface
    participant S as Sink
    Note over O: Record sample 0 at 1 s and sample 1 at 2 s
    alt Flush at 3 s
        Note over O: Oldest sample reaches deadline. Refuse once.
    else Flush at 2.999999999 s
        O->>I: One batch with original sample timestamps
        I->>S: Deliver the original bytes
        Note over S: Publish items 0 and 1 separately
    end
```

The boundary cases use 80 B optical and 81 B acoustic MTUs. All other cases use 256 B. The restart cases share margin 1, a 0.2375 acoustic utility and a 0.30 optical utility. Continuous operation retains the prior bearer at the second offer. A restarted application chooses the higher optical utility with a fresh history.

The optical medium permits up to 2 ms of transmission time in this fixture. The 126 B IPv4 datagram needs 1.288 ms at 1 Mbit/s after adding the fixture's 35 B PHY and link headers.

```sh
opp_run_protocol_tests --load ./inet.opp -p inet --no-build --keep-output all -m debug \
    -w '^tests/protocol/maritime$' -f 'Marine(AdaptiveOptical|MultiBearerOptical|BulkObservation)\.test$'
```

Repeat in release with the matching optical and acoustic feature profile. The adaptive fixture expects fifteen successful simulations and its one bulk-source initialization diagnostic. These tests use injected policy estimates and deterministic geometry. They do not measure maritime link reliability.

The full-feature debug build with OMNeT++ 6.5.0 completed all fifteen positive runs and emitted the expected bulk initialization diagnostic. `opp_test check` passed against the captured output in `/tmp/maritime11/hfinal-check.sW6fZm/MarineAdaptiveOptical`. The legacy optical and bulk fixtures passed in the full-feature debug run.
