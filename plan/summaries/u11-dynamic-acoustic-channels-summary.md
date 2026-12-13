# U11 — Dynamic acoustic channel replay: human-readable summary

**Revision 21 — proposed.**

**Purpose.** Extend fixed-endpoint acoustic channel replay to validated mobile trajectory datasets and qualified packet-level time variation for oceanographic scenarios.

**Starting point.** The historical review at `6c188f9476` identified the following infrastructure. Confirm each dependency against the accepted implementation parent. [src/inet/physicallayer/wireless/acousticimport/AcousticChannelData.h](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/src/inet/physicallayer/wireless/acousticimport/AcousticChannelData.h), [doc/project/evidence/model/acoustic/imported-channel-runtime.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/imported-channel-runtime.md), [doc/project/evidence/model/acoustic/channel-dataset-v1.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/channel-dataset-v1.md).

## What will change

Core: offline trajectory-associated channel dataset v2, immutable time-indexed effective delay/gain replay and position consistency. V2 keeps the original channel CSV and replaces fixed endpoint positions with verified track references. Optional: bounded temporal interpolation and empirical multipath/Doppler-conditioned PER after separate evidence. Do not simulate coherent multipath or full waveform in INET, and do not infer absolute channel gain from normalized measured responses. Civilian environmental monitoring and survey trajectories.

## Example

With snapshots at 0, 5 and 10 s and maximum age 5 s, the [0,12) departure domain is covered. Samples 0,8,10 fail because of the interior gap. Two 10 ms packets depart at 9.98 and 10 s. With delays .12 and .08 s they start arriving in reverse order, at 10.10 and 10.08 s respectively. Each bound endpoint uses the prepared single-node 3D playback file declared in the manifest. The v2 binding validates each complete trace before BonnMotion reads it during local initialization. The validator rejects knots that BonnMotion would round to different ticks or collapse together. Propagation validates both endpoint positions against their declared trajectories at departure. The maximum sample age limits elapsed time, and the replay check records how far each endpoint moved since the selected snapshot. A later reception-power query uses the original snapshot even if the receiver has moved. The replay keeps its bound radio set through cache teardown. The arrival horizon and the additional interference-cache retention bound are checked separately. Combined PER requires separate qualification.

```mermaid
flowchart LR
  A[Prepared tracks] --> B[Offline channel samples]
  B --> C[Departure snapshot]
  C --> D[Delay and gain for full packet]
  D --> E[Threshold reception]
```

Illustrative expected behavior, not an executed simulation result.

## How development will proceed

| Step | Purpose | Prerequisite |
|---|---|---|
| U11-C0 | plan: qualify moving endpoint channel replay contract | none |
| U11-C1 | acoustic: prepare and validate mobile channel datasets | C0 schema approval |
| U11-C2a | acoustic: load and bind versioned mobile replay dataset | C1 and C0 production-path approval |
| U11-C2 | acoustic: replay validated trajectory-associated channel samples | C2a |
| U11-C3 | acoustic: interpolate qualified neighboring channel snapshots | C2; approved interpolation contract |
| U11-C4 | acoustic: qualify multipath and motion reception diagnostics | C2; U7 optional |
| U11-C5 | acoustic: demonstrate moving environmental survey channel replay | C2; C3/C4 optional |

Maximum packet duration is enforced before arrival/cache calculation. File-size limit is not a resident-memory bound; interpolation is optional.

## What a successful result looks like

Two moving trajectory-associated endpoints use the correct directed departure snapshot and preserve valid arrival timing; invalid bindings rejected. Existing fixed-endpoint replay is unaffected. No measured replay label without absolute power/timing evidence.

**Dependencies:** U3 fixed replay, U5 prepared mobility; U7 only for calibrated extension.

**Important limits:** Replay uses departure geometry and a bounded trajectory domain. Optional interpolation uses qualified adjacent intervals. The opt-in imported PER medium supports synthetic profiles. Empirical motion-conditioned PER remains gated on matched measurements.

**Technical references:** [Bellhop Acoustics Toolbox](https://github.com/oalib-acoustics/Acoustics-Toolbox) (existing qualified revision in U3); [Watermark channel benchmark](https://www.ffi.no/en/research/projects/watermark) (candidate, existing U3 diagnostic evidence controls scope); [WOSS](https://woss.dei.unipd.it/) optional offline external tool. No standard requires a particular packet-level acoustic channel abstraction; preserve U3 conventions and independently qualify physical claims.

[Detailed implementation plan for agents](../pending/u11-dynamic-acoustic-channels.md). This is a proposed plan, not a report of new implementation or completed experiments.
