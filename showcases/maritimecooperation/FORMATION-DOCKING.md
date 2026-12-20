# Cooperative formations and autonomous docking

> **Using a downloaded copy?** This file belongs in `showcases/maritimecooperation/`.
> Relative links and figures resolve there in the INET checkout. From the INET root,
> run `python3 tests/maritime/maritime.py cooperation --mode release --jobs 4`.
> In the printed output directory, open `formation-docking/checker.log` for the
> measurements from `check_formation_docking.py` on `formation-docking.ini`.

This study extends the [packet-based localization and tracking
experiments](OBSERVATIONS.md) with two mission behaviors. Formation
followers maintain distinct offsets from the same moving leader.
A docking vehicle exchanges reservation and arrival messages with a
stationary dock, approaches its berth, charges and departs.

## 1. Formation control

```mermaid
flowchart TD
    A["📡 Leader position and timestamp"] -->|One acoustic broadcast| B["Follower 1"]
    A -->|Same broadcast| C["Follower 2"]
    B --> D["Estimate motion + offset 1"]
    C --> E["Estimate motion + offset 2"]
    D --> F["Bounded-speed waypoint"]
    E --> G["Bounded-speed waypoint"]
    B -->|Report expires| H["Hold position"]
    C -->|Report expires| I["Hold position"]
```

The existing 32-byte position beacon carries the leader's position
and timestamp. Each configured follower extrapolates the leader's
position from the two latest fresh reports and adds its own offset
and motion lookahead to obtain a waypoint. Each follower independently
expires reports and holds until a valid report returns.

There are three fixed geometries in the horizontal plane. The leader
moves along positive X at 1 m/s while followers can travel at 2 m/s.

| Formation | Follower 1 offset (m) | Follower 2 offset (m) |
|---|---|---|
| Triangle | (-4, -3) | (-4, 3) |
| Line astern | (-4, 0) | (-8, 0) |
| Survey line abreast | (0, -5) | (0, 5) |

These are Cartesian formation slots. The model assumes a common frame,
distinct configured offsets and a cooperative leader. The waypoint
controller permits instantaneous changes of heading and speed.
Formation offsets remain fixed relative to the coordinate axes.
Collision avoidance and vehicle dynamics require additional controllers.

## 2. Autonomous docking

```mermaid
sequenceDiagram
    participant V as 🤿 AUV
    participant D as ⚓ Dock
    V->>D: Request (timestamp, lease deadline)
    D->>V: Grant (berth and approach coordinates)
    Note over V: Move to approach, then berth
    V->>D: Arrival (reported position)
    D->>V: Confirmation
    Note over V: Charge battery
    Note over V: Reverse approach leg
    V->>D: Release
```

One vehicle and one designated stationary dock exchange 65-byte
UDP messages over the acoustic interface. The station grants an
exclusive reservation to its configured peer and accepts an arrival
report only inside its berth tolerance and before the lease deadline.
The vehicle follows the granted approach and berth waypoints. Charging
begins when the confirmation arrives. The dock app feeds power into
the vehicle's standard INET energy storage through the electrical
power generator contract. After charging, the vehicle moves back to
the approach point and releases the berth.

Both sides receive the same expiry deadline and identify messages using
the original request timestamp. Late messages cannot renew a lease.
If a grant or confirmation is lost, the vehicle cannot charge from
that exchange. The station releases its reservation on timeout or
receipt of the release message.
Before charging, the vehicle checks that both the charging period and
the outbound maneuver can finish before the lease ends. Lifecycle
shutdown or crash cancels the local maneuver and disconnects charging
power. This experiment models one designated vehicle per dock.

The example uses a 3 W constant charging profile, 5 s charging period,
25 J initial charge and a nominal 50 J capacity. These parameters are
synthetic. The INET battery limits the stored energy to its capacity.
No dock-assistance force, connector geometry, station power budget or
vehicle propulsion draw is modeled in this fixture.

## 3. Verification

The campaign includes the three geometric formations, a no-extrapolation
comparison, communication blackout and stale reports. Docking cases
cover the complete exchange, capacity saturation, a short lease and
lost grant or confirmation. Independent checks use transmitted packet
times, state vectors, sampled kinematics and the battery energy trace.

![Measured formations, docking route and battery histories](doc/formation-docking.png)

*Figure 1. Panels A–C show the measured vehicle tracks for the three
formations, with circles at start, squares at the end and crosses at
the final desired follower slots. Panel D shows the RMS slot error
across the two followers, with the noise blackout shaded. Panel E
shows the docking path. Panel F shows the energy stored in the
vehicle's INET battery.*

### Formation results

The slot error is the distance from a follower to the leader's true
position plus that follower's configured offset. The independent
probe records the three vehicle positions every 50 ms. The table
reports the RMS error across both followers and all 401 sample times.

| Case | Slot RMSE (m) | Minimum follower-to-follower separation (m) |
|---|---:|---:|
| Triangle | 1.368 | 6.000 |
| Line astern | 1.723 | 3.462 |
| Survey line abreast | 2.916 | 10.000 |
| Triangle, last report | 1.981 | 6.000 |
| Triangle, blackout | 3.608 | 6.000 |
| Triangle, stale reports | 13.957 | 10.198 |

Velocity prediction reduces the triangle's full-run slot RMSE by
30.9% relative to following the last reported leader position. The
line-astern transient brings followers closer than their assigned
4 m slot spacing. Survey line formation takes longer to establish
from the initial positions. During the blackout, both followers
hold at 9.500 s and reacquire a report at 14.683 s. The stale-report
case accepts no reports and both followers remain at their initial
positions.

Ten leader packets are sent in every formation case. With both
followers receiving the same broadcast, the normal triangle delivers
20 valid follower observations from ten transmissions.

### Docking results

| Case | Vehicle outcome | Final battery energy (J) |
|---|---|---:|
| Nominal | Complete | 40.000 |
| Capacity limited | Complete | 30.000 |
| Short lease (7 s) | Charge refused | 25.000 |
| Lost grant | Complete after retry | 40.000 |
| Lost confirmation | Lease expires without charging | 25.000 |
| Departure too late (12 s lease) | Charge refused | 25.000 |
| Lost release | Vehicle completes, station lease expires | 40.000 |
| Crash during charge | Power disconnected at 9 s | 31.435 |

In the nominal case, the grant arrives at 0.919 s, the vehicle reaches
the entry waypoint at 4.950 s and reaches the berth at 6.450 s.
Confirmation arrives at 6.855 s and the vehicle receives 3 W for
five seconds, adding 15 J. The vehicle departs at 11.855 s, completes
its outbound leg at 13.355 s and the station accepts the release at
13.559 s. A lost first grant delays the entire successful exchange
by 20 s. Lost confirmation and short-lease cases receive no charging
power. The crash at 9 s terminates charging immediately.

### Reproduction

The first formation run transmitted at the UDP layer but delivered no
beacons to followers. INET's IPv4 limited-broadcast forwarding was
disabled by default. Enabling it on the leader produced the expected
single acoustic broadcast per interval. The first docking run also
needed the node status module required by the real energy storage.
The final model incorporates both configuration corrections.
All 14 new cases passed in release and debug builds. The 24 existing
task assignment, navigation, localization and tracking cases passed
in both modes as well, for 76 verified runs in total. The package
architecture check passed.

From the repository root with the INET and OMNeT++ environments active:

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/formation-docking-$mode" --mode "$mode" \
        --pattern 'maritimecooperation/formation-docking.ini:' --jobs 3 &&
    python3 showcases/maritimecooperation/check_formation_docking.py "/tmp/formation-docking-$mode" || exit 1
done
python3 showcases/maritimecooperation/plot_formation_docking.py /tmp/formation-docking-release
```

The checker verifies every accepted observation's propagation
delay, independently integrates all vehicle paths, and reconstructs
lease timings from packet airtime, distance and speed. It compares
the entire battery trace with the integral of the confirmed charging
interval and nominal capacity. The architecture check covers the
cooperative application package.
