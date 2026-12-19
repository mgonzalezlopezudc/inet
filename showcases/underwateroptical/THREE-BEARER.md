# Selecting among optical, induction and acoustic links

A moving surveyor delivered each of three observations over a
different bearer. Optical delivered the first after **1.77 ms**,
magnetic induction delivered the close-range observation after
**22.68 ms**, and acoustic delivered the final observation after
**197.63 ms**. All times include probing.

![Survey positions, bearer choices and measured delivery times](doc/threebearer.png)

*Figure 1. The three observations are generated at 1, 4 and 7 s.
The comparator makes the same offers and probes the same two preferred
links, but its receiver sensitivities prevent both from succeeding.*

## Physical links and selection

The [survey](threebearer.ini) has three independent subnets and media.
Optical uses the original 1 Mbps link with a 20° cone and a minimum
modeled distance of 5 m. Induction uses the [coaxial loop power model](../acousticchannels/INDUCTION.md)
at 10 kHz carrier frequency, 100 kbps bitrate, 1 W drive power and
100 pW receive sensitivity. Acoustic carries the final fallback at
10 kbps. These are synthetic link settings. In particular the
induction bitrate is an abstract packet timing choice independent
of a real modulation and bandwidth implementation.

```mermaid
flowchart TD
    A["🌊 Observation offer"] --> B["🔦 Probe optical"]
    B --> C{"Matching reply<br/>within 5 ms?"}
    C -->|Yes| O["Send optical observation"]
    C -->|No| D["🧲 Probe induction"]
    D --> E{"Matching reply<br/>within 20 ms?"}
    E -->|Yes| I["Send induction observation"]
    E -->|No| F["🔊 Send acoustic observation"]
```

The sensor is 10 m away and aligned at the first offer. It is
within 2 m of the logger at the second and lies below the optical
model's minimum range. It is about 14.14 m away and 45° off axis
at the third. The close-range induction loop gain exceeds
sensitivity, but at the first and third positions its power falls
below sensitivity.

The [application](../../src/inet/applications/underwater/UnderwaterProbeApp.cc)
uses the original 8-byte echo token, the active probe's remote
address, port and exclusive deadline. The three destination addresses
are listed in optical, acoustic and induction order for compatibility
with the earlier two-bearer application. Induction is enabled by
setting a positive inductionProbeTimeout and a third destination.
Only one probe is outstanding at a time. Stop and crash operations
cancel the active deadline. The offer interval must allow all the probes.

| Case | Selected subnet sequence | Received observations |
|---|---|---:|
| HybridThree | Optical, induction, acoustic | 3/3 |
| HybridInductionLost | Optical, acoustic, acoustic | 3/3 |
| HybridInductionLate | Optical, acoustic, acoustic | 3/3 |
| HybridInductionStop | Optical | 1/2 offers before stop |
| HybridDark | Acoustic, induction, acoustic | 3/3 |
| HybridAcoustic | Acoustic, acoustic, acoustic | 3/3 |
| HybridOpticalLate | Acoustic, induction, acoustic | 3/3 |
| HybridInductionBoundary | Optical, acoustic, acoustic | 3/3 |
| HybridInductionTick | Optical, induction, acoustic | 3/3 |

The induction probe echo at 2 m takes exactly 11.360014 ms after
its departure, including propagation. At an equal deadline it
cannot authorize induction transmission. Adding one nanosecond
admits the same reply. A late optical echo also cannot authorize
the current induction probe. In HybridInductionStop the pending
second observation is canceled and the late echo reaches a
closed UDP socket, causing an ICMP port-unreachable frame.

At the second offer the induction choice reduces delay from
189.53 ms with both probes failing to 22.68 ms. These measurements
benefit from the clear, separate media and ideal coaxial induction
geometry. The selector checks recent bidirectional reachability.
It does not estimate battery energy, retry lost observations, or
reserve the induction or optical channel.

## Verification

All nine configurations passed in release and debug builds.
The checker verifies actual MAC frames on all three interfaces,
echoed bytes, observation sequence numbers and delivery times
from the prescribed trace geometry. Three invalid release cases
rejected a missing induction timeout, negative timeout and an
offer arriving while a previous probe was pending. All 31 earlier
hybrid, reservation and dynamic-tracking configurations also
passed in both builds.

From the activated repository root, enable InductionPathLoss
and OpticalAcousticComparison and use fresh output directories.

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/threebearer-$mode" --mode "$mode" \
        --pattern 'underwateroptical/threebearer.ini:' --jobs 3 &&
    python3 showcases/underwateroptical/check_threebearer.py "/tmp/threebearer-$mode" || exit 1
done
python3 showcases/underwateroptical/plot_threebearer.py /tmp/threebearer-release
```
