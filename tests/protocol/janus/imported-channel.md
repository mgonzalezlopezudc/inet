# JANUS over an imported acoustic channel

The [protocol fixture](JanusImportedChannel.test) exercises a real JANUS
receiver, MAC and application on a stationary imported medium. It checks the
[channel replay contract](../../../doc/project/evidence/model/acoustic/channel-dataset-v1.md)
at the JANUS protocol boundary.

```mermaid
sequenceDiagram
    participant S as Signal source
    participant M as Acoustic medium
    participant N as JANUS node
    S->>M: Timestamp transmission at departure
    M->>M: Select the directed snapshot at departure
    M->>N: Shift signal by imported delay
    N->>N: Integrate power over each 100 ms MAC window
    N->>N: Deliver a successfully decoded baseline
```

| Run | Stimulus | Observed outcome |
| --- | --- | --- |
| 0 | Baseline at 1 s over 150 m of direct-path propagation | Arrival starts at 1.1 s. The first busy observation ends at 1.2 s, and the application receives data value 38. |
| 1 | Same baseline with imported gain and delay | Arrival, first busy observation and application delivery match run 0. |
| 2 | Run 1 plus a separate generic radio transmitting at 0.9 s | The competing arrival covers 1.0–1.1 s, moving the first busy observation to 1.1 s. The baseline still reaches the application. |
| 3 | Baseline over the explicit zero-gain directed link | The declared arrival starts at 1.1 s. The stimulus produces no busy observation and no application delivery. |

The fixture observes cached arrival timestamps at the medium, the actual
`energyBusy` decisions at the MAC and the decoded value at the application.
Every run verifies that the medium accepted the expected transmissions. The
test covers ordinary baseline delivery and receive-side sensing in these
synthetic cases. The imported profile uses center-frequency attenuation and one
effective arrival per link.

Run the new case alongside the existing JANUS access controls in a debug build
with `JanusTests` and `AcousticChannelImport` enabled.

```sh
opp_run_protocol_tests --load . -p inet -m debug --no-build \
    -w '^tests/protocol/janus$' -f 'Janus(ImportedChannel|IdleAccess)\.test$'
```
