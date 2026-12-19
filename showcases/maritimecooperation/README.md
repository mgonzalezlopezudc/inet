# Cooperative underwater missions

The two AUVs communicate over a native shared acoustic link using
21-byte task bids, 56-byte pose reports or 32-byte position beacons. Their controllers
command continuous, bounded-speed waypoint motion. The experiments
use a common Cartesian coordinate system, synchronized simulation
time, fixed task positions and synthetic link settings.

| Study | Main result | Cases |
|---|---|---:|
| [Distributed task allocation](TASKS.md) | Distinct assignments despite a shared preferred task, including replanning after one-sided bid loss and vehicle restart | 9 |
| [Cooperative navigation](NAVIGATION.md) | A received velocity report triggers a yield that raises sampled minimum separation from 0.283 m to 4.201 m | 6 |
| [Cooperative localization and target tracking](OBSERVATIONS.md) | Four surveyed beacons support a static 3D fix. Extrapolating target motion reduces mean following separation from 2.076 m to 1.159 m. | 9 |

These are separate controller experiments. Assignment minimizes
travel distance for two vehicles and two tasks. Navigation estimates
closest approach over a finite horizon and assigns right of way in
advance. The controllers do not yet combine the two objectives.
Reaching a waypoint models arrival at a task location, without a
sensor dwell, data transfer or propulsion energy model.

## Reproduce the results

Enable the CooperativeUnderwaterNetworking feature. From the
repository root with matching INET and OMNeT++ environments active,
use fresh result directories.

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/cooperation-$mode" --mode "$mode" \
        --pattern 'maritimecooperation/omnetpp.ini:' --jobs 3 &&
    python3 showcases/maritimecooperation/check_cooperation.py "/tmp/cooperation-$mode" || exit 1
done
python3 showcases/maritimecooperation/plot_cooperation.py /tmp/cooperation-release
```

The checker verifies actual UDP bid departures, accepted bid epochs,
task decisions, waypoint arrival times, sampled positions and
separation. It also recomputes closest approach from independently
integrated trajectories and the timestamps of the transmitted reports.

All 15 configurations passed in both release and debug builds.
The [observation experiments](OBSERVATIONS.md#reproduction-and-checks)
add nine configurations that also passed in both modes.
The six additional invalid release configurations rejected an
out-of-range rank, zero decision window, duplicate target coordinates,
zero waypoint speed, zero clearance and zero report lifetime.
The mobility and cooperative application packages passed their
architecture checks.

See the [earlier centralized mission studies](../maritimeswarm/MISSION-CONTROL.md)
for collection, energy and docking models.
