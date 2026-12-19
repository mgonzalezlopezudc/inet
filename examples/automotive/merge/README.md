# Cooperative merging using received CAMs

The mainline vehicle can let a ramp vehicle enter first by slowing down
before their lanes converge. In this experiment an 8 s target gap reversed
the crossing order and delayed the mainline vehicle by 6.4 s. The ramp
vehicle crossed at the same time as in the control. A smaller 4 s target
delayed both vehicles and the ramp vehicle came to a stop.

![Measured approach speeds for the control, 4 s target and 8 s target](merge.png)

Each line ends at the last speed sample before the front bumper crosses
the start of the shared lane. Vertical lines mark the first SUMO sample
at or beyond the crossing, 161.8 m along the X axis. Both vehicles start
at 15 m/s. The road assigns priority to the mainline vehicle.

| Configuration | Mainline crossing | Ramp crossing | Mainline minimum speed | Ramp minimum speed |
| --- | ---: | ---: | ---: | ---: |
| `Control` | 9.6 s | 11.3 s | 15.00 m/s | 6.17 m/s |
| `ShortGap`, 4 s target | 15.6 s | 18.4 s | 2.05 m/s | 0.00 m/s |
| `Cooperate`, 8 s target | 16.0 s | 11.3 s | 5.55 m/s | 6.17 m/s |

## How a vehicle yields

```mermaid
flowchart LR
    R["Ramp vehicle<br/>station 11"] -->|"CAM over ITS-G5"| C["Mainline station 10<br/>CamService"]
    C -->|"Peer identity, position,<br/>generation time and speed"| A["CooperativeMergeApp"]
    M["Mainline SumoMobility"] -->|"Local position and speed"| A
    A -->|"Speed target or withdrawal"| M
    M -->|"Lowest active target"| S["SUMO<br/>priority junction"]
    S -->|"100 ms traffic samples"| M
    S -->|"100 ms traffic samples"| R
```

[CooperativeMergeApp](../../../src/inet/applications/its/sumo/CooperativeMergeApp.cc)
listens to the local CAM service. A Cooperative Awareness Message (CAM)
from the designated ramp vehicle supplies the distance and speed for a
constant-speed arrival estimate. The mainline vehicle divides its own
remaining distance by the estimated time to the peer's arrival plus the
configured gap. It caps the requested speed at its current speed. SUMO
still applies acceleration, car-following and priority rules.

For example, with 120 m left on each approach and both vehicles moving
at 15 m/s, the peer is about 8 s away. An 8 s target gap gives a mainline
target of 7.5 m/s. Actual separation can differ. The app withdraws its
request when the peer passes the merge point, stops or sends no fresh
report. In the 4 s case the ramp vehicle stopped while yielding at the
junction. The mainline vehicle then regained speed and crossed first.
The measured 8 s case produced 4.7 s of separation at the crossing.

Both gap settings are illustrative sensitivity choices for these short,
nearly straight approaches toward increasing X. The model assumes a known
peer, a common time origin and one merge point. It estimates distances
in the horizontal plane. It does not negotiate a reservation or choose
a lane. A single deterministic traffic demand and seed cannot establish
a generally preferable gap.

## Reproduce the comparison

Enable `ItsG5SumoShowcases` and `SumoEmbedded`, build INET in debug mode
and run the following in this directory with the INET environment loaded.

```sh
inet --debug -u Cmdenv -c Cooperate -r 0 '--*.sumoManager.backend="embedded"'
python3 check.py /tmp/auto-merge --plot merge.png
```

The check runs six 21 s configurations with seed set 0 and SUMO seed 42.
The recorded comparison used embedded SUMO 1.25.0 and OMNeT++ 6.5.0.
The INI defaults to TraCI for installations without the embedded library.
Use `--backend traci` with the check script for that configuration.
The figure uses Matplotlib. Omit `--plot` to run the assertions alone.
The three additional configurations probe rejection of stale CAMs
(`Stale`), rejection of another station's CAMs (`WrongPeer`), and withdrawal
180 ms after generation despite interleaved radio delivery (`Expire`).
The common ITS time origin of 64,000 ms places the 16-bit CAM timestamp
wrap 1.536 s into each run.

The [road network](merge.net.xml) was generated with SUMO netconvert 1.25.0.

```sh
netconvert -n merge.nod.xml -e merge.edg.xml -o merge.net.xml
```
