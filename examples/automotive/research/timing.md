# Which delays reach the driver or controller?

[Research review](README.md) · Topics 1 and 2

**Track the identity, age and effect of each command all the way to the consumer.**
A transmission can succeed without updating the controller. An update can also
reach the controller earlier without changing when the traffic simulator acts.
These are different questions and require different controls.

## 1. Separate scheduling delays from co-simulation timing

### What is already known

| Evidence | What it establishes | Consequence for this study |
|---|---|---|
| [Sommer, German and Dressler, 2011, §3.3](https://www.ccs-labs.org/bib/sommer2011bidirectionally/sommer2011bidirectionally.pdf) and [Plexe, 2014](https://ieeexplore.ieee.org/document/7013309/) | The Veins work explicitly identifies synchronization granularity as a limitation. Plexe couples communication impairments with vehicle models and platoon control. | Coupling traffic, networking and driving is an established method. |
| [Kalirajan, Mader and Kastner, 2021](https://doi.org/10.4271/2021-26-0490) | The authors simulated an electronic control unit (ECU) to CAN to ECU chain and instrumented a real implementation with synchronized clocks and injected load. | Use stage timestamps and independent timing checks. This benchmark does not validate our actuator. |
| [Deng et al., 2025](https://doi.org/10.1109/TITS.2025.3598466) | The authors bounded delays across vehicles, coordinated scheduling with cruise control and tested with hardware in the loop. Their design combines an optical vehicle network with cellular V2X. | Even the combination of internal and wireless delay is prior art. A different bus alone makes a weak contribution. |
| [Li, Ivanov and Seitz, 2026](https://www.mdpi.com/2076-3417/16/15/7518) and [Fizulin et al., 2026](https://www.mdpi.com/2673-7590/6/6/264) | The first paper separates perception, communication, decisions and actuation in an OMNeT++/Veins/SUMO platform. The second tracks first reception, warning and control separately in NR-V2X simulations, including 140 emergency-vehicle-warning runs. | A stronger test varies physical timing and simulation resolution independently and checks whether a design decision changes. |

### A discriminating test

In the [connected example](../connected/) the rear car queues a direct request
at 810.248 ms or an onboard request at 812.146 ms. The
[scenario manager](../../../src/inet/mobility/sumo/SumoScenarioManager.cc)
advances SUMO, publishes the sample and only then submits pending requests.
Both requests therefore enter the 900 ms submission, with the first observed
speed decrease at 1,000 ms. This is a result for one phase and one road.

![Two timing diagrams comparing the observed pair of request times with a synthetic pair that straddles a SUMO boundary](timing.svg)

*Figure 1. The lower panel shifts both request times by 89 ms as a thought
experiment. It keeps the 1.898 ms difference fixed. A real shift of the
source event can also change the wait for the FlexRay slot.*

For a fixed extra delay **d** shorter than a submission interval **T**, two
requests fall into different intervals over a fraction **d/T** of uniformly
distributed arrival phases. With 1.898 ms and 100 ms this is **1.898%**.
This is a check on an idealized sampler, not a measured probability. Synchronized
sources, time-varying delays, command replacement and exact boundary ties
break the simple interpretation. A late submission need not change speed.

1. **Check the sampler.** Inject paired requests at fixed offsets on either
   side of a boundary and exactly on it. Record submission and observation
   separately. Report tie handling. Test the analytical fraction away from ties.
2. **Hold control semantics fixed.** Use the same activation and absolute
   release time in both paths. The current [direct responder](../../../src/inet/applications/its/sumo/DenmHazardResponseApp.cc)
   tracks warning expiry while the [actuator](../../../src/inet/applications/automotive/vehicle/BrakeActuator.cc)
   starts a hold on receipt. Otherwise changing latency also changes the release.
3. **Vary one clock at a time.** Sweep the hazard offset across a common period
   of the FlexRay cycle and traffic step. Compare direct, replayed delay and
   live bus paths. Repeat at finer traffic steps, keeping controller cadence
   fixed. Check the no-warning trajectories at every step. [SUMO's action step](https://eclipse.dev/sumo/docs/Simulation/Safety.html)
   governs vehicle decisions separately from integration, subject to step
   compatibility. [Treiber and Kanagaraj](https://arxiv.org/abs/1403.4881)
   show that integration choices themselves affect car-following accuracy.
4. **Decide on the application outcome.** Compare paired minimum bumper gaps
   and their sensitivity to refinement. Keep each vehicle's immediate leader
   explicit because the example has three cars. Report dropped commands
   separately. If the ordering disappears under refinement, report the range
   of step sizes that caused it. If it persists, trace the first divergence
   back through the schedule. Neither outcome alone validates real braking.

## 2. Test whether a fresh state can hide a lost event

[Grenier, Havet and Navet, ERTS 2008](https://nicolas.navet.eu/publi/FlexRay_RTaW.pdf)
already distinguished the first FlexRay frame carrying an update from repeated
transmissions and analyzed asynchronous producers. [Thiele et al., 2016](https://link.springer.com/article/10.1007/s11241-015-9243-y)
analyzed CAN-to-Ethernet gateway packing, including overwriting and lossless
buffers. Comparing queue policies only on latency would repeat part of that work.

[Tang et al., DAC 2023](https://60dac.conference-program.com/presentation/?id=RESEARCH1189&sess=sess148)
consider event-triggered chains that refresh their data. [Ahmad, Pestana and
Baunach, 2026](https://doi.org/10.1016/j.sysarc.2026.103909) follow data
through automotive software functions running at different rates and
optimize their assignment to tasks. These methods give a useful reference
for tracing what the consumer reads. Whether a discarded transition was
required by the application still has to be specified separately.

[Günzel et al., ECRTS 2023](https://drops.dagstuhl.de/entities/document/10.4230/LIPIcs.ECRTS.2023.10)
prove equivalence of **maximum** reaction time and maximum data age under
their chain definitions. Counting them as two independent worst-case gains
would need justification. Here **age of information** at time *t* means *t*
minus the generation time of the newest accepted sample. A previously
accepted value can be old and still correct. [Maatouk et al., author preprint](https://arxiv.org/abs/1907.06604)
formalize a different cost that accounts for how long the estimate is wrong.

```mermaid
sequenceDiagram
    participant C as CAN producer
    participant G as Latest value buffer
    participant R as FlexRay consumer
    C->>G: 1 ms • Activate, sequence 21
    C->>G: 4 ms • Clear, sequence 22
    G->>R: 5 ms • Clear, sequence 22
    Note over R: State is correct and 1 ms old
    Note over R: Activation 21 was never observed
```

*Figure 2. Illustrative sampling without transport delay. For a state signal
the result can be correct. For an event log that must record both transitions
it is incomplete. An expired command must never be replayed as a new action.*

The [gateway](../gateway/) already repeats slot 3 every 5 ms and sends a
separate Ethernet frame for each admitted update. A 30 ms ingress outage
dropped three of ten inputs. The example uses fixed bytes and the peer check
counts slots. It cannot yet measure consumer freshness.

**Proposed test.** Encode source identity, sequence and generation time.
Log before ingress, on buffer replacement and at consumption. Vary pulse
width around one cycle, then add outages independently. Compare latest
value, a bounded first-in-first-out queue and explicit event acknowledgement
under the same byte budget. Use a constant value with advancing timestamps
as a control. Report time with incorrect state, missed required transitions,
obsolete actions after recovery and age at use. Separate ingress loss from
overwrite with the ingress log. A policy earns a recommendation only within
the signal semantics and load range where it meets both the state and event
requirements. The Ethernet tap alone cannot establish what FlexRay delivered.
