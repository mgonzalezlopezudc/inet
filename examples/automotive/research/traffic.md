# How connected vehicles affect surrounding traffic

[Research review](README.md) · Topics 12–14

## 12. How many vehicles need equipment, and where?

**Fleet penetration alone cannot predict who benefits.** Consider six
cars in one lane with three equipped to receive speed advice. Grouping
the equipped cars leaves just one unequipped car immediately behind the
group. Alternating the cars creates three such encounters.
The arrows point from leader to follower. Each thick arrow marks a chance
for an unequipped driver to react directly to an equipped car's speed
change. Drivers farther back may also react, and passing can change the order.

```mermaid
flowchart TB
    subgraph grouped["Grouped · one exposed follower"]
        direction LR
        A["Equipped"] --> B["Equipped"] --> C["Equipped"] ==> D["Unequipped"] --> E["Unequipped"] --> F["Unequipped"]
    end
    subgraph alternating["Alternating · three exposed followers"]
        direction LR
        G["Equipped"] ==> H["Unequipped"] --> I["Equipped"] ==> J["Unequipped"] --> K["Equipped"] ==> L["Unequipped"]
    end
```

In a driving simulator with 60 participants, unequipped followers crossed
the stop line sooner after a signal change behind an assisted leader.
The leader had both speed advice and start-up assistance, so the study
cannot isolate the effect of advice alone
([Preuk et al., 2016](https://doi.org/10.1016/j.trf.2016.09.008)).
In a network simulation of green light optimal speed advisory systems,
[Eckhoff et al. (2013)](https://doi.org/10.1109/VNC.2013.6737596)
found up to 11.5% lower CO₂ emissions in light traffic. In dense traffic,
emissions rose for unequipped vehicles. More recent simulations show
that traffic volume, lane count and signal count all affect the result
([Walch et al., 2026](https://doi.org/10.1109/ACCESS.2025.3650027)).

Ordering also matters when vehicles cooperate automatically.
[Xu et al. (2025)](https://doi.org/10.1016/j.physa.2025.130940)
varied clustering at fixed penetration in a stochastic car-following model.
Tighter groups improved average speed and energy use while increasing
speed fluctuations. Their controllers could cooperate within a platoon.
Cars receiving roadside signal advice have no such requirement.

**Proposed test.** Extend the [signal advice comparison](../../../showcases/wireless/itsg5/sumo/intersection.ini)
to a stream of vehicles. At 25%, 50% and 75% penetration, compare grouped,
random and evenly spaced assignments under light and near-capacity demand.
Rotate the assignments across departure positions to balance exposure to
red lights. Pair each run with identical vehicles and arrivals but advice
disabled. Test whether spreading equipped cars reduces stops per
unequipped car more than grouping them, and whether
that advantage reverses under load. Report trip delay by group as well.
Repeat with perfect signal timing to separate imperfect information from
the effect of following a slower car.

## 13. When can cooperative cruise control damp a phantom jam?

A phantom jam is a stop-and-go wave that develops without a physical
bottleneck. Drivers produced one on a circular track
([Sugiyama et al., 2008](https://doi.org/10.1088/1367-2630/10/3/033001)).
Controlling a single vehicle among more than 20 cars damped waves in
later track experiments
([Stern et al., 2018](https://doi.org/10.1016/j.trc.2018.02.005)).
On Interstate 24 near Nashville, [Hayat et al. (2025)](https://doi.org/10.1109/MCS.2024.3503402)
observed less speed variation around one controlled vehicle in rush-hour
traffic. That local result came from the [100-vehicle CIRCLES deployment](https://doi.org/10.1109/MCS.2024.3498552).
It cannot establish how much congestion fell across the whole motorway.

**String stability** asks whether a disturbance grows as successive
vehicles respond. A platoon of identical cars using commercial adaptive
cruise control amplified a 6 mph speed disturbance to 25 mph in a field
test ([Gunter et al., 2021](https://doi.org/10.1109/TITS.2020.3000682)).
Cooperative adaptive cruise control (CACC) adds information from other
vehicles to onboard sensing. [Ploeg et al. (2011)](https://doi.org/10.1109/ITSC.2011.6082981)
observed string-stable behavior in six cars at 0.7 s headway with about
150 ms communication delay. Those numbers belong to that controller.

At the same nominal headway, [Lei et al. (2012)](https://doi.org/10.1186/1687-1499-2012-116)
found greater amplification with higher packet loss in SUMO, Simulink
and OMNeT++. Their controller reused the latest reported acceleration.
[Alsuhaim et al. (2021)](https://doi.org/10.1109/TVT.2021.3119620)
already simulated adapting headway to the length of loss bursts.
[Wang et al. (2026)](https://doi.org/10.1016/j.vehcom.2026.101004)
derived spacing limits for a controller that predicts through delays and
packet losses, then evaluated it in simulation.

**Proposed test.** The [three-car example](../connected/#d-cooperative-cruise-control)
lasts three seconds. Its [controller](../../../src/inet/applications/its/sumo/CooperativeCruiseControl.cc)
uses the predecessor's reported speed and position and withdraws its speed
cap when the report expires. Extend the straight road and platoon, settle
at a speed below the cap, then impose small periodic speed changes on the
leader. At each frequency, divide each follower's speed amplitude by its
predecessor's after transients decay. Test whether bursts that trigger
withdrawal push this ratio above one where evenly distributed losses of
equal count do not. For example, replay a 700 ms gap in reports with
600 ms and 1 s expiry limits so only the first triggers withdrawal.
Record actual vehicle gaps. Include lossless and ordinary SUMO
car-following controls. Recheck with a shorter traffic step. A gain above
one shows amplification under that condition. A finite sweep cannot prove
stability at every frequency. To test spontaneous jams separately, adapt
the controller to measure distance along a ring, reproduce waves without
control, then compare their decay at the same density with control enabled.

## 14. Who pays for emergency priority, and when do queues recover?

The [two-signal simulation](../../../showcases/wireless/itsg5/sumo/README.md#measured-trips-and-reproduction)
saved the emergency vehicle 15.1 s and cost each crossing car 15.2 s.
Those seconds describe one arrival pattern. Adding them assigns equal
weight to every trip, a value judgment that the experiment cannot settle.

The observation window matters. [Teng et al. (2010)](https://oasis.library.unlv.edu/fac_articles/302/)
used GPS traces from paratransit vehicles and found lower speeds on
crossing streets during signal preemption, when the normal sequence
changes for an emergency vehicle. In Gwacheon, [Kim and Kim (2026)](https://doi.org/10.12815/kits.2026.25.4.122)
found urban link speeds changed by at most 0.5 km/h comparing the first
quarters of 2023 and 2024. Such averages can hide short queues. Their
61.2% dispatch-time saving used navigation estimates for ordinary vehicles
as the baseline, so it cannot isolate the effect of preemption.

Restoring signal coordination and clearing accumulated queues are separate
tasks. In SUMO, [Chen et al. (2024)](https://doi.org/10.1049/itr2.12518)
reduced mean delay for non-priority vehicles during peak preemption and
recovery from 88.36 to 75.61 s by compensating affected movements.
Off-peak delays barely changed. Neither mean identifies the worst-served
approach.

**Proposed test.** The [local controller](../../../src/inet/applications/its/sumo/CorridorPriorityApp.cc)
can end a side-road green once per signal. Extend it to repeated emergency
trips and compare fixed timing, the existing early clearance and a policy
that restores lost green time after passage. Preserve yellow intervals.
Vary arrival phase, spacing between calls and cross traffic with matched
demand. Test whether compensation reduces the worst approach's 95th
percentile wait without increasing median emergency travel time. Measure recovery
from passage until each queue stays within one vehicle of its fixed-time
counterpart for two cycles. Report runs that end before recovery separately.
