# Adaptive charging and reliable berth coordination

> **Using a downloaded copy?** This file belongs in `showcases/maritimecooperation/`.
> Relative links and figures resolve there in the INET checkout. From the INET root,
> run `python3 tests/maritime/maritime.py cooperation --mode release --jobs 4`.
> In the printed output directory, open `adaptive-dock/checker.log` for the
> measurements from `check_adaptive_reliable_dock.py` on `adaptive-reliable-dock.ini` and `adaptive-rounding.ini`.

The [energy and shared dock experiments](ENERGY-SHARED-DOCK.md)
showed two limitations of the first shared-berth model. A fixed
charging interval could leave a vehicle unable to perform its
remaining survey, and overlapping release and cancellation
packets could keep the logical reservation occupied until
the end of its lease.

This study extends the existing cooperative docking station
and vehicle applications. Both the adaptive charging decision and
the reliable packet exchange are configurable. Existing configurations
retain their fixed charging and packet timing.

## 1. Adaptive charging

```mermaid
flowchart TD
    A["⚓ Arrival confirmed"] --> B["🔋 Read local stored energy"]
    B --> C["Estimate clearance + survey + return energy"]
    C --> D["Add reserve and planning margin"]
    D --> E{"Energy deficit?"}
    E -->|No| F["Depart without charging"]
    E -->|Yes| G["Divide deficit by estimated net charging power"]
    G --> H["Limit by battery capacity, lease and service duration"]
    I["Waiting berth requests"] --> H
    H --> J["Charge for selected interval"]
    J --> K{"Clearance affordable?"}
    K -->|Yes| L["Clear berth and reassess survey"]
    K -->|No| M["Hold at berth without release"]
    F --> K
```

The vehicle computes the energy required for the planned clearance
maneuver and the remaining outbound and return survey legs. The
estimate includes propulsion, hotel and configured radio planning
power, the mission reserve, and an optional charging margin.
When the station confirms arrival, the vehicle reads the local
INET battery and calculates the estimated net charging power as
charging power minus hotel load and the radio planning allowance.
An already sufficient battery requires no charging. Otherwise the
requested interval is the energy deficit divided by estimated net
charging power, rounded up to the simulation time resolution.

The nominal storage capacity bounds the charge target. The configured
maximum charging duration, the remaining lease time after reserving
the clearance maneuver, and an optional station service limit bound
the charging interval. A station can offer a shorter maximum interval
when another request is waiting. The limit is fixed when arrival is
first confirmed and remains the same if confirmation must be repeated.
The cap is carried in an eight-byte duration field appended to the
65-byte confirmation. A confirmation without a charge limit retains
its original length.

After the charging interval the vehicle checks whether it has energy
to clear the berth, then reassesses its mission using the actual
battery state after clearance. The power-based energy model integrates
actual propulsion, hotel and radio state consumption and generated
charging power. The planning estimate influences the decision; the
energy storage accounts for the electrical behavior.
Adaptive mission admission and berth clearance use the sum of the
individually rounded waypoint travel times. With a zero reserve the
vehicle must retain positive energy beyond the estimated travel
requirement, because the INET battery initiates a crash at depletion.
The recorded target energy is the full requested amount before
clipping it to nominal capacity.

## 2. Reliable docking exchange

```mermaid
sequenceDiagram
    participant V as 🤿 AUV
    participant D as ⚓ Shared dock
    V->>D: Request (token, deadline)
    D-->>V: Queued, if berth busy
    D->>V: Grant
    V-->>D: Grant ACK
    Note over V: Approach and align
    V->>D: Arrival
    D-->>V: Confirmation
    Note over V: Charge, clear berth
    V->>D: Release
    D-->>V: Release ACK
```

Both participating applications can enable bounded retransmissions.
The vehicle retries its request until it receives a grant or queue
acknowledgment. The station retries a grant until it receives the
matching grant acknowledgment or arrival report. The vehicle retries
the arrival until confirmation. It can also retry a cancellation or
release independently of its subsequent mission movement.

Every reservation has the original request token, the configured
peer address and an exclusive lease deadline. The station continues
to use one bounded waiting queue and one active reservation. A repeat
message for that reservation can elicit the same response, but cannot
allocate a second place in the queue, start a second charging interval,
or release a different vehicle's berth. The station retains the most
recent terminal response for each configured source so a lost final
acknowledgment can be recovered.

The retry count and interval bound repeated traffic. A message
reaching its exclusive lease deadline is expired. A station crash
does not authorize a new reliable berth reservation during an
unexpired existing lease. The model still relies on cooperative
participants and an agreed position and time frame. Occupancy sensing
and physical collision avoidance are separate mechanisms.
The station clears waiting requests and outstanding grant retry
timers when it stops. A restarted station preserves the active
reservation and rearms its original expiry. Clients whose queued
state was lost must wait for their own lease to expire before making
a fresh request.

The reliable exchange adds four message kinds to the existing
65-byte packet layout: queued acknowledgment, grant acknowledgment,
release acknowledgment and cancellation acknowledgment. A
retransmission uses the same token, peer and deadline. Receipt of a
duplicate request or arrival can trigger response replay, and the
sender's timed retry budget remains bounded.

## 3. Verification strategy

The study will compare the existing fixed-charge baseline with
adaptive charging for the same mission and battery. It will
also compare operation with and without reliable message exchange
under matched noise intervals, including a lost grant, confirmation,
release or terminal acknowledgment. The shared-berth experiments
measure the effect of queue-aware charging limits and cancellation
on the number of surveys completed and the time the reservation
occupies the berth.

![Adaptive charging, packet recovery and shared-berth measurements](doc/adaptive-reliable-dock.png)

*Figure 1. (A) Integrated battery energy for the three matched
30 J start cases, with completion or refusal marked. (B) Measured
charging and survey intervals through each scenario's horizon.
(C) Completed surveys and vehicles with positive stored energy
at 80 s. (D) Berth release times under matched packet losses.
(E) A lost release acknowledgment and idempotent response replay.
(F) Shared berth reservation and nonempty-queue intervals, with
distinct markers for terminal acknowledgments received by the two
affected vehicles.*

### Single-vehicle adaptive charging

The reference configuration starts with 30 J, uses a 2 W propulsion
load and 0.2 W hotel load, and estimates radio power at 0.15 W.
Charging delivers 8 W to the battery. The target includes the
8 J mission reserve. Equal mission geometry and actual radio
settings are used in both the fixed and adaptive case.

| Case | Charge duration (s) | Generated energy (J) | Survey return (s) | Energy at return (J) |
|---|---:|---:|---:|---:|
| Fixed interval | 6.000 | 48.000 | 32.855 | 18.410 |
| Adaptive | 4.967 | 39.737 | 31.822 | 10.406 |
| Adaptive, 2 s maximum | 2.000 | 16.000 | — | — |
| Adaptive, insufficient clearance | 1.000 | 8.000 | — | — |
| Adaptive, already-sufficient remainder | 0 | 0 | 26.582 | 87.548 |
| Initially sufficient, direct survey | 0 | 0 | 20.500 | 24.875 |

Adaptive charging reduces the charging duration and generated
energy by 17.2% in the matched reference mission. It returns
1.033 s earlier, with more than 8 J remaining. At the common 40 s
horizon, the fixed and adaptive batteries hold 16.624 J and
8.361 J respectively. The adaptive vehicle receives less
energy from the berth. At confirmation the adaptive vehicle
has 17.001 J available, requests a target of 55 J, and divides
the 37.999 J deficit by 7.65 W estimated net charging power.
The selected interval is 4.967 s. In the two-second
case the vehicle completes clearance but refuses its survey. The
one-second case has a deliberately long clearance waypoint; it
cannot fund that leg and holds at the berth without sending a
release. Its logical reservation expires at 60.500 s.

The zero-charge case deliberately uses a conservative 5 W radio
planning allowance and higher initial capacity to exercise the
path where a request was justified at the start, but the
remaining route can be afforded on arrival. It departs immediately
upon confirmation. These values isolate the decision branch,
and are synthetic sensitivity inputs.

Three additional millisecond-resolution cases isolate the positive
energy check. At 3 m/s, each of two 1 m legs is rounded to
334 ms. At one watt they require 0.668 J. With zero configured
reserve, initial capacities of 0.667 J and exactly 0.668 J
both result in refusal. A capacity of 0.669 J allows both
legs to complete at 1.168 s with 0.001 J remaining.

### Priority station and adaptive charging

The three-vehicle scenarios retain the previous priority policy
for vehicle 2, the same initial 30 J batteries and an 80 s
observation horizon. Generated energy and completed surveys depend
on the duration accepted by each vehicle and the time it spends
waiting for the single berth.

| Case | Generated energy by vehicle (J) | Completed survey vehicle IDs | Positive battery at 80 s |
|---|---|---|---:|
| Fixed six-second priority | 48, 0, 48 | 0 | 3 |
| Adaptive priority | 39.780, 0, 51.681 | 0, 2 | 2 |
| Adaptive + 5 J margin | 45.008, 0, 57.081 | 0, 2 | 3 |
| Adaptive, 2 s queued cap | 16, 47.020, 16 | 1 | 3 |

Vehicle 2 in the fixed case leaves the berth with insufficient
energy to start its assigned survey. Adaptive charging provides
the additional time it needs; it finishes at 51.444 s, and
vehicle 0 finishes at 31.828 s. Vehicle 0 subsequently consumes
its energy through hotel and radio operation, reaching zero
at 73.007 s. The additional 5 J charging margin results in
two completed surveys and keeps all three vehicles operational
at the 80 s horizon. This margin addresses continued load after
mission completion and is a scenario choice.

The two-second limit while others wait reduces early berth
occupation. Both early clients subsequently refuse their surveys;
the last vehicle receives a longer charge and completes at
59.776 s. The queue-demand limit therefore trades individual
mission completion for earlier berth access under these inputs.

### Reliable packet exchange under loss

The direct docking tests use a 20 s lease beginning at the
request time of 0.500 s. The reliable mode permits two timed
retransmissions per exchange after the initial transmission,
at one-second intervals. The charging period remains fixed at
five seconds with three watts of power. The table reports
vehicle completion and the time at which the station releases
its logical reservation.

| Lost message | Reliable mode | Vehicle completion (s) | Reservation freed (s) | Energy generated (J) |
|---|---|---:|---:|---:|
| Grant | Off | — | 20.500 | 0 |
| Grant | On | 14.355 | 14.559 | 15 |
| Confirmation | Off | — | 20.500 | 0 |
| Confirmation | On | 15.355 | 15.559 | 15 |
| Release | Off | 13.355 | 20.500 | 15 |
| Release | On | 13.355 | 14.559 | 15 |
| Release ACK | On | 13.355 | 13.559 | 15 |
| All grant retries lost | On | — | 20.500 | 0 |

The confirmation-loss case retransmits the arrival twice
and charges for precisely one five-second interval. The lost
release acknowledgment causes a duplicate release; the dock
replays the acknowledgment without reopening the freed reservation.
When all grant attempts fail, each sender reaches its configured
retry limit and retains the original lease expiry. A vehicle
crash at 9 s disconnects charging immediately.

### Shared-station retry timing

The equal-interval retry experiment exposes a recurring collision
at the unchanged transmission phase. The station receives vehicle
1's cancellation, begins transmitting its acknowledgment, and
cannot receive vehicle 2's release during that half-duplex
transmission. At the vehicle, the overlapping release corrupts
the acknowledgment. Both sides repeat with the same one-second
retry interval.

The detailed Cmdenv log confirms the last attempt. The station
begins the cancellation ACK transmission at 37.709580 s. The
release reaches the dock at 37.747329 s, while the 202.4 ms ACK
is being transmitted, and its reception is ignored. The radio
at vehicle 1 reports unsuccessful ACK reception at 37.919160 s.
The station retains the occupied reservation until 62.500 s.

A separate matched comparison applies the same 34.7–36.0 s
noise blackout with reliable mode off and on. With reliability,
vehicle 1's retry interval is 0.8 s, vehicle 2's is 1.4 s.
Additional reception and ACK traffic changes the energy consumed
while waiting, so the cancellation occurs one second earlier in
the reliable run. The deterministic blackout covers both initial
terminal messages despite this timing difference.

| Terminal event | Reliable off | Reliable on, staggered retries |
|---|---:|---:|
| Cancellation accepted (s) | — | 36.560 |
| Cancellation ACK received (s) | — | 36.769 |
| Active reservation freed (s) | 62.500 | 37.350 |
| Release ACK received (s) | — | 37.558 |

Vehicle 1 uses two cancellation retries and vehicle 2 uses one
release retry. The staggered reliable run frees the berth
25.150 s earlier than its matched unreliable control. The
synchronized retry case remains a separate counterexample to
assuming every retry increases delivery reliability.

In the station-restart case the station crashes at 8 s and
restarts at 10 s during the first client's docking exchange.
Later requests cannot receive the berth while that original
reservation is active. The first client clears the berth and
the station accepts the release at 13.561 s. The two queued
vehicles are then served sequentially; all three finish their
charging maneuvers. Here the station lifecycle represents the
communication controller; the vehicle's confirmed charging
interval continues locally while the station controller is down.

## 4. Verification and reproduction

The independent checker reconstructs each vehicle's trajectories
from the state transitions and waypoint geometry, checks the
packet kind and exact propagation timing, correlates responses
with request and lease timing, verifies retry budgets and
station state changes, and integrates actual power to compare the
recorded battery capacity with the expected energy balance.
The three coarse-resolution cases run with a separate INI file,
since OMNeT++ sets time resolution globally in the General
section of the configuration.
The first coarse-resolution fixture also used an overly broad
mobility wildcard, which configured antenna mobility and failed
initialization. Restricting the wildcard to the nodes restored
the intended mobility. Checking the observed retry timestamps
also revealed that a common INI wildcard had shadowed the
staggered per-vehicle retry settings. Putting the specific
assignments first restored the intended 0.8 s and 1.4 s periods.

The final 26 configurations pass in both release and debug builds.
There is exact equality across the two build modes of 4,219
recorded numeric vector series and 465,150 timestamp-value pairs.
The checker was also exercised on five deliberately corrupted
traces (charge duration, capacity, position, release state and
retry ordinal) and rejected each. The independent implementation
review and the scoped architecture check passed.

All 68 earlier cooperative mission configurations also pass in
release and debug builds. The debug regression campaign process
was terminated after recording 47 successful cases. The remaining
21 configurations were rerun, completed successfully, and checked
together with the 47 recorded results. The final implementation
has 188 verified runs across the new and previous configurations.

From the repository root with the INET and OMNeT++ environments active:

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/adaptive-reliable-dock-$mode" --mode "$mode" \
        --pattern 'maritimecooperation/(adaptive-reliable-dock|adaptive-rounding).ini:' --jobs 3 &&
    python3 showcases/maritimecooperation/check_adaptive_reliable_dock.py --complete \
        "/tmp/adaptive-reliable-dock-$mode" || exit 1
done
python3 showcases/maritimecooperation/plot_adaptive_reliable_dock.py /tmp/adaptive-reliable-dock-release
```

For the detailed half-duplex overlap trace:

```sh
bin/inet --release -u Cmdenv -f showcases/maritimecooperation/adaptive-reliable-dock.ini \
    -c ReliablePrioritySynchronizedRetries -r 0 --result-dir=/tmp/dock-overlap \
    --cmdenv-express-mode=false --cmdenv-log-level=detail
```

Each configuration is a deterministic seed-zero experiment. The
figure is reproducible from the verified vectors, and regeneration
of the same input produces a byte-identical image. Same-binary
repeatability and independent variation of field measurements
remain untested.
