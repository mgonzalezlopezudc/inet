# JANUS adaptive background access

The fixture sends baseline packets from a production `JanusNode` over the dimensional acoustic medium. The MAC can estimate background from 16-chip observations when `backgroundEstimationMode="adaptive"`. The default fixed mode follows the existing access path. The [estimator decision](../../../doc/project/evidence/model/janus/estimator-design.md) gives the source, calculation and model limits.

```mermaid
sequenceDiagram
    participant A as Application
    participant M as JANUS MAC
    participant R as Radio
    A->>M: Queue an ordinary packet at 0 s
    loop 22 consecutive windows
        M->>R: Measure 100 ms of in-band power
    end
    Note over M: Complete the mean at 2.2 s
    M->>M: Compare the last window to the mean
    M->>R: Transmit if idle and eligible
```

Runs 0–5 use 1 pW background and the original 6.25 ms chip. Run 0 observes 22 power measurements, the first estimate and busy decision at 2.2 s, and departure at the same time. Run 1 disables the receiver at 1 s and resumes it at 1.5 s. The partial observations are discarded and the first decision and departure occur at 3.7 s. Run 2 queues another application packet at 3 s while the first transmission is underway. After receive mode resumes at 3.3 s, the second packet obtains another full 22-window estimate and departs at 5.5 s. Run 3 selects the fixed mode and observes all 22 existing busy decisions with the same 2.2 s departure.

Run 4 injects 22 pW of in-band interference during the final initial window. The completed mean is 2 pW and the final window is busy. An idle window updates the estimate to 1.75 pW. A second 22 pW pulse produces a busy decision using that pre-update estimate, followed by a 2.4140625 pW estimate. Receiver interruption during contention resets acquisition. After receive mode resumes at 2.6 s, no departure occurs before the new acquisition completes at 4.8 s.

Run 5 sends a 2 pW interference pulse in the 21st window. The resulting 24/22 pW mean includes that pulse. The model makes no retrospective busy decision for it, so the final idle window permits departure at 2.2 s. The model does not establish a shared-band guard for activity detected only before the initial estimate.

Run 6 sets the background power to zero. The initial estimate and comparison remain zero, and the node departs at 2.2 s.

Run 7 starts the radio in off mode while a packet is already queued. Receive mode begins at 0.5 s, and the first complete acquisition ends with departure at 2.7 s.

Run 8 transmits a valid ten-second reservation over a second JANUS radio. The local radio receives it at 1.1 s, placing the occupancy interval at 1.1–11.1 s. The receiver is disabled at 2.5 s and resumed at 2.6 s. At the first completed acquisition after the interruption, at 4.8 s, energy is idle but access remains busy because the reservation survives the reset. The queued packet cannot depart before the reservation and subsequent 1.1 s guard have elapsed; in this seeded run it departs at 13.4 s.

The parent supports fixed background only and has no `adaptive` setting or estimate signal. The added mode supplies the measured acquisition and update path, and the fixed-mode control checks the existing behavior. The [unit fixture](../../unit/JanusBackgroundEstimation_1.test) separately checks strict threshold boundaries, zero background and the paired numerical responses.

Run the protocol and unit fixtures with the current debug library.

```sh
opp_run_unit_tests --load . -p inet -m debug --no-build -f 'JanusBackgroundEstimation_1\.test$'
opp_run_protocol_tests --load . -p inet -m debug --no-build -w '^tests/protocol/janus$' -f 'Janus(AdaptiveAccess|IdleAccess)\.test$'
```
