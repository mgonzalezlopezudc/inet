# Can a moving sensor use the optical link?

**At the turn in the survey, steering both ends reduced delivery time
from 177.62 ms to 1.77 ms.** The fixed system still delivered the
observation by switching to acoustic. Steering just one end gave the
same result as leaving both ends fixed.

The surveyor tries a round trip before committing an observation to
the beam. This tests the return path as well as the outward path.
A timeout sends the observation over the acoustic subnet instead.

```mermaid
flowchart LR
    A["🌊 Survey sample"] --> B["🔦 Send optical probe"]
    B --> C{"Matching echo<br/>before deadline?"}
    C -->|Yes| D["Optical data"]
    C -->|No| E["🔊 Acoustic data"]
    D --> F["📥 Logger"]
    E --> F
```

*Figure 1. One decision per observation.* An echo confirms recent
two-way reachability. It reserves no channel time and cannot guarantee
that the next frame arrives.

## What changed at the turn

![Track positions and elapsed time for each of the three observations](doc/hybrid.png)

*Figure 2. A shows the sensor positions relative to the stationary logger.
B includes the probe exchange or the wait for timeout.* Both systems
used optical at 1 and 7 s. At 4 s the sensor was 10 m north and 10 m west
of the logger. The line of sight was 45° away from each fixed axis.

The [tracking cases](tracking.ini) give both the transmitter and receiver
25° of steering. This leaves 20° of pointing error, exactly the half-angle
of the beam and the receiver's field of view. A 24.99° beam limit misses
the logger. Steering preserves the beam's solid angle and corrects the
projected aperture using the remaining incidence angle. Both the
instantaneous geometry estimate and the radio use this calculation.

| Test at 4 s | Result | Explanation |
|---|---|---|
| 25° at both ends, 10 µW sensitivity | Optical | The ray lies on both cone edges. |
| Same settings, extinction doubled to 0.2 per metre | Acoustic | Too little light arrives. |
| 45° beam, 25° aperture, 31 µW sensitivity | Acoustic | The tilted aperture collects about 30.1 µW. |
| 45° at both ends, 31 µW sensitivity | Optical | At normal incidence the aperture collects about 32.1 µW. |

These are synthetic, two-node tests. Steering uses perfect knowledge
of the link direction for each transmission. It takes no time or energy
and does not model competing targets, acquisition or motor motion.
Both steering limits default to zero.

## What the exchange costs

The [sender](../../src/inet/applications/underwater/UnderwaterProbeApp.cc)
offers a 16-byte observation at 1, 4 and 7 s. Each offer starts with an
8-byte UDP probe. The logger echoes its sequence number. The sender checks
the source address, port and sequence and accepts one reply strictly
before the deadline. The observation packet is created at that decision,
so its ordinary packet delay excludes the probe. Figure 2 measures from
the scheduled offer instead.

At 10 m, two 71-byte frames at 1 Mbps plus propagation take 1.136088 ms.
An equal timeout sends data acoustically. One more nanosecond admits the
reply. With a 1 mW return transmitter, all three requests reached the
logger but none of its replies reached the sensor. All three observations
then used acoustic. Stopping while waiting cancels the observation.
In ProbeStop the reply reached the closed UDP port at 1.001136088 s.
The extra 79-byte optical MAC frame was an ICMP port-unreachable
response. No observation left the surveyor.
Use one outstanding probe and leave more than the timeout between offers.

## Reproduce the comparison

From the activated repository root, use fresh result directories.

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/hybrid-$mode" --mode "$mode" \
        --pattern 'underwateroptical/(hybrid|tracking).ini:' --jobs 3 &&
    python3 showcases/underwateroptical/check_hybrid.py "/tmp/hybrid-$mode"
done
python3 showcases/underwateroptical/plot_hybrid.py /tmp/hybrid-release
```

The [checker](check_hybrid.py) verifies departures on both MACs, echoed
bytes, decision and delivery timing, and receipt of each observation
exactly once. All eight [probe cases](hybrid.ini) and seven steering
cases passed in release and debug builds.

Two invalid probe settings exposed a cleanup failure. The simulator
reported the bad timeout or port, then tried to remove a radio before
registration. The radio now records its medium ID only after joining.
Both release runs now return the configuration error with exit code 1.
The [regression test](../../tests/module/RadioInitializationFailure_1.test)
isolates that sequence from the hybrid application.
