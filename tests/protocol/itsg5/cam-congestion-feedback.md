# Vehicle CAM generation under congestion feedback

TS 103 900 V2.3.1 §6.1.2 bounds the vehicle's DCC generation floor to 100–1,000 ms. `ItsG5Dcc` selects the same measurement for radio admission and the optional CAM feedback. The CAM timer uses that value without changing the last-transmission motion reference.

```mermaid
sequenceDiagram
    participant D as ItsG5Dcc
    participant C as CamService
    participant R as Receiving station
    C->>R: First CAM starts transmission and is received
    D->>C: Global 0.81 raises the floor to 550 ms
    Note over C: Motion exceeds threshold while the floor blocks generation
    D->>C: Global unavailable, local 0.4 restores 100 ms
    C->>R: CAM generated at the next eligible motion check
```

`CamCongestionFeedback.test` drives the real DCC module with scripted reports in both radio profiles. With feedback enabled, the next moving CAM waits until the check at 400 ms after the preceding generation. With feedback disabled or no access DCC module, it uses the configured 100 ms floor. A roadside control keeps its 500 ms interval. With full load the next submission uses the 1 s floor. The fixture checks that the first two submissions can be correlated with radio starts and receiver deliveries. `CamDissemination.test` separately tests the motion reference while an already generated CAM awaits transmission. The parent lacks the feedback configuration and uses the fixed floor.

## Matched showcase results

`CamCongestionFeedback` ran for 25 s with seed sets 0–4 for each profile and feedback setting. Access DCC stayed enabled. The co-channel source offered the same 5,000 packets from 5 to 15 s in each run. Its peak selected busy ratio was 0.85 in profile 1 and 0.90 in profile 2. The ratio fell below 0.62 by 15.2 s in all runs.

Counts are sums across the five seeds and are assigned by event time. The recovery interval can contain starts of CAMs queued during the burst. Age is the time-weighted age of the freshest received generation at the selected receiver. The last column gives total time across the five seeds before any reception in each phase.

| Profile | Feedback | Phase | Generated | Started | Expired | Received | Mean age (ms) | No sample (s) |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | Off | Quiet | 200 | 200 | 0 | 200 | 50.0 | 5.29 |
| 1 | Off | Burst | 500 | 220 | 254 | 220 | 549.1 | 0.00 |
| 1 | Off | Recovery | 500 | 525 | 1 | 525 | 58.2 | 0.00 |
| 1 | On | Quiet | 200 | 200 | 0 | 200 | 50.0 | 5.29 |
| 1 | On | Burst | 80 | 80 | 0 | 80 | 325.0 | 0.00 |
| 1 | On | Recovery | 495 | 495 | 0 | 495 | 52.2 | 0.00 |
| 2 | Off | Quiet | 200 | 200 | 0 | 200 | 50.0 | 5.29 |
| 2 | Off | Burst | 500 | 160 | 314 | 152 | 605.5 | 0.00 |
| 2 | Off | Recovery | 500 | 524 | 2 | 524 | 59.8 | 0.00 |
| 2 | On | Quiet | 200 | 200 | 0 | 200 | 50.0 | 5.29 |
| 2 | On | Burst | 70 | 70 | 0 | 68 | 397.3 | 0.00 |
| 2 | On | Recovery | 495 | 495 | 0 | 495 | 52.7 | 0.00 |

During the burst, the feedback runs delivered fewer updates and reduced mean awareness age at this receiver. This is a result for the specified offered traffic and receiver, with exact generation timing checked separately by the scripted fixture.
