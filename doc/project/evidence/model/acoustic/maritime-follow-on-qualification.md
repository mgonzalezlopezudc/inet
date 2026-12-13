# Maritime follow-on qualification

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U7–U16 programme](../../../../../plan/pending/maritime-u7-u16.md)

This increment starts from `98e1ac6a58`. The table distinguishes executed
diagnostics from the decisions and probes still required for runtime work.
See the [extension qualification ledger](../../../../../plan/pending/maritime-u7-u16.md#extension-qualification)
for the subsequent U8–U10, U15 and U16 results. The
[latest checks](../../../../../plan/pending/maritime-u7-u16.md#subsequent-boundary-checks)
include fixed-pipe VBF, UDP deadline ordering and both orders of TER
shutdown at the same tick.

| Stage | Result and next qualification |
|---|---|
| U8-C3 | The candidate is the fixed source-to-target pipe in Xie et al. §3.2 with configured local position estimates in one Cartesian frame. The previous forwarder's coordinates are distinct from the original source's and change on each relay. The existing DBR packet contains depth information, so VBF needs a separate coordinate representation. A first geometry oracle uses source (0,0,0), target (100,0,0) and radius 10 m. At x=40 m, transverse offsets 9, 10 and 11 m distinguish interior, boundary and exterior. The profile still needs explicit boundary behavior, coordinate precision, forwarder range and adaptation or suppression rules before production implementation. [Original paper](https://doi.org/10.1155/2010/195910) |
| U9-C5/C6 | The credit handoff investigation derives the lost-confirmation counterexample and bounds a candidate service. Broader BP and TCPCL remain separate qualification. [Transfer report](../dtn/bundle-spray-wait.md) |
| U10-C4/C5 and NACK | The receive-energy ambiguity in the existing detector remains. A synthetic detector needs an observable that distinguishes two resolved arrivals, three resolved arrivals and two unresolved coincident arrivals. Counting transmissions registered at the medium would expose simulation truth. For NACK, the independent gate is to demonstrate that a corrupt data outcome retains the protected sender/session information needed to address a response. These are separate from the verified FAMA path. [T-Lohi qualification](t-lohi-design.md) · [FAMA evidence](slotted-fama-design.md) |
| U11-C3 | Implemented opt-in interpolation on qualified adjacent snapshot intervals. Imported propagation attaches the selected snapshot to the cached arrival. Imported path loss reads that arrival from the same channel dataset, including when the receiver has moved past a later knot before the first power query. The test checks finite cache retention and eventual purge. [Replay evidence](mobile-channel-design.md) |
| U11-C4 | Offline diagnostics passed BELLHOP direct and surface-reflection controls and signed affine single-path frequency shift controls. The runtime packet and RNG paths are outside the diagnostic. Measured multipath and motion calibration still needs independent reference data. |
| U13-C2/C4 | The event-driven mobility module now parks within an active leg and arbitrates local completion, timeout and lifecycle stop at the dwell deadline. Position queries leave phase selection to the event owner. The existing current generator is offline. External co-simulation needs a producer and missed-step contract. [Mission evidence](auv-mission-design.md#runtime-mission) |
| U14-C1/C2/C3 | The native replay source now emits one immutable group per observation tick. Exact, biased, unavailable and malformed cases passed the module checks. The C2 solver and the 10, 11 and 16 ns expiry oracles remain offline. Packet timestamp visibility is established only for successful receive outcomes. A cooperative exchange needs timestamp origins, clock assumptions and responder turnaround semantics. [Ranging evidence](ranging-measurement-design.md) |
| U15-C4/C5 | Four seed-zero acoustic-to-wired configurations ran in the full debug library. Both reporting policies reproduced their published freshness and reconstruction results, with and without power consumers. Each run ended with zero queued records. Integrating the two radio consumer vectors over [0,14] s gave 8.392 J for every-sample reporting and 5.596 J for threshold reporting. Both no-consumer configurations also ran with a fresh debug library whose only requested feature root was `MaritimeObservationGatewayExamples`, with Power disabled. The freshness and reconstruction reports matched the full builds byte for byte, and both queues ended empty. The subsequent deadline and bulk release is recorded in the closeout. [Numerical workload and methods](../../../../../examples/maritimegateway/scripts/observation-freshness.md) · [Bulk closeout](maritime-feature-isolation.md#bulk-and-allocated-sat-closeout) |

## U11 diagnostic reproduction

From the repository root, run `python3 -B -m unittest discover -s
examples/acousticchannels/scripts -v`. All 32 tests passed with NumPy and
SciPy installed. The default interpreter ran 28 and skipped the four
measured-channel tests that require those dependencies.

Use the [diagnostic CLI](../../../../../examples/acousticchannels/scripts/diagnose_channel_motion.py)
with the qualified BELLHOP ASCII fixture:

```sh
python3 examples/acousticchannels/scripts/diagnose_channel_motion.py spread \
    examples/acousticchannels/data/bellhop/surface.arr \
    --source-index 0 --receiver-index 0 --range-index 0
python3 examples/acousticchannels/scripts/diagnose_channel_motion.py shift \
    --carrier-hz 12000 --start-s 0 --end-s 1 \
    --start-delay-s .100 --end-delay-s .101
```

In the spread check, equal-power taps at 100 and 104 ms independently give
2 ms RMS. For motion, the same identified path maps a one-second departure
interval to 1.001 s at arrival. The received cycles per second are therefore
`12000 / 1.001`, about 11.988 Hz below the carrier. Decreasing the delay
reverses the sign. Two unrelated snapshots do not establish path identity.
The calculation assumes an affine arrival-time map over the interval and
does not infer a multipath Doppler spectrum.
