# Adaptive underwater networking study

The accompanying [Python study](network_study.py) explores a controller that
uses delivery outcomes to switch access modes during a single run. It also
selects a relay using depth, link probability, remaining energy and a bound
on position uncertainty. It is an analytical event simulation with synthetic
inputs. It does not configure or run the INET MAC, ranging, routing or PHY
modules.

```mermaid
flowchart LR
    A["📡 Sensor record"] --> B["Available neighbor beacons"]
    B --> C["Depth, uncertainty and energy filter"]
    C --> D["Select relay"]
    D --> E["Transmit and retry"]
    E --> F["Delivery outcome"]
    F --> G["Change access mode after repeated outcomes"]
    G --> E
    H["⏱ Timestamp pairs"] --> I["Clock offset and rate estimate"]
```

Each record arrives five seconds after the previous one. There are two
synthetic relays. East becomes unavailable from 50 to 90 seconds. A relay
must be shallower than the 100 m source, have uncertainty no greater than
5 m and enough energy for an attempt. A cost combining depth, link success
probability and energy breaks ties by identifier.

The baseline always uses ALOHA. The adaptive controller switches to a
reservation abstraction after two consecutive failed records and switches
back after four consecutive successes. A reservation increases the assumed
per-attempt success factor from 0.65 to 0.95 and costs 30% more energy.
Each record gets at most three attempts. Independent random numbers are
generated for every record and attempt before either policy runs. They
therefore face the same random draws. These factors are scenario assumptions,
not measurements of an actual acoustic MAC.

The example fits a straight line to two pairs of reference and remote
timestamps. It then constructs two-way timestamp exchanges with four
known anchors. Removing the fitted remote clock rate from each response
interval yields four ranges. A least-squares solution estimates position.
The demonstration assumes exact reference times, constant sound speed and
known anchors. It does not simulate message loss or propagation asymmetry.
The position estimate is recorded for inspection and does not influence
the relay choices. The model provides an explicit control for the 1%
synthetic rate error used by the existing [live ranging comparison](README.md).

The `estimate_remote_rate` helper also fits the slope of local round-trip
duration against remote turnaround duration. This uses only exchanged
durations, assuming the range remains constant across at least two
different turnarounds and the initiator clock rate is known. A test recovers
the 1.01 rate from three ideal exchanges. A single fixed-turnaround
measurement cannot distinguish propagation delay from responder clock rate.
The [native clock calibration experiment](CLOCK-CALIBRATION.md) implements
the same timing principle in the INET ranging endpoint. It sends two
real simulated frames per anchor and uses their recorded clock durations.

Run from this directory.

```sh
python3 -m unittest -v test_network_study
python3 network_study.py --seed 0 > results.json
```

The default 30-record run produced these outcomes.

| Policy | Delivered | Attempts | West energy left | East energy left |
|---|---:|---:|---:|---:|
| Fixed ALOHA | 22 | 61 | 18.00 J | 0.40 J |
| Adaptive | 23 | 56 | 20.00 J | 0.24 J |

These are one seeded run and do not establish an average improvement.
## Cooperative discovery, forwarding and position

The same command includes a separate deterministic example. It records
beacons from east and west at 0 s, then refreshes west at 4 s. Beacon
validity is five seconds and excludes the expiry instant. Both neighbors
are available at 4 s. Only west remains at 5 s. The table stores the latest
beacon per identity and rejects an older refresh.

At 4 s, the controller selects east first. Its attempt fails and costs
1.3 J in reserved mode. West then succeeds for the same cost. A delivered
record identity is retained, so submitting it again cannot make another
attempt or another delivery. An individual relay is also skipped when its
remaining energy cannot pay the full reserved-mode cost. Each relay starts
with 3 J and retains 1.7 J.

For localization, the first node uses three known anchors to calculate its
own position at (0, 100) m. A peer then uses that computed fix with two
known anchors to calculate (30, 40) m. The inputs are ideal distances. The
example performs no message exchange or error propagation for the first
node's fix. It therefore demonstrates the data dependency, without a
claim about distributed localization accuracy.

The beacon arrivals, forwarding outcomes and position measurements are
inputs to this analytical example. There is no beacon airtime, packet
contention, distributed synchronization, or network traffic exchange.
Further work must connect the controller and position estimate to native
INET modules and compare independently measured clock and localization
errors under matched conditions.
