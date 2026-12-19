# When does an offered gap go unused?

[Research review](README.md) · Topic 11

## 11. Identify why yielding can delay both vehicles

**Study a failed offer, then test a rule for withdrawing it.** The broad claim
that cooperation sometimes makes merging worse already has empirical
motivation and direct simulation precedents. The useful question is whether
a mainline vehicle can predict when its offer will go unused from the
messages it actually receives.

### Prior results that change the experiment

- **Observed behaviour.** [Daamen, Loot and Hoogendoorn, 2010](https://doi.org/10.3141/2188-12)
  measured 3,459 trajectories including 704 merging vehicles over 35 minutes
  on a 400 m freeway segment. Short accepted gaps subsequently expanded.
  [A two-site study in France and the Netherlands](https://www.sciencedirect.com/science/article/pii/S0968090X13001605)
  used both gap and relative speed to predict acceptance. A fixed target in
  seconds is a weak proxy for whether a particular driver will merge.
- **Corridor simulations.** [Jin et al., 2017](https://www.tandfonline.com/doi/full/10.1080/15472450.2016.1157021)
  report benefits from gap metering and a case where poorly used gaps reduce
  capacity. Their [two calibrated VISSIM models](https://www.researchwithrutgers.org/en/publications/gap-metering-for-active-traffic-control-at-freeway-merging-sectio/)
  distinguish highway operating conditions and compliance. The [FHWA I-66 study,
  2021, figure 18 and discussion](https://highways.dot.gov/sites/fhwa.dot.gov/files/FHWA-HRT-21-050.pdf#page=59)
  reports improved throughput and delay with tuned cooperation but warns that
  creating gaps too frequently can degrade performance. These are policy
  effects in simulations, distinct from observing a human accept a gap.
- **Explicit negotiation.** The [2024 Artery study](https://www.mdpi.com/2079-9292/13/23/4813)
  coupled ITS-G5 and SUMO for highway merging with maneuver coordination
  messages. [Shen et al., 2026, accepted manuscript](https://bura.brunel.ac.uk/bitstream/2438/34116/2/FullText.pdf)
  modelled persistent resource collisions in NR-V2X Mode 2 and converted
  predicted communication uncertainty into adaptive spatial margins for
  distributed predictive control. A radio-enabled merge or a generic
  loss sweep alone would add little. Both approaches use richer coordination
  or communication models than the one-way estimate below.

### What the INET case actually shows

![Approach speeds, speed requests and crossing instants for the three existing merge runs](../merge/merge.png)

*Figure 1. Existing [two-car runs](../merge/) with identical starting conditions,
OMNeT++ seed set 0 and SUMO seed 42. A vertical line marks the first sample
at or beyond the shared lane. The requested gap is a control input.*

| Requested gap | Mainline crossing | Ramp crossing | Extra time to cross vs control, mainline / ramp | First vehicle |
|---|---:|---:|---:|---|
| No request | 9.6 s | 11.3 s | 0 / 0 s | Mainline |
| 4 s | 15.6 s | 18.4 s | +6.0 / +7.1 s | Mainline |
| 8 s | 16.0 s | 11.3 s | +6.4 / 0 s | Ramp |

The 8 s offer changes order without advancing the ramp vehicle. The mainline
car pays 6.4 s. The 4 s offer costs the pair 13.1 extra vehicle-seconds before
the merge. The ramp car stops. Neither observation establishes an improvement
in throughput. The topology has a priority junction with one merge point,
whereas the empirical freeway studies allow drivers to choose a merge location.

```mermaid
flowchart TD
    A["Ramp car reports speed and position"] --> B["Mainline estimates arrival at constant speed"]
    B --> C["Mainline requests a lower speed"]
    C --> D{"Does the ramp car take the gap?"}
    D -->|Yes| E["Ramp crosses first"]
    D -->|Still yields| F["Ramp slows and estimated arrival moves later"]
    F -->|Fresh moving report| B
    F -->|Stopped or stale report| G["Withdraw cap and log the cause"]
    G --> H["Mainline may cross first"]
```

*Figure 2. A plausible feedback loop from the [current controller](../../../src/inet/applications/its/sumo/CooperativeMergeApp.cc).
This logic does not establish which condition caused a particular withdrawal.
A Cooperative Awareness Message (CAM) reports motion, without a commitment
to cross.*

### What would distinguish a communications problem from a junction problem?

1. **Keep the junction and remove radio uncertainty.** Supply ground-truth
   motion first at the same report instants, then at every traffic step.
   Record the predicted arrival, actual order, reason for withdrawal and
   applicable priority rule. If the delay survives both controls, stale
   CAMs are insufficient to explain it.
2. **Change the decision contract.** Compare no offer, the fixed rule, a
   rule that withdraws when projected acceptance becomes unlikely, and an
   explicitly acknowledged offer with a timeout. Match the available
   deceleration. Count extra messages and keep each policy's traffic visible
   to the radio. An acknowledgement is a proposed extension.
3. **Test transfer.** Vary arrival offset, relative speed, offer size, report
   gaps and traffic demand. Repeat on a second layout with an acceleration
   lane. Retain the single junction as a mechanism check. Distinguish offered
   gaps from gaps actually available at the time of merging.

The primary outcome is paired delay for all arrivals in a fixed demand
window, including followers. Allow queues to drain or account for unfinished
trips. Also report ramp delay, mainline delay, stopped fraction, minimum gap
and rejected offers. Freeze the withdrawal rule before testing the second
layout. Reject it as a general policy if the gains disappear there or if it
only moves waiting time to the ramp. A reversal confined to the priority
junction is a finding about the scenario's rules.
