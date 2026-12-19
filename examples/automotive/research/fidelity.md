# Which simulation shortcuts preserve the decision?

[Research review](README.md) · Topics 3 and 16

**Choose a decision before choosing a cheaper model.** For example, would a
vehicle designer choose the same gateway policy to meet a deadline, given the
same traffic and fault population? A faster simulator that preserves mean
latency can still change this answer. First isolate the effects of fixed
approximations. Then ask what is lost at the instant a simulation changes models.

## 3. What can a fixed abstraction leave out?

| Prior work | Validation target and boundary |
|---|---|
| [Schirner and Dömer, 2006](https://www.cecs.uci.edu/~doemer/publications/CODES_ISSS_06a.pdf) | Their CAN model predicts transfer timing and corrects it as needed. They report the same timing as the bus-functional reference in their test. This challenges the assumption that an abstract implementation must lose accuracy. |
| [Wu et al., 2022](https://www.mdpi.com/1424-8220/22/23/9330) | They fit a physical-layer abstraction using packet error curves and a scenario-specific implementation loss, then evaluate IEEE 802.11p and LTE-V2X. Transfer across environments and preservation of time-correlated losses require separate tests. |
| [Xu et al., 2026](https://www.mdpi.com/2076-3417/16/7/3264) | They model the cost of SUMO, Veins and OMNeT++ runs and optimize experimental settings subject to comparison constraints. Model substitution should also pay for initialization, synchronization and analysis. |
| [Le Dirach, Boyer and Lochin, online article, January 2027 issue](https://doi.org/10.1016/j.adhoc.2026.104417) | In ns-3 urban mobile ad hoc networks, changing propagation assumptions can reverse routing protocol rankings. This is adjacent evidence, with routing protocols as the alternatives. It does not demonstrate a reversal between driving policies. |

**Proposed test.** Compare two policies under the detailed reference.
Use [CAN timing](vehicle.md) to compare release offsets for a deadline,
then [loss patterns](radio.md) to compare cruise expiry limits for spacing
error. Change one approximation at a time, keeping controllers fixed.
Only then combine approximations to detect interactions.

| Replace | First control | Error that could change the decision |
|---|---|---|
| Exact stuffing with average | Identical release times, identifiers and bytes | Fraction of frames crossing the next slot boundary |
| Packet-level radio with independent delivery | Same number of successes on each link | Fraction of report gaps longer than the receiver timeout |
| Live gateway with fitted delays | Replay paired traffic traces including load and outages | Lost updates and late deliveries after recovery |
| Live traffic with recorded trajectories | Replay the reference motion before any policy has reacted | Divergence at the first speed request |

Recorded trajectories support open-loop comparisons of message delivery.
[Arockiasamy and Vinel, 2026 preprint](https://arxiv.org/abs/2602.07244)
use measured highway and intersection trajectories to study update gaps and
channel use at scale. Once a different policy should change vehicle motion,
a fixed trace suppresses that feedback. It cannot serve as the reference
for travel-time benefits.

Define a material difference in the original outcome units before testing.
For each scenario estimate the **paired** difference between the two
policies under each model, with uncertainty across independent encounters.
Classify the result as A preferred, B preferred, practically tied or
inconclusive. Require the interval to lie entirely within the equivalence
margin to declare a tie. Count reversals, ties and unresolved comparisons
separately. Also report the loss from using the cheaper model's choice
when evaluated in the detailed model. That cost is often more informative
than the number of disagreements. A detailed simulator is a computational
reference. A claim about physical accuracy requires independent observations.

## 16. What changes during a switch?

**Changing detail at run time has direct precedents in automotive networks.**

- [Karner et al., DATE 2010, §§IV–V](https://past.date-conference.com/proceedings-archive/2010/DATE10/PDFFILES/05.4_4.PDF)
  switched FlexRay models within a frame. They reported a 2.79× speedup
  over their detailed VHDL-AMS setup while retaining the controller errors
  seen there. Their choice of the detailed part of a frame depends on
  assumptions about when signal integrity matters.
- [Schiller, Behrens and Knoll, 2015](https://mediatum.ub.tum.de/doc/1280453/document.pdf)
  describe a moving region of detailed traffic, vehicle applications and
  communications. Their cost argument is analytical.
- [Buse and Dressler, VNC 2019, table II and figure 9](https://www.tkn.tu-berlin.de/bib/buse2019towards/buse2019towards.pdf)
  found that the nearest 60 vehicles covered senders of 99.5% of reference
  beacon receptions in their scenario. Yet the reference channel busy ratio
  was almost twice the reduced value. Sender coverage alone cannot validate
  a [congestion controller](awareness.md) that reacts to channel occupancy.
- [Imai et al., 2024](https://link.springer.com/article/10.1007/s13177-024-00386-4)
  switched between individual vehicles and aggregate traffic in a highway
  model. The reported computation time was about 7% of the fully microscopic
  run in their merge comparison. Agreement on queue length says little
  about preserving the exact ordering of individual radio transmitters.
- [Biglari and Denil, journal pre-proof online November 2026](https://doi.org/10.1016/j.simpat.2026.103369)
  use decision agreement to define where a cheaper model is valid. Their
  SACube framework switches as a validity boundary or a time limit approaches.
  The highway lane-change example demonstrates feasibility. Decision-aware
  selection itself is therefore a weak novelty claim.

### Test history that spans the switch

```mermaid
flowchart TD
    T["Same approach to a hazard"] --> R["Detailed run throughout"]
    T --> L["Cheaper model before hazard"]
    L --> F["Start detailed model with empty queues"]
    L --> H["Restore pending frames, timers and busy history"]
    F --> E["Compare the first post-switch decisions"]
    H --> E
    R --> E
    E --> D["Check warning deadline and policy choice"]
```

*Figure 1. Proposed comparison. Starting with an empty state is a deliberate
negative control. The detailed run supplies a reference trace for scoring
and a separate diagnostic replay.*

A vehicle may enter a detailed region already holding an old CAM, with a
brake warning waiting for channel access and a CAN frame pending. Starting
with an idle channel and empty buffers could remove precisely the delay
being studied. Recreate this condition around a [highway](../../../showcases/wireless/itsg5/highway/omnetpp.ini)
hazard. Compare full detail, a fixed approximation, distance-based promotion
and promotion triggered by predicted time to the hazard. Use only information
available before each switch. Include changes back to reduced detail.

Test an empty initialization against a short history replay, then individually
remove backlog, radio occupancy history and controller timers. Check for
lost or duplicated frames across the boundary. Sweep the switch instant
through a busy period and include an idle control. Match external traffic
and radio conditions independently of event counts. Score deadline misses
on both sides of the switch and policy disagreement on unseen roads.
Measure peak memory and wall time including state transfer and warm-up
for equal simulated durations. If transfer costs erase the speed advantage
or residual errors concentrate around the very hazards being evaluated,
retain the fixed model for that application.
