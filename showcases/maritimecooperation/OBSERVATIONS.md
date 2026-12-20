# Cooperative localization and target tracking

> **Using a downloaded copy?** This file belongs in `showcases/maritimecooperation/`.
> Relative links and figures resolve there in the INET checkout. From the INET root,
> run `python3 tests/maritime/maritime.py cooperation --mode release --jobs 4`.
> In the printed output directory, open `observations/checker.log` for the
> measurements from `check_observations.py` on `observations.ini`.

The experiments use the same 32-byte UDP position beacon over a shared
acoustic interface. Four surveyed, stationary beacons support a stationary
vehicle's three-dimensional position fix. A moving beacon supports a
following vehicle's constant-velocity target estimate. Both receivers
process only configured sources and enforce an observation lifetime.

## 1. Localization

```mermaid
flowchart LR
    A["📡 Anchor 0"] --> R["Receiver: arrival time"]
    B["📡 Anchor 1"] --> R
    C["📡 Anchor 2"] --> R
    D["📡 Anchor 3"] --> R
    R --> T["Subtract calibrated transmission delay"]
    T --> S["Convert propagation time to range"]
    S --> F["3D multilateration"]
    F --> G{"Geometry and residual valid?"}
    G -->|Yes| P["Estimated position"]
    G -->|No| Q["Invalid fix"]
```

Each anchor sends its Cartesian position and simulation timestamp.
For synchronized clocks, a direct link and known non-propagation
delay, range is `soundSpeed × (arrivalTime − sendTime − serializationDelay)`.
The existing runtime range solver combines the four ranges.
An independent expiry event removes old samples. The receiver has no
mobility pointer and cannot read its own true position.

The 10 kbit/s link, 1500 m/s propagation speed and calibrated 176 ms
delay are synthetic experiment parameters. A real one-way ranging system
would additionally require clock synchronization, transmit-time
stamping and a delay calibration that tracks medium access and
modem processing. A range residual is a consistency measure.
Estimating position covariance requires a measurement error model.

## 2. Target tracking

```mermaid
flowchart LR
    A["🎯 Moving beacon"] -->|Timestamp and position| B["Validate source and age"]
    B --> C["Two consecutive positions"]
    C --> D["Estimate velocity"]
    D --> E["Extrapolate to reception time"]
    E --> F["Bounded-speed waypoint controller"]
    B -->|Reports expire| G["Hold position"]
    F --> H["🤿 Following vehicle"]
```

The tracker calculates velocity using the difference between two
source positions divided by their timestamp separation. It projects
the latest received position to the current time, then adds a
configurable lookahead before commanding the local waypoint controller.
With only one fresh observation, it follows the reported position.
An expired report clears the estimate and stops the following vehicle.
After loss, the first new report starts a fresh estimate.

The position is a cooperative report from the target itself. This
experiment assumes the target has a position source and that the
target's motion is approximately linear between reports. A target that
does not transmit its position would need a separate observation model.
The tracker seeks the target's position, so separation may reach zero.
A stand-off or collision-avoidance controller is required for formation
following.

## 3. Verification

The experiment matrix covers four-beacon localization, coplanar
geometry, incorrect delay calibration, loss and reacquisition, tracking
with and without velocity extrapolation, a temporary blackout and
reports that are already stale when they arrive.

![Measured localization geometry, following separation and estimate lifetime](doc/observations.png)

*Figure 1. (A) Surveyed anchor arrangement and estimated fix, with all
coordinates in metres. (B) Measured separation over 20 s, including the
7–13 s noise blackout (shaded). (C) Estimate validity transitions in
the localization and tracking blackout experiments.*

### Localization results

| Case | Valid fixes | Observed behavior |
|---|---:|---|
| Localization | 14 | First fix at 1.894 s, maximum position error 0.000000768 m |
| Coplanar anchors | 0 | Rank-deficient 3D geometry |
| Calibration error | 0 | 6 ms offset produced 9.662 m range RMS residual, exceeding 0.1 m threshold |
| Blackout | 7 | Fix expired at 5.500 s and returned at 7.894 s |

The nominal sub-micrometre error reflects the ideal direct-path
geometry and nanosecond time resolution of this simulation. It is
the numerical error of the fixture. The noise blackout removes a
subset of reports, and the estimator waits until four fresh
non-coplanar observations are available again.

### Target tracking results

| Case | Accepted reports | Report-time position RMSE (m) | Mean separation (m) |
|---|---:|---:|---:|
| Velocity extrapolation | 10 | 0.057 | 1.159 |
| Last reported position | 10 | 0.178 | 2.076 |
| Blackout and recovery | 7 | 0.096 | 3.235 |
| Already-stale reports | 0 | — | 13.917 |
| Target stops after 6 m | 10 | 0.080 | 0.933 |

Mean separation is the average of all 401 independent position
samples at 50 ms intervals. Report-time RMSE compares the estimate
at each accepted report with the actual target position at that
arrival time. For the straight trajectory, extrapolation reduces
mean separation by 44.2% and report-time RMSE by 68.1%.
During the blackout, the tracker holds at 9.500 s and resumes
after a fresh report at 14.681 s. The velocity estimate also
adapts when the target stops, with a temporary extrapolation error.

### Reproduction and checks

The first attempt exposed an overly broad mobility type wildcard
that also configured antenna mobility. Restricting it to host
mobility restored the intended antenna behavior. The final matrix
passed all nine configurations in both release and debug builds.
The existing 15 task allocation and navigation configurations also
passed in both modes. The application package passed architecture
checks.

From the repository root with the INET and OMNeT++ environments active:

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/observations-$mode" --mode "$mode" \
        --pattern 'maritimecooperation/observations.ini:' --jobs 3 &&
    python3 showcases/maritimecooperation/check_observations.py "/tmp/observations-$mode" || exit 1
done
python3 showcases/maritimecooperation/plot_observations.py /tmp/observations-release
```

The checker calculates beacon arrival times from the known geometry,
reconstructs sample expiry independently, recomputes target estimates
from the transmitted timestamps and independently integrates both
vehicles' movement. It checks all sampled positions, separation and
waypoint arrival events in the tracking cases.
