# Replanning after a vehicle failure

The mission control companion can reconsider independent collection trips when
a vehicle fails or is repaired. It uses the same deterministic round-trip,
current and charging calculations as [mission_planner.py](mission_planner.py).
The initial decisions can also drive the existing INET collection experiment.

The [native cooperative vehicle experiments](../maritimecooperation/README.md)
extend this work with packet-based distributed bidding, runtime waypoint
replanning after vehicle crashes, and position-report-based yielding.

```mermaid
sequenceDiagram
    participant C as Controller
    participant W as West AUV
    participant E as East AUV
    C->>W: Assign sensor at 0 s
    C->>E: Assign east sensor at 0 s
    W-->>C: Failure at 2 s
    C->>C: Return west task to pending
    C->>C: Accept extended deadline
    E-->>C: Collect east sample at 7 s
    W-->>C: Repair at 25 s
    C->>W: Reassign pending sensor
    W-->>C: Collect west sample at 30 s
```

From this directory, reproduce the example and tests with Python 3.

```sh
python3 mission_control.py collection.json mission_events.json
python3 -m unittest -v test_mission_control test_mission_planner
python3 cooperative_mission.py
```

The example returns both tasks as collected. A deadline extension is acknowledged.
A duplicate command is ignored and a command arriving at its exclusive expiry
time is rejected. Commands are handled in supplied order when timestamps tie.
Each event can trigger replanning for vehicles currently available at their
depots. A trip is collected at arrival, and its vehicle remains reserved until
the estimated return and recharge complete.

An interrupted trip incurs its full planned round-trip energy as a conservative
accounting assumption. Repair places the vehicle at its depot with that reduced
energy. This approximation does not model movement, battery consumption or
rescue during failure. Existing future release times need an explicit replan
event. A vehicle remains reserved through its return after collection.

With OMNeT++ and INET loaded, run
`python3 run-collection.py /tmp/controller-collection --controller` with a
fresh output directory. The controller's initial two assignments generate the
TurtleMobility tracks, observation times, drive power and charging phases. The
checker requires both original observation payloads at shore, positions at
pickup and return, and expected energy differences. The missed-offload control
delivers one of the two observations. Later controller events are not injected
into the running simulation.

## Vehicle and cooperation calculations

`cooperative_mission.py` provides six illustrative vehicle profiles and
small independent calculations. Propulsion depends on velocity relative to
current. A docked battery can receive a linear charging-power ramp and solar
power, bounded by capacity. A bid is available only if a sampled delivery
succeeds and its configured delay meets the deadline. The coordinator selects
the least-cost received bids with one job per vehicle. Distinct observations
from different vehicles contribute to a cell average. Repeated identities are
deduplicated, while conflicting values are rejected.

The closest-approach calculation predicts the minimum separation of two
constant-velocity tracks. If a warning reaches the first vehicle, stopping
is selected only when it increases the separation. The result explicitly
reports whether the action meets the clearance requirement. A passing warning
does not guarantee safety. For the example crossing tracks the predicted
distance is 0 m without a warning and 5 m after stopping.

These are synthetic calculations for scenario exploration. Bids are sampled
at a central coordinator with a shared fixed delay. No network packets or
distributed consensus are modeled. Profiles do not represent measured craft.
The dock calculation does not establish a physical connection and does not
include battery degradation. No controller output changes an INET run after
its initial configuration. See the collection capture for actual packet paths.

## Plan an offload and dock

`python3 contact_mission.py` compares candidate paths with explicit contact
windows. Each leg holds a fixed speed relative to water and compensates for
the configured uniform current. The vehicle waits for a contact if necessary.
The calculation charges propulsion and hotel power during travel and hotel
power while waiting and offloading. A path is eligible when its offload
finishes by the deadline and its remaining energy meets the reserve.

In the example, the longer route completes at 9 s and consumes 21 J. The
shorter route completes at 10 s and consumes 18 J. The controller selects the
longer route with the full battery. With only 20 J and no reserve, it selects
the shorter route. These routes and power values are synthetic.

The accompanying dock model moves through request, grant and charging states.
A grant or arrival at the timeout instant is rejected. Undocking integrates
constant charging power and caps stored energy at capacity. The example
charges from 25 to 40 J over five seconds.

```mermaid
stateDiagram-v2
    idle --> requested: request
    requested --> granted: grant before timeout
    granted --> charging: arrive before timeout
    requested --> timed_out: timeout
    granted --> timed_out: timeout
    timed_out --> requested: new request
    charging --> idle: undock
```

In `mission_control.py`, an explicit `heartbeatCheck` event marks a
vehicle failed when the time since its latest `heartbeat` reaches the
specified positive timeout. An active collection is interrupted and becomes
eligible for reassignment. Repair resets the heartbeat reference.

These are analytical studies. Contact windows are inputs, and the planner
does not predict packet-level interference or transmission energy. The dock
does not send packets, move a vehicle into position, share capacity among
vehicles or model a charging curve. Heartbeat checks are scheduled inputs and
do not model packet loss or distinguish a failed vehicle from a lost message.
