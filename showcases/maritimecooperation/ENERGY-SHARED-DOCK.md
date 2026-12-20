# Energy-aware missions and shared docking stations

> **Using a downloaded copy?** This file belongs in `showcases/maritimecooperation/`.
> Relative links and figures resolve there in the INET checkout. From the INET root,
> run `python3 tests/maritime/maritime.py cooperation --mode release --jobs 4`.
> In the printed output directory, open `energy-shared-dock/checker.log` for the
> measurements from `check_energy_shared_dock.py` on `energy-shared-dock.ini`.

The [formation and docking experiments](FORMATION-DOCKING.md) established
a packet-controlled berth and confirmed charging. This study extends the
vehicle's local decision to a survey return mission, and extends the dock
to serve several vehicles using one bounded reservation queue.

## 1. Energy-aware survey mission

```mermaid
flowchart TD
    A["🔋 Read local battery"] --> B["Estimate survey + return energy and reserve"]
    B --> C{"Enough energy?"}
    C -->|Yes| D["Travel to survey and return"]
    C -->|No| E{"Enough for dock approach and waiting?"}
    E -->|Yes| F["⚓ Request docking"]
    E -->|No| G["Hold position"]
    F --> H["Confirmed charge and departure"]
    H --> I{"Enough for survey and return?"}
    I -->|Yes| D
    I -->|No| G
```

The controller reads the vehicle's INET residual energy capacity.
For a planned path length `d` and waypoint speed `v`, it estimates
travel energy as `d/v × (propulsionPower + hotelPower + radioPowerBudget)`.
The outbound survey and return legs must fit within the available
energy after retaining the configured reserve. When they do not,
the vehicle checks its locally surveyed dock coordinates and the
configured allowance for waiting and radio traffic. It requests
charging only if the approach also fits. After confirmed charging
and clearing the approach waypoint, it reassesses the survey.
While waiting, it checks the battery once per request interval. If
the residual energy falls below the approach requirement and reserve,
it transmits a cancellation and holds. The grant's actual coordinates
are checked again before starting the approach.

Actual energy is integrated by the existing electrical storage
model. During travel, the vehicle draws propulsion and hotel power.
When waiting or charging, it draws hotel power. The radio uses
INET's state-based energy consumer, so actual communication power
depends on radio state. The planning allowance is independent of
that measured radio power.

The initial survey fixture uses a 2 m/s waypoint speed, 2 W
propulsion, 0.2 W hotel load, 0.15 W radio planning allowance, 8 J
reserve and 4 J waiting allowance. Its 40 m direct return mission
requires an estimated 55 J, including the reserve. The dock
uses an 8 W, 6 s charging interval. These are synthetic inputs
with known energy and timing budgets.

## 2. Shared docking station

```mermaid
flowchart LR
    A["🤿 Vehicle 1"] --> Q["Bounded reservation queue"]
    B["🤿 Vehicle 2"] --> Q
    C["🤿 Vehicle 3"] --> Q
    Q --> P{"Berth available?"}
    P -->|No| Q
    P -->|Yes| D["⚓ Grant one reservation"]
    D --> E["Arrival confirmation and charging"]
    E --> F["Clear approach and release"]
    F --> P
```

The station matches each request by source IP address and original
request timestamp. Requests carry an exclusive expiry deadline.
While a reservation is active, other configured vehicles can enter
the bounded waiting queue. Pending requests expire independently.
The default policy serves waiting requests in arrival order. A
configured priority group is served first among currently waiting
requests, with FIFO order within each group. An active reservation
is never preempted.
The station removes a pending reservation when the corresponding
client cancellation arrives. If the client cancels before beginning
the approach following a grant, the reserved berth is released.

After a client leaves the berth and reaches its distinct clearance
waypoint, it transmits the release to the station. A short guard
interval of 20 ms in this fixture precedes the next queued grant. If a release is lost, the
reservation expires at the agreed deadline. A lost grant also
holds the reservation until expiry. The next valid request can
then be served. This is a cooperative lease for one berth; physical
collision avoidance and physical occupancy sensing after crash or
failed communication are separate model requirements.

The fixture has three vehicles with staggered request times at
0.5, 1.5 and 2.5 s. Each requests 3 s of charging at 3 W and
has a distinct clearance waypoint. The shared station serves one
vehicle at a time. Queue waiting, propulsion, hotel load and
charging affect the individual battery histories.

## 3. Experiment matrix

The energy study compares an energy-aware decision with the same
initial energy and an unconditional survey, plus a sufficiently
charged vehicle, a refused approach and a charge insufficient for
the subsequent survey. The shared station study compares FIFO,
priority service, queue expiry, queue overflow and a lost initial
grant. Four paired integrated fleet cases compare FIFO and priority
with six- and eight-second charges. Independent verification checks
message causality, lease order, survey completion, every sampled
vehicle position and integrated power.

![Measured battery trajectories, survey progress, queue waits and fleet outcomes](doc/energy-shared-dock.png)

*Figure 1. (A) Electrical storage under five mission decisions.
(B) Distance from the survey home, including the halted uncontrolled
vehicle. (C) Per-vehicle wait to the shared berth under two policies.
(D) Vehicles that charged and completed surveys in the integrated
cases. Numbers above the completed-survey bars identify the vehicles.*

### Single-vehicle mission results

The results below use a common 40 s observation period. Consumed
energy integrates hotel, propulsion and radio power, including
post-mission hotel and radio load. Generated energy is the integral
of confirmed charging. Final battery energy is evaluated at 40 s.

| Case | Initial (J) | Survey return (s) | Consumed (J) | Generated (J) | Final (J) |
|---|---:|---:|---:|---:|---:|
| Energy aware, charge first | 30 | 32.855 | 61.376 | 48 | 16.624 |
| Unconditional survey | 30 | — | 30.000 | 0 | 0 |
| Sufficient energy, direct | 70 | 20.500 | 50.000 | 0 | 20.000 |
| Approach refused | 16 | — | 10.000 | 0 | 6.000 |
| Insufficient charge | 30 | — | 28.376 | 16 | 17.624 |

With the same 30 J initial battery, the aware controller returns
successfully with 18.410 J at mission completion. The unconditional
control reaches the survey waypoint at 10.500 s, depletes its battery
at 13.778 s on the return leg and crashes. With 70 J available,
the controller completes the direct survey in 20.500 s and has
24.875 J at mission completion. The short-charge control leaves
the dock with 24.626 J, below the 46.775 J required for the
remaining survey and return, so it holds at the clearance waypoint.

The aware charge-first case consumes 2.314 J at the radio,
compared with 2.000 J in the sufficiently charged direct case.
This includes idle radio power for the full observation period and
the extra dock messages. The 8 J reserve is a mission admission
budget. Continuing hotel and radio operation after reaching a
destination or refusing departure can subsequently reduce the
battery below it.

### Shared berth results

Waiting time starts when the station receives a request and ends
when it transmits the grant. In the 65 s fixed-service fixture,
three successful vehicles each receive 9 J of charging. A vehicle
waits without propulsion but continues to draw its configured
0.1 W hotel load.

| Policy or fault | Charging order | Waits in service order (s) | Vehicles charged |
|---|---|---|---:|
| FIFO | 0, 1, 2 | 0, 11.871, 23.741 | 3 |
| Priority for vehicle 2 | 0, 2, 1 | 0, 10.870, 28.030 | 3 |
| Queue expiry | 0, 1 | 0, 11.871 | 2 |
| Queue capacity one | 0, 1 | 0, 11.871 | 2 |
| Lost first grant | 1, 2 | 12.810, 24.680 | 2 |

The priority policy shortens vehicle 2's waiting time by
12.871 s, with a corresponding increase in vehicle 1's wait.
The station receives the last release at 42.591 s under both
policies. In the lost-grant case its first lease expires at 14.500 s
and the next queued grant is sent at 14.520 s.

### Integrated fleet results

All three vehicles start with 30 J. Each attempts a 40 m survey
round trip, but the third vehicle has a longer dock approach and
clearance route. Charging produces 48 J in a six-second slot or
64 J in an eight-second slot.

| Policy | Charge (s) | Charged vehicles | Completed surveys | Total consumed (J) | Total generated (J) |
|---|---:|---|---|---:|---:|
| FIFO | 6 | 0, 1 | 0, 1 | 163.420 | 96 |
| Priority for 2 | 6 | 0, 2 | 0 | 136.919 | 96 |
| FIFO | 8 | 0, 1 | 0, 1 | 163.420 | 128 |
| Priority for 2 | 8 | 0, 2 | 0, 2 | 169.978 | 128 |

The six-second priority case demonstrates two independent effects.
Vehicle 2 receives its preferred grant, but has only 44.147 J at
clearance and needs 46.775 J for its survey. Vehicle 1 cancels its
pending request at 35.500 s when it can no longer afford the approach.
Vehicle 2 transmits its release at 35.511633 s. At the dock, reception
of the cancellation starts at 35.507180 s and the release arrives at
35.517329 s, overlapping the first 202.4 ms packet. A detailed
Cmdenv trace confirms the first reception ends unsuccessfully and
the radio ignores the second. Both control messages are lost and the
station frees the lease at 62.500 s.
The lower fleet consumption in this case corresponds to one fewer
completed survey.

With eight-second charging, vehicle 2 has 59.128 J after clearing
the approach and completes its survey at 56.012 s. Vehicle 1's
cancellation is received successfully at 35.710 s, before vehicle
2 releases at the end of its clearance maneuver. FIFO completes two
surveys with either charging interval. Priority changes which vehicle
completes, and the longer charging interval prevents the prioritized
vehicle from refusing its subsequent survey. All three vehicles
remain operational at the end of each integrated 80 s run.

## 4. Verification and reproduction

The 14 new configurations passed in both release and debug builds.
The 38 previous allocation, navigation, localization, tracking,
formation and docking cases also passed in both modes. This gives
104 verified runs. The application package passed architecture
checks.

The checker reconstructs reservation and packet arrival times from
geometry and the 202.4 ms transmission time. It checks every
trajectory and waypoint arrival, verifies the queue length and
waiting times, integrates expected motion and hotel power together
with recorded radio state power, and compares the resulting energy
balance against every battery sample. Charging intervals must
match confirmed docking service.

From the repository root with the INET and OMNeT++ environments active:

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/energy-shared-dock-$mode" --mode "$mode" \
        --pattern 'maritimecooperation/energy-shared-dock.ini:' --jobs 3 &&
    python3 showcases/maritimecooperation/check_energy_shared_dock.py "/tmp/energy-shared-dock-$mode" || exit 1
done
python3 showcases/maritimecooperation/plot_energy_shared_dock.py /tmp/energy-shared-dock-release
```

For the detailed overlapping-reception trace:

```sh
bin/inet --release -u Cmdenv -f showcases/maritimecooperation/energy-shared-dock.ini \
    -c SharedDockEnergyPriority -r 0 --result-dir=/tmp/priority-trace \
    --cmdenv-express-mode=false --cmdenv-log-level=detail
```
