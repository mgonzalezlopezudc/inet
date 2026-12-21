# Adaptive allocated satellite backhaul

> **Kind:** report · **Status:** draft · **Seal:** none · **Owns:** — · **Stands on:** [the maritime plan](../../../plan/pending/maritime-next-five.md) and [the legacy SAT gateway fixture](sat-multi-bearer-gateway.md)

The SAT gateway evaluates UDP, TER and SAT against the record selected by the shared queue. A live SAT history entry causes an immediate duplicate disposition for that record. Full history blocks SAT until an entry expires and leaves the other bearers available. The H3t parent rejects exact and adaptive selection in this subclass. The original SAT fixture tests its static head-only selection.

[MarineAdaptiveBackhaul.test](MarineAdaptiveBackhaul.test) uses Ethernet and UDP ingress, acknowledged terrestrial VDE and an allocated VDES uplink. The vessel and gateway have separate SAT and TER sockets. One shore sink receives all three paths. A probe compares offered bytes against actual requests and final packets. It matches results by bearer, socket and request ID, and checks expiry and duplicate disposition independently of successful transfer. The reference composition uses seed set 0, picosecond precision, a satellite control due at 62 s and 1 s service pacing.

```mermaid
sequenceDiagram
    participant S as Sensor
    participant G as Surface gateway
    participant V as Vessel SAT service
    participant R as Shore sink
    S->>G: Record 42 arrives before 64 s
    G->>V: Allocated request at 64 s
    V->>R: The original bytes reach shore
    V-->>G: Completion at 101.191668051237 s
    S->>G: Record 43 arrives at 105.00000709 s
    Note over G: SAT history remains full until 113 s
    G->>V: Record 43 uses SAT at history expiry
```

| Runs | Observable expectations |
|---|---|
| 0–2 | Static exact preference selects UDP, TER then SAT in separate runs. Each delivers one corresponding record. |
| 3–5 | With all three paths ready at 64 s, delay-only picks UDP, probability per second picks TER and probability per joule picks SAT. The SAT request expires at 93 s under the 30 s age limit. |
| 6–7 | First record uses UDP at 64 s. The second can use SAT at 65 s only when its application window lasts one more picosecond. |
| 8–10 | The first SAT request completes at 101.191668051237 s and history persists to 113 s. Arrival of record 43 at 105.00000709 s produces SAT at 113 s with capacity one, SAT at arrival with capacity two, or UDP at arrival if ready with capacity one. Both second SAT requests reach shore at 137.220669188856 s and complete locally at 141.991668051237 s. |
| 11 | A replay with an earlier deadline enters behind a different record, is selected by deadline and is dropped. The other record uses UDP at 107 s. |
| 12 | App-only shutdown at 70 s confirms TER and SAT closure. Restart at 72 s binds fresh sockets. A replayed SAT callback at 73 s is stale and an observation replay at 75 s is dropped using retained history. The fresh record at 76 s uses UDP. |
| 13 | Identical on-wire replay arrives at 113 s and expires at ingress before scheduling. |
| 14 | A successful SAT request with the shore UDP port unbound yields zero final receipts. |
| 15–16 | Gateway and vessel shutdown at 70 s in either ordering leave the original SAT request outstanding and make no further handoff. The asynchronous SAT close arrives after the vessel MAC stops. |
| 17 | With interval three, deadline order sends 44 by UDP at 64 s and 43 by TER at 66 s, then FIFO sends 42 by SAT at 68 s ahead of earlier-deadline 45. Record 45 goes by UDP at 69 s. A duplicate drops at 69.50000709 s and record 46 still uses UDP at 70.20000709 s. |
| 18 | Crash with a live SAT binding prevents restart. |
| 19–20 | All predictions equal to the deadline leave one queue expiry with no send. Separately, TER accepts a request and reports terminal expiry at 64.01 s. |
| 21 | As in case 12, SAT reports one interruption for record 42 at 70 s. The stale callback counts once and the replayed record drops once. With UDP unavailable, record 43 uses TER at 76.00000709 s and completes successfully. |

Exploratory debug runs starting the gateway at 72 s after simultaneous gateway and vessel shutdown failed because shutdown was still in progress. The production MAC had dropped the close message when down. The app-only control demonstrates restart after actual socket close confirmations. The simultaneous stop cases establish the existing limit on recovery.

```sh
opp_run_protocol_tests --load ./inet.opp -p inet --no-build --keep-output all -m debug \
    -w '^tests/protocol/maritime$' -f 'Marine(AdaptiveBackhaul|SelectedRecord|AdaptiveTer|SatMultiBearerGateway)\.test$'
```

Use the VDES gateway feature profile, repeat in release, and retain the separate mixed build for [MarineDtnGateway.test](MarineDtnGateway.test). The expected error in the allocated fixture is the active-binding crash restart. The two superseded SAT initialization guards now verify successful binding and the original UDP/TER selection with the SAT window closed at their service ticks.

The matched full-feature debug and release tests each completed all 21 positive cases and emitted the expected crash-restart diagnostic. The updated exact-record and adaptive TER fixtures passed in both modes. The full-feature release selection also passed the legacy UDP/TER, allocated SAT, terrestrial VDE and mixed DTN gateway controls.

The probe also listens to the gateway's passive handoff and completion
signals. It checks the selected readiness bit, offered bytes, source and
sequence, matches the reported service request ID against the actual
TER or SAT request and rejects unmatched terminal events.
