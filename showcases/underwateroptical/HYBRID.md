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

The [dynamic tracking study](DYNAMIC-TRACKING.md) uses separate
antenna mobility with a sampled pointing controller and finite slew
rate in place of the instantaneous steering correction.

The [three-bearer comparison](THREE-BEARER.md) adds a close-range
magnetic induction probe before acoustic fallback.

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

## Reserving the acoustic channel

The [reservation study](reservation.ini) uses INET's existing Slotted
FAMA protocol on the acoustic interface. At the turn, the logger received
the observation **653.97 ms after the offer**, compared with **177.62 ms**
for immediate acoustic fallback. Both delivered all three observations.
This two-node run measures the added wait and control traffic. It cannot
show whether a reservation prevents collisions between competing sensors.

```mermaid
sequenceDiagram
    participant S as 🌊 Surveyor
    participant L as 📥 Logger
    Note over S: 4.005 s · Optical probe timed out
    S->>L: 4.160 s · Request to send
    alt Grant received
        L->>S: 4.320 s · Clear to send
        S->>L: 4.480 s · Observation
        Note over L: 4.654 s · Delivered to application
        L->>S: 4.800 s · Acknowledgment
    else Grant too weak
        L--xS: 4.320 s · Grant lost
        S->>L: 4.640 s · Retry
        Note over L: 4.778 s · Retry reception ends
        Note over L: 4.960 s · Original reservation expires
    end
```

*Figure 3. Times beside arrows mark transmission starts.* The 5 ms
optical timeout misses the 4.000 s slot. The next request slot begins
155 ms later. Each 160 ms control slot allows 130.4 ms of airtime,
10 ms for propagation and 19.6 ms of guard time. The 10 kbps data frame
occupies 165.6 ms. The logger delivers it before sending the acknowledgment.

| Case | Acoustic requests | Successful reservations | Observations delivered |
|---|---:|---:|---:|
| ReserveSurvey, fixed axes | 1 | 1 | 3/3 |
| ReserveClear, 25° steering | 0 | 0 | 3/3 |
| ReserveDark, no optical contact | 3 | 3 | 3/3 |
| ReserveLost, weak grant | 1 | 0 | 2/3 |
| ReserveExpiry, 10 ms exchange lifetime | 0 | 0 | 2/3 |
| ReserveRetry, weak grant and one retry | 2 | 0 | 2/3 |

In ReserveRetry the logger received the second request while it still
held the first grant. The [MAC](../../src/inet/linklayer/acousticfama/AcousticFamaMac.cc)
accepts a request only when no grant is active. The logger therefore
sent just one grant. Its transmit power stayed at the deliberately weak
setting of 10⁻²⁰ W, so a later retry alone would not repair the return link.

### Waiting for a possible grant to expire

The optional FAMA parameter `waitForGrantExpiry` uses the full
reservation window as the origin of the next backoff when CTS is
missing. The sender still treats the CTS as missing at its original
deadline. It can drop an exhausted or expired exchange immediately.

```mermaid
flowchart LR
    A["4.320 s<br/>Grant lost"] --> B["4.480 s<br/>CTS deadline"]
    B --> C["4.640 s<br/>Original retry"]
    C --> D["4.960 s<br/>Receiver grant expires"]
    D --> E["5.120 s<br/>Deferred retry"]
    E --> F["5.280 s<br/>Second grant"]
```

In the matched weak-return cases, both policies sent two requests.
The original policy elicited one grant, while the deferred policy
elicited two. Both delivered two of three observations because the
return power stays too low for the sender to decode either grant.
The benefit is an additional opportunity to negotiate after a
transient failure. Permanent outage still prevents delivery.

The deferred policy also respects the exchange lifetime. With a
1.2 s lifetime starting at 4.005 s, the first exchange fits but
there is insufficient time for a second complete exchange. The MAC
reports failure without sending a second request.

Waiting is conservative when the original request itself was lost.
The extra slots then add delay without freeing any receiver grant.
For this reason the parameter defaults to false and can be selected
per scenario. The two added cases passed in release and debug builds.

## Reproduce the comparison

From the activated repository root, use fresh result directories.
Enable AcousticReservationMac for the reservation cases.

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/hybrid-$mode" --mode "$mode" \
        --pattern 'underwateroptical/(hybrid|tracking).ini:' --jobs 3 &&
    python3 showcases/underwateroptical/check_hybrid.py "/tmp/hybrid-$mode"
    python3 tests/maritime/campaign.py "/tmp/reservation-$mode" --mode "$mode" \
        --pattern 'underwateroptical/reservation.ini:' --jobs 3 &&
    python3 showcases/underwateroptical/check_reservation.py "/tmp/reservation-$mode"
done
python3 showcases/underwateroptical/plot_hybrid.py /tmp/hybrid-release
```

The [checker](check_hybrid.py) verifies departures on both MACs, echoed
bytes, decision and delivery timing, and receipt of each observation
exactly once. All eight [probe cases](hybrid.ini) and seven steering
cases passed in release and debug builds.
The [reservation checker](check_reservation.py) also passed all eight
cases in each build. It compares transmission and reception intervals,
reservation outcomes and the sequence numbers and times at the logger.

Two invalid probe settings exposed a cleanup failure. The simulator
reported the bad timeout or port, then tried to remove a radio before
registration. The radio now records its medium ID only after joining.
Both release runs now return the configuration error with exit code 1.
The [regression test](../../tests/module/RadioInitializationFailure_1.test)
isolates that sequence from the hybrid application.
