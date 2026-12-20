# Distributed task allocation and fault-tolerant formations

> **Using a downloaded copy?** This file belongs in `showcases/maritimecooperation/`.
> Relative links and figures resolve there in the INET checkout. From the INET root,
> run `python3 tests/maritime/maritime.py cooperation --mode release --jobs 4`.
> In the printed output directory, open `fleet/checker.log` for the
> measurements from `check_fleet.py` on `fleet-tasks.ini` and `fleet-formation.ini`.

The [two-vehicle allocation experiment](TASKS.md) and
[three-vehicle formation experiment](FORMATION-DOCKING.md) established
packet-based assignment and position following. The two fleet
experiments below extend those mechanisms to distributed agreement
among a configured roster of vehicles. Decisions are made locally
from received packets over INET acoustic interfaces.

## 1. Distributed fleet task allocation

The vehicles share a catalogue of task coordinates, a common
coordinate frame and synchronized decision rounds. Each vehicle
evaluates all tasks from its current position and its own configured
feasibility budget. An acoustic broadcast carries one immutable row
of the vehicle's task costs. Each receiving vehicle checks the
sender identity and round before accumulating the rows.

The reusable controller supports three to six configured vehicles and
three task locations. Rank is inferred from the node's position in
the ordered roster. A cost row is 29 bytes: the four-byte round
number, one-byte sender rank, and three eight-byte costs. Distances
are rounded to integer millimetres. An infeasible cost has a reserved
encoding. Feasibility can be limited by a configured maximum travel
distance, by local residual battery energy, or by both.

```mermaid
flowchart TD
    A["🤿 AUV 0 · costs"] --> M["Local cost matrix"]
    B["🤿 AUV 1 · costs"] --> M
    C["🤿 AUV 2 · costs"] --> M
    M --> D{"Complete roster for this round?"}
    D -->|Yes| E["Maximize assigned tasks, then minimize travel cost"]
    D -->|No| F["Hold position"]
    E --> G["Execute own assigned waypoint"]
    G --> R["Next round: evaluate remaining travel from current position"]
    F --> R
```

Maximizing the number of feasible assignments first prevents a
short-distance match from taking a task that could only be reached
by another vehicle. Among equally complete assignments the
distributed solver chooses the minimum summed travel cost. A
deterministic tie rule gives all vehicles with the same matrix the
same mapping.

The complete-matrix rule protects against packet loss for cooperative
participants. If two vehicles successfully receive all cost rows,
both compute the same mapping and choose distinct assigned tasks.
A vehicle missing a row holds. Incomplete reception can therefore
reduce the number of executed assignments in that round. The fixed
roster and immutable cost rows assume cooperative senders and common
configuration. Replanning occurs in later rounds using the live
positions.

The task controller reads the real local INET electrical storage
when configured and estimates the travel energy from distance and
the configured energy per metre. A candidate is feasible if the
estimated travel energy fits within residual capacity minus reserve.
These task fixtures isolate the allocation decision. Propulsion
consumption is modeled in the separate
[energy-aware mission experiments](ENERGY-SHARED-DOCK.md).

## 2. Fault-tolerant formation

The formation uses a synchronized round with a position-heartbeat
phase, followed by a voting phase and a decision deadline. Each
vehicle's candidate is selected from its currently heard members.
The voting protocol uses a strict majority of the configured fleet,
so a disconnected minority cannot choose a new leader by itself.

```mermaid
sequenceDiagram
    participant A as 🤿 AUV 0
    participant B as 🤿 AUV 1
    participant C as 🤿 AUV 2
    Note over A,C: Round begins, positions frozen
    A->>B: Position heartbeat
    A->>C: Position heartbeat
    B->>A: Position heartbeat
    B->>C: Position heartbeat
    C->>A: Position heartbeat
    C->>B: Position heartbeat
    Note over A,C: Each member broadcasts one vote
    Note over A,C: At deadline, accept only a strict majority
    Note over A,C: Leader advances, followers pursue their slots
```

For example, with three configured members, two votes are required.
If AUV 0 fails, AUVs 1 and 2 can still establish a majority for
a surviving leader. A single remaining vehicle cannot establish a
majority and holds. Each member can vote only once per round.
Two distinct leaders cannot both receive a strict majority of
the same configured roster in that round under the assumed
cooperative behavior.

The waypoint commands advance a formation in bounded steps.
Followers use the elected leader's reported position and configured
relative offsets when computing their target positions. Vehicle
movement remains continuous between waypoint commands and bounded
by the existing mobility model. The step distance bounds the leader's
reference advance; a follower may travel farther to catch up with
its translated slot. For a new leader, the follower subtracts the
new leader's configured offset from its own, preserving the
formation's relative geometry. Fixed-slot following and physical
collision avoidance are separate controller functions.

Heartbeats are 30 bytes (type, round, rank and Cartesian position)
and votes are seven bytes (type, round, rank and candidate rank).
The formation fixture uses three members, a 10 s round, one-second
member slots, a voting phase beginning four seconds into the round
and a decision at eight seconds. At the round start all vehicles
hold and sample their own position. The vote selects the lowest
rank with a current heartbeat, including the member itself.
The leader reference advances by up to 3 m towards the objective.

## 3. Experiment and verification strategy

The fault experiments exercise loss of bids or election messages,
explicit vehicle removal through lifecycle operations, and recovery
in later rounds. Independent verification reconstructs packet
departure and receipt timing, feasible assignments and voting
outcomes, and checks measured vehicle trajectories against the
commanded waypoints. The existing cooperative application
experiments form the regression control.

The experiment design assumes fixed configured rosters, a common
Cartesian frame, synchronized simulation time and cooperative
participants. These are synthetic network experiments. The
results below quantify the effects of packet loss, quorum failure
and re-election under those assumptions.

![Measured task assignments, travel distance and election recovery](doc/fleet-autonomy.png)

*Figure 1. (A) Distinct assigned tasks per decision round. (B) Sum of
remaining geometric travel distance for the selected tasks; a cross
indicates that no task was assigned. (C) Local leader selection at
each deadline, with a cross for no accepted majority and a dash for
no decision emitted. (D) Measured X coordinates from 50 ms mobility
probes; vertical lines mark the leader crash and restart. (E)
Instantaneous RMS of the planar relative-slot error over all three
physical pairs, including inactive vehicles.*

### Fleet allocation results

The task fixture uses a 15 s round beginning at 1 s, with staggered
broadcasts at 500 ms intervals and an exclusive decision deadline
two seconds into the round. The two rounds therefore decide at
3 s and 18 s. All vehicles travel at a configured speed of 2 m/s.

The table gives the number of local commitments and geometrical
travel distance selected by those vehicles in each round. The
distance is calculated from their measured round-start positions
and assigned task locations. A zero distance with committed tasks
means the vehicles are already at their destinations.

| Experiment | Commitments R1, R2 | Selected distance R1 (m) | Selected distance R2 (m) |
|---|---:|---:|---:|
| Three vehicles, three tasks | 3, 3 | 41.674 | 0 |
| Equal-cost tie | 3, 3 | 46.503 | 0 |
| Infeasible third vehicle | 2, 2 | 22.806 | 0 |
| Simultaneous bids | 0, 0 | — | — |
| First-round blackout | 0, 3 | — | 41.674 |
| Asymmetric bid loss | 1, 3 | 10.000 | 31.674 |
| Four vehicles, three tasks | 3, 3 | 38.867 | 0 |
| Crash during travel and rejoin | 3, 3 | 41.674 | 10.806 |
| Battery with 5 J reserve | 3, 3 | 42.253 | 0 |
| Same battery, zero reserve | 3, 3 | 41.674 | 0 |

With four vehicles competing for three tasks, ranks 0, 2 and 3
select tasks 0, 1 and 2, while rank 1 holds. Each vehicle receives
three peer rows for a total of twelve accepted rows in each
complete round. In the asymmetric-loss case, only rank 0 receives
the complete matrix in the first round and commits to task 0.
The other two hold, and all three later commit to distinct tasks.

In the crash-moving case, rank 1 crashes at 4 s while travelling
to its assigned task. It restarts at 15.5 s, participates in the
next round and travels the remaining 10.806 m after the 18 s
decision. A permanently absent member leaves the configured
matrix incomplete, so the task protocol waits for restoration
of the roster.

The matched battery cases give rank 2 a real 20 J residual
capacity and a synthetic travel energy estimate of 1 J per
metre. With zero reserve its assignment is task 2, at a distance
of 18.868 m. Enforcing the 5 J reserve changes the ordered
assignment from (0, 1, 2) to (0, 2, 1). Rank 2 now travels
11.662 m to task 1. The three-task matching remains complete,
with a 0.579 m increase in total selected distance. The
measured battery remains 20 J in both fixtures because these
experiments assess allocation feasibility.

### Fault-tolerant formation results

For the formation cases, the first decision is at 9 s. Further
decisions are at 19, 29, 39 and 49 s. The table shows the locally
accepted leader among participating members at each deadline.
When no member accepts a majority, they hold.

| Experiment | 9 s | 19 s | 29 s | 39 s | 49 s |
|---|---:|---:|---:|---:|---:|
| Nominal | 0 | 0 | 0 | 0 | 0 |
| Leader crash at 15 s | 0 | 0 | 1 | 1 | 1 |
| Leader crash and restart at 35 s | 0 | 0 | 1 | 1 | 0 |
| Two simultaneous crashes at 15 s | 0 | Hold | Hold | Hold | Hold |
| Communication blackout | 0 | Hold | Hold | 0 | 0 |
| First leader heartbeat lost | 1 | 0 | 0 | 0 | 0 |

The leader-crash case demonstrates the delay inherent in a
round-based election. Rank 0 transmits a heartbeat at 11 s
and crashes at 15 s. Both survivors have that heartbeat and
vote for rank 0; they still obtain a majority for it at 19 s.
They follow a reference based on its cached position until the
next round. At 29 s, rank 1 becomes the common elected leader,
14 s after the crash. The restarted rank 0 enters its next
synchronized round at 41 s and is elected at 49 s. A lone
survivor cannot obtain the two votes required by the
three-member roster.

In the split-vote case, ranks 1 and 2 miss rank 0's first
heartbeat. The three candidates voted for are (0, 1, 1).
All three accept rank 1 by majority at 9 s, and return
to rank 0 at the next decision. With a complete blackout,
all three hold until a majority returns.

The independent position probes record all physical pairs,
including failed vehicles. Minimum sampled separation is
5.000 m in the nominal and minority cases, 2.932 m after
the permanent leader crash and 2.924 m in the rejoin
case. The nominal formation begins with the assigned
offsets and retains them throughout the sampled motion.
The rejoin experiment ends one second after the last
decision, during convergence to the updated slots.
The final all-vehicle pairwise RMS slot error is 4.081 m after
the restart, compared with 8.978 m when the leader remains
failed. The nominal error is zero to numerical precision.

### Verification

The initial battery fixture used 10 J of residual energy, which
made the nearest task infeasible even with a zero reserve. An
independent review found that the fixture could not discriminate
reserve enforcement. The final paired cases use 20 J and compare
the same configuration with 5 J and zero reserve. Rank inference
and complete four-vehicle probe coverage were also checked during
review and verification.

The independent checker reconstructs the cost matrix from
round-start position vectors and the feasibility parameters,
then exhaustively enumerates assignments to verify the cardinality
and integer-distance optimum and tie rule. It matches received
bids, heartbeats and votes to source departures and analytical
propagation delays, independently verifies the vote majority,
replays the waypoint commands and compares all pair probes and
arrival events.

All 16 new configurations passed in both release and debug builds,
with exact equality of every parsed numeric vector, including
timestamps and values, across the two modes. All 52 earlier
cooperation configurations also passed in both modes. This gives
136 verified runs. The application package passed architecture
checks. The specialist who independently reviewed the contracts and
implementation closed the identified restart, configuration and
coverage findings. The regression checker was also exercised
against five deliberately corrupted traces and rejected each.

The verification uses deterministic configurations with common
rosters and synchronized epochs. The packet-boundary checks include
the configured phase and decision cutoffs, but the new formation
fixture does not inject a packet arriving exactly at the election
deadline. Dynamic roster changes, arbitrary packet delays, adversarial
senders and physical avoidance are outside the measured scope.

From the repository root with the INET and OMNeT++ environments active:

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/fleet-tasks-$mode" --mode "$mode" \
        --pattern 'maritimecooperation/fleet-tasks.ini:' --jobs 3 &&
    python3 tests/maritime/campaign.py "/tmp/fleet-formation-$mode" --mode "$mode" \
        --pattern 'maritimecooperation/fleet-formation.ini:' --jobs 3 &&
    python3 showcases/maritimecooperation/check_fleet.py \
        "/tmp/fleet-tasks-$mode" "/tmp/fleet-formation-$mode" || exit 1
done
python3 showcases/maritimecooperation/plot_fleet.py \
    /tmp/fleet-tasks-release /tmp/fleet-formation-release
```

The plotter uses OMNeT++'s Python result API to read the vectors and
checks its plotted samples against the independent checker. The
figure reproduced byte-for-byte from the same verified release
results. The experiment has one deterministic run per configuration.
