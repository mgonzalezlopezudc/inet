# Can a timely pose report prevent a crossing?

> **Using a downloaded copy?** This file belongs in `showcases/maritimecooperation/`.
> Relative links and figures resolve there in the INET checkout. From the INET root,
> run `python3 tests/maritime/maritime.py cooperation --mode release --jobs 4`.
> In the printed output directory, open `cooperation/checker.log` for the
> measurements from `check_cooperation.py` on `omnetpp.ini`.

With two crossing vehicles, the measured minimum separation
increased from **0.283 m to 4.201 m** when the yielding AUV received
and acted on the first usable position and velocity report.
The maneuver delayed its arrival from 10.9 s to 16.9 s.

![Crossing paths, yield location and measured separation histories](doc/avoidance.png)

*Figure 1. A shows the crossing and the actual yield location.
B uses positions sampled every 50 ms. The shaded interval shows
the nominal six-second hold. In the recovery case the vehicle
waits longer while reports are unavailable.*

## Local prediction from received packets

AUV 1 moves east from (0,5) m to (10,5) m starting at 0.5 s.
AUV 2 moves north from (5,0) m to (5,10) m starting at 0.9 s.
Both have speed 1 m/s and common depth 10 m. Each sends a
56-byte UDP pose report once per second containing a 64-bit
simulation timestamp and six 64-bit floating-point position
and velocity coordinates.

```mermaid
flowchart TD
    A["📡 Receive peer position and velocity"] --> B{"Expected peer and fresh timestamp?"}
    B -->|Yes| C["Project closest approach over 8 s"]
    B -->|No| D["Keep current command"]
    C --> E{"Yielding role and predicted separation below 2 m?"}
    E -->|No| D
    E -->|Yes| F{"Would stopping achieve at least 2 m?"}
    F -->|No| D
    F -->|Yes| G["⏸ Hold position"]
    G --> H["Wait at least 6 s"]
    H --> I{"Fresh report and safe predicted resume?"}
    I -->|No| H
    I -->|Yes| J["▶ Resume waypoint"]
```

For relative position $r$ and relative velocity $v$, the
controller uses constant-velocity extrapolation. It advances
the peer position by the timestamp age and minimizes predicted
distance over an eight-second horizon. If relative velocity is
nonzero, the time of closest approach is

$$
t_c = \max(0, \min(8, -(r \cdot v)/\lVert v\rVert^2)).
$$

The predicted separation is $\lVert r+vt_c\rVert$. Only AUV 2
has the configured yielding role. It stops if the predicted
separation is below 2 m and the same calculation using zero
own velocity predicts at least 2 m. The first actionable report
arrives at 1.699164285 s. AUV 2 holds at (5,0.799164285) m.

The vehicle waits at least six seconds and resumes only with
a report less than 1.5 s old and sufficient predicted separation
for its proposed motion. If the check fails it reconsiders
after another 1.5 s.

| Scenario | Sampled minimum separation | AUV 2 behavior | Arrival |
|---|---:|---|---:|
| AvoidanceYield | 4.201 m | Hold 6 s, resume | 16.9 s |
| AvoidanceDisabled | 0.283 m | No yield | 10.9 s |
| AvoidanceStale | 0.283 m | Ignore reports older than 100 ms | 10.9 s |
| AvoidanceParallel | 6.794 m | No conflicting tracks | 10.9 s |
| AvoidanceNoResume | 4.201 m | Hold while later reports are lost | — |
| AvoidanceResumeAfterLoss | 4.201 m | Hold 9 s, resume after reports return | 19.9 s |

The stale control intentionally chooses a freshness threshold
shorter than the frame airtime and propagation. The controller
cannot predict a threat from rejected reports. In the recovery
case a noise burst lasts from 2.2 to 9 s, and the vehicle
resumes at 10.699164285 s on its next valid reconsideration.

## Model scope

This is a deterministic point-vehicle simulation, with exact
local positions and velocities, ideal clocks, instantaneous
stopping, a preassigned yielding role and finite-horizon
constant-velocity prediction. The vehicle position reports
actually travel over the acoustic MAC and UDP. The application
cannot guarantee clearance under arbitrary loss, outdated
information, sudden peer maneuvers or finite actuator response.
The reported minima are sampled trajectory distances, with
50 ms sampling, and are evidence for these synthetic runs only.

The [checker](check_cooperation.py) independently integrates
both trajectories, matches the accepted report times to the
actual peer departures, checks closest-approach predictions and
checks the hold, resume and arrival times. See the
[reproduction commands](README.md#reproduce-the-results).
